#include "symusic/audio.h"

#include <algorithm>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <cstdio>
#else
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#endif

namespace symusic {

namespace {

constexpr std::uint32_t PCM_WAV_HEADER_BYTES   = 44u;   // 12 RIFF + 24 fmt + 8 data
constexpr std::uint32_t FLOAT_WAV_HEADER_BYTES = 58u;   // 12 RIFF + 26 fmt + 12 fact + 8 data
constexpr std::uint32_t RIFF_PREFIX_BYTES      = 8u;    // "RIFF" + uint32 chunk size
constexpr std::uint32_t PCM_FMT_CHUNK_SIZE     = 16u;
constexpr std::uint32_t FLOAT_FMT_CHUNK_SIZE   = 18u;
constexpr std::uint16_t WAV_FORMAT_PCM         = 1u;
constexpr std::uint16_t WAV_FORMAT_FLOAT       = 3u;

inline void write_u16_le(std::uint8_t* dst, const std::uint16_t value) noexcept {
    dst[0] = static_cast<std::uint8_t>(value & 0xffu);
    dst[1] = static_cast<std::uint8_t>((value >> 8u) & 0xffu);
}

inline void write_u32_le(std::uint8_t* dst, const std::uint32_t value) noexcept {
    dst[0] = static_cast<std::uint8_t>(value & 0xffu);
    dst[1] = static_cast<std::uint8_t>((value >> 8u) & 0xffu);
    dst[2] = static_cast<std::uint8_t>((value >> 16u) & 0xffu);
    dst[3] = static_cast<std::uint8_t>((value >> 24u) & 0xffu);
}

/**
 * Quantize one finite float32 sample into signed 16-bit PCM.
 *
 * Clamps to `[-1, 1]` and scales symmetrically by `32767` (never `-32768`), rounding half
 * away from zero. Caller must ensure `sample` is finite.
 */
inline std::int16_t encode_pcm16_sample(const float sample) noexcept {
    const float clamped = std::clamp(sample, -1.0f, 1.0f);
    // float (24-bit significand) * 32767 (15-bit) needs up to 39 bits; widening to double
    // (53-bit) makes the product exact so float32 rounding cannot shift half-integer ties
    // before std::round. Clamped output is in [-32767, 32767], which fits int16_t.
    const double scaled = static_cast<double>(clamped) * 32767.0;
    return static_cast<std::int16_t>(std::round(scaled));
}

AudioChannels validate_channel_count(const std::size_t channels) {
    if (channels == 1) { return AudioChannels::Mono; }
    if (channels == 2) { return AudioChannels::Stereo; }
    throw std::invalid_argument(
        "channels must be 1 (Mono) or 2 (Stereo), got " + std::to_string(channels)
    );
}

[[noreturn]] void throw_fs_error(
    const char* message, const std::filesystem::path& path, const int err_no
) {
    throw std::filesystem::filesystem_error(
        message, path, std::error_code(err_no, std::generic_category())
    );
}

/**
 * Create or truncate `path` and write every byte in `bytes`.
 *
 * Throws
 * ------
 * std::filesystem::filesystem_error
 *     On open, write, short-write, or close failure, with the underlying generic OS error
 *     code (falling back to `EIO` when no errno is reported or a 0-byte write occurs).
 *
 * Notes
 * -----
 * - Windows normalizes directory paths to `std::errc::is_a_directory` (matching POSIX `EISDIR`)
 *   before calling `_wfopen_s`, which otherwise fails with `EACCES`.
 * - POSIX opens with `O_CLOEXEC` when available, retries `EINTR` on `open`/`write`, handles
 *   partial writes, and suppresses `SIGPIPE` without mutating process-wide signal handlers.
 */
void write_all_bytes(const std::filesystem::path& path, const std::span<const std::uint8_t> bytes) {
#ifdef _WIN32
    // _wfopen_s reports EACCES on directories; normalize to is_a_directory to match POSIX.
    std::error_code status_ec;
    if (std::filesystem::is_directory(path, status_ec)) {
        throw std::filesystem::filesystem_error(
            "failed to open WAV file for writing",
            path,
            std::make_error_code(std::errc::is_a_directory)
        );
    }

    FILE*         fp  = nullptr;
    const errno_t err = _wfopen_s(&fp, path.c_str(), L"wb");
    if (err != 0 || fp == nullptr) {
        throw_fs_error("failed to open WAV file for writing", path, err != 0 ? err : EIO);
    }

    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const std::size_t written
            = std::fwrite(bytes.data() + offset, 1, bytes.size() - offset, fp);
        if (written == 0) {
            const int write_err = errno != 0 ? errno : EIO;
            std::fclose(fp);
            throw_fs_error("failed to write WAV file", path, write_err);
        }
        offset += written;
    }

    if (std::fclose(fp) != 0) {
        const int close_err = errno != 0 ? errno : EIO;
        throw_fs_error("failed to close WAV file", path, close_err);
    }
#else
    int open_flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_CLOEXEC
    open_flags |= O_CLOEXEC;
#endif
    int fd = -1;
    do { fd = ::open(path.c_str(), open_flags, 0666); } while (fd < 0 && errno == EINTR);
    if (fd < 0) { throw_fs_error("failed to open WAV file for writing", path, errno); }

#ifdef F_SETNOSIGPIPE
    // On macOS, a broken pipe can raise process-directed SIGPIPE that a per-thread mask
    // cannot intercept on other threads; disable SIGPIPE generation on this fd first.
    (void)::fcntl(fd, F_SETNOSIGPIPE, 1);
#endif
    // On POSIX systems without F_SETNOSIGPIPE (e.g. Linux FIFOs, where MSG_NOSIGNAL does
    // not apply to write()), block SIGPIPE per-thread instead of mutating process-wide
    // handlers. Record whether SIGPIPE was already pending so we only drain our own.
    sigset_t sigpipe;
    ::sigemptyset(&sigpipe);
    ::sigaddset(&sigpipe, SIGPIPE);
    sigset_t old_mask;
    if (const int mask_err = ::pthread_sigmask(SIG_BLOCK, &sigpipe, &old_mask); mask_err != 0) {
        ::close(fd);
        throw_fs_error("failed to block SIGPIPE while writing WAV file", path, mask_err);
    }
    struct SignalMaskGuard {
        sigset_t old_mask;
        ~SignalMaskGuard() { ::pthread_sigmask(SIG_SETMASK, &old_mask, nullptr); }
    };
    const SignalMaskGuard mask_guard{old_mask};
    sigset_t              pending;
    if (::sigpending(&pending) == -1) {
        const int pending_err = errno;
        ::close(fd);
        throw_fs_error("failed to check pending signals while writing WAV file", path, pending_err);
    }
    const bool sigpipe_was_pending = ::sigismember(&pending, SIGPIPE) == 1;

    // Cap each write() at 1 GiB; macOS rejects >= 2 GiB with EINVAL and Linux caps at ~2 GiB.
    constexpr std::size_t MAX_WRITE_CHUNK = static_cast<std::size_t>(1u) << 30u;
    std::size_t           offset          = 0;
    int                   write_err       = 0;
    bool                  partial_write   = false;
    while (offset < bytes.size()) {
        const std::size_t chunk = std::min(bytes.size() - offset, MAX_WRITE_CHUNK);
        const ssize_t     n     = ::write(fd, bytes.data() + offset, chunk);
        if (n < 0) {
            const int err = errno;
            if (err == EINTR) { continue; }
            write_err = err;
            break;
        }
        if (n == 0) { break; }
        const auto written = static_cast<std::size_t>(n);
        partial_write |= written < chunk;
        offset += written;
    }

    // Drain SIGPIPE only if this write could have generated it (EPIPE or partial write)
    // and none was already pending before we blocked it.
    if ((write_err == EPIPE || partial_write) && !sigpipe_was_pending && ::sigpending(&pending) == 0
        && ::sigismember(&pending, SIGPIPE) == 1) {
        int signal;
        ::sigwait(&sigpipe, &signal);
    }

    const int close_result = ::close(fd);
    const int close_err    = errno;
    if (write_err != 0) { throw_fs_error("failed to write WAV file", path, write_err); }
    if (offset != bytes.size()) { throw_fs_error("short write while writing WAV file", path, EIO); }
    // Ignore EINTR from close(): retrying risks closing an fd reused by another thread.
    if (close_result != 0 && close_err != EINTR) {
        throw_fs_error("failed to close WAV file", path, close_err);
    }
#endif
}

}   // namespace

std::size_t AudioBuffer::sample_frames() const noexcept {
    if (channels == 0) { return 0; }
    return samples.size() / channels;
}

std::vector<std::uint8_t> AudioBuffer::to_wav(const AudioEncoding encoding) const {
    return symusic::to_wav(samples, sample_rate, validate_channel_count(channels), encoding);
}

std::vector<std::uint8_t> to_wav(
    const std::span<const float> samples,
    const int                    sample_rate,
    const AudioChannels          channels,
    const AudioEncoding          encoding
) {
    const auto num_channels = static_cast<std::uint16_t>(channels);
    if (channels != AudioChannels::Mono && channels != AudioChannels::Stereo) {
        throw std::invalid_argument(
            "channels must be Mono (1) or Stereo (2), got " + std::to_string(num_channels)
        );
    }

    const bool    is_float         = encoding == AudioEncoding::Float32;
    std::uint16_t audio_format     = 0;
    std::uint16_t bytes_per_sample = 0;
    if (encoding == AudioEncoding::Pcm16) {
        audio_format     = WAV_FORMAT_PCM;
        bytes_per_sample = 2u;
    } else if (is_float) {
        audio_format     = WAV_FORMAT_FLOAT;
        bytes_per_sample = 4u;
    } else {
        throw std::invalid_argument(
            "unsupported audio encoding: " + std::to_string(static_cast<unsigned>(encoding))
        );
    }

    if (sample_rate <= 0) {
        throw std::invalid_argument(
            "sample_rate must be positive, got " + std::to_string(sample_rate)
        );
    }

    if (samples.size() % static_cast<std::size_t>(num_channels) != 0) {
        throw std::invalid_argument(
            "samples size (" + std::to_string(samples.size()) + ") must be a multiple of channels ("
            + std::to_string(num_channels) + ")"
        );
    }

    const auto          block_align = static_cast<std::uint16_t>(num_channels * bytes_per_sample);
    const std::uint64_t byte_rate_u64
        = static_cast<std::uint64_t>(sample_rate) * static_cast<std::uint64_t>(block_align);
    if (byte_rate_u64 > std::numeric_limits<std::uint32_t>::max()) {
        throw std::overflow_error(
            "WAV byte rate (" + std::to_string(byte_rate_u64) + ") exceeds UINT32_MAX"
        );
    }

    const auto header_bytes   = is_float ? FLOAT_WAV_HEADER_BYTES : PCM_WAV_HEADER_BYTES;
    const auto riff_overhead  = header_bytes - RIFF_PREFIX_BYTES;
    const auto max_data_bytes = std::numeric_limits<std::uint32_t>::max() - riff_overhead;
    const auto max_samples    = max_data_bytes / bytes_per_sample;
    // Compare sample count before multiplying to avoid u64 wrap and prove data_bytes and
    // riff_chunk_size fit u32 before reading samples.
    if (static_cast<std::uint64_t>(samples.size()) > max_samples) {
        throw std::overflow_error("WAV output exceeds 4 GiB RIFF limit");
    }

    const std::uint64_t data_bytes_u64
        = static_cast<std::uint64_t>(samples.size()) * bytes_per_sample;
    const std::uint64_t total_bytes_u64 = header_bytes + data_bytes_u64;
    // Guards 32-bit platforms where total_bytes_u64 (up to 4 GiB + header) can exceed size_t.
    if (total_bytes_u64 > std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error("WAV output size exceeds addressable memory");
    }

    for (const float sample : samples) {
        if (!std::isfinite(sample)) {
            throw std::invalid_argument("WAV samples must contain only finite values");
        }
    }

    const auto data_bytes      = static_cast<std::uint32_t>(data_bytes_u64);
    const auto riff_chunk_size = riff_overhead + data_bytes;
    const auto byte_rate       = static_cast<std::uint32_t>(byte_rate_u64);
    const auto bits_per_sample = static_cast<std::uint16_t>(bytes_per_sample * 8u);

    std::vector<std::uint8_t> out(static_cast<std::size_t>(total_bytes_u64));
    std::uint8_t*             hdr = out.data();

    hdr[0] = 'R';
    hdr[1] = 'I';
    hdr[2] = 'F';
    hdr[3] = 'F';
    write_u32_le(hdr + 4, riff_chunk_size);
    hdr[8]  = 'W';
    hdr[9]  = 'A';
    hdr[10] = 'V';
    hdr[11] = 'E';

    hdr[12] = 'f';
    hdr[13] = 'm';
    hdr[14] = 't';
    hdr[15] = ' ';
    write_u32_le(hdr + 16, is_float ? FLOAT_FMT_CHUNK_SIZE : PCM_FMT_CHUNK_SIZE);
    write_u16_le(hdr + 20, audio_format);
    write_u16_le(hdr + 22, num_channels);
    write_u32_le(hdr + 24, static_cast<std::uint32_t>(sample_rate));
    write_u32_le(hdr + 28, byte_rate);
    write_u16_le(hdr + 32, block_align);
    write_u16_le(hdr + 34, bits_per_sample);

    if (is_float) {
        // Microsoft WAVE spec requires non-PCM formats (IEEE float) to use an 18-byte fmt
        // chunk (cbSize = 0) followed by a 12-byte fact chunk storing the frame count.
        write_u16_le(hdr + 36, 0u);
        hdr[38] = 'f';
        hdr[39] = 'a';
        hdr[40] = 'c';
        hdr[41] = 't';
        write_u32_le(hdr + 42, 4u);
        // data_bytes is u32 and block_align is 4 or 8, so sample_frames fits u32.
        const auto sample_frames = data_bytes / block_align;
        write_u32_le(hdr + 46, sample_frames);
    }

    auto* data_chunk = hdr + header_bytes - 8;
    data_chunk[0]    = 'd';
    data_chunk[1]    = 'a';
    data_chunk[2]    = 't';
    data_chunk[3]    = 'a';
    write_u32_le(data_chunk + 4, data_bytes);

    std::uint8_t* dst = hdr + header_bytes;
    if (encoding == AudioEncoding::Pcm16) {
        for (const float sample : samples) {
            const std::int16_t pcm = encode_pcm16_sample(sample);
            write_u16_le(dst, static_cast<std::uint16_t>(pcm));
            dst += 2;
        }
    } else {
        for (const float sample : samples) {
            write_u32_le(dst, std::bit_cast<std::uint32_t>(sample));
            dst += 4;
        }
    }

    return out;
}

void write_wav(
    const std::filesystem::path& path, const AudioBuffer& audio, const AudioEncoding encoding
) {
    const auto bytes = audio.to_wav(encoding);
    write_all_bytes(path, bytes);
}

void write_wav(
    const std::filesystem::path& path,
    const std::span<const float> samples,
    const int                    sample_rate,
    const AudioChannels          channels,
    const AudioEncoding          encoding
) {
    const auto bytes = to_wav(samples, sample_rate, channels, encoding);
    write_all_bytes(path, bytes);
}

}   // namespace symusic
