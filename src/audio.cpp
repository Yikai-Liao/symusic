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
#include <unistd.h>
#endif

namespace symusic {

namespace {

constexpr std::uint32_t kWavHeaderBytes  = 44u;
constexpr std::uint32_t kRiffPrefixBytes = 8u;   // "RIFF" + uint32 chunk size
constexpr std::uint32_t kFmtChunkSize    = 16u;
constexpr std::uint16_t kWavFormatPcm    = 1u;
constexpr std::uint16_t kWavFormatFloat  = 3u;
constexpr std::uint32_t kMaxDataBytes
    = std::numeric_limits<std::uint32_t>::max() - (kWavHeaderBytes - kRiffPrefixBytes);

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

inline std::int16_t encode_pcm16_sample(const float sample) noexcept {
    const float clamped = std::clamp(sample, -1.0f, 1.0f);
    // Widen to double before scaling to avoid float32 tie drift, then round half away from zero.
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

void write_all_bytes(const std::filesystem::path& path, const std::span<const std::uint8_t> bytes) {
#ifdef _WIN32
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

    constexpr std::size_t kMaxWriteChunk = static_cast<std::size_t>(1u) << 30u;
    std::size_t           offset         = 0;
    while (offset < bytes.size()) {
        const std::size_t chunk = std::min(bytes.size() - offset, kMaxWriteChunk);
        const ssize_t     n     = ::write(fd, bytes.data() + offset, chunk);
        if (n < 0) {
            if (errno == EINTR) { continue; }
            const int write_err = errno;
            ::close(fd);
            throw_fs_error("failed to write WAV file", path, write_err);
        }
        if (n == 0) {
            ::close(fd);
            throw_fs_error("short write while writing WAV file", path, EIO);
        }
        offset += static_cast<std::size_t>(n);
    }

    if (::close(fd) != 0) {
        const int close_err = errno;
        if (close_err != EINTR) { throw_fs_error("failed to close WAV file", path, close_err); }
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

    std::uint16_t audio_format     = 0;
    std::uint16_t bytes_per_sample = 0;
    if (encoding == AudioEncoding::Pcm16) {
        audio_format     = kWavFormatPcm;
        bytes_per_sample = 2u;
    } else if (encoding == AudioEncoding::Float32) {
        audio_format     = kWavFormatFloat;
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

    const std::uint64_t max_samples = static_cast<std::uint64_t>(kMaxDataBytes) / bytes_per_sample;
    if (static_cast<std::uint64_t>(samples.size()) > max_samples) {
        throw std::overflow_error("WAV output exceeds 4 GiB RIFF limit");
    }

    const std::uint64_t data_bytes_u64
        = static_cast<std::uint64_t>(samples.size()) * bytes_per_sample;
    const std::uint64_t total_bytes_u64 = kWavHeaderBytes + data_bytes_u64;
    if (total_bytes_u64 > std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error("WAV output size exceeds addressable memory");
    }

    for (const float sample : samples) {
        if (!std::isfinite(sample)) {
            throw std::invalid_argument("WAV samples must contain only finite values");
        }
    }

    const auto data_bytes = static_cast<std::uint32_t>(data_bytes_u64);
    const auto riff_chunk_size
        = static_cast<std::uint32_t>((kWavHeaderBytes - kRiffPrefixBytes) + data_bytes);
    const auto byte_rate       = static_cast<std::uint32_t>(byte_rate_u64);
    const auto bits_per_sample = static_cast<std::uint16_t>(bytes_per_sample * 8u);

    std::vector<std::uint8_t> out(static_cast<std::size_t>(total_bytes_u64));
    std::uint8_t*             hdr = out.data();

    // RIFF header
    hdr[0] = 'R';
    hdr[1] = 'I';
    hdr[2] = 'F';
    hdr[3] = 'F';
    write_u32_le(hdr + 4, riff_chunk_size);
    hdr[8]  = 'W';
    hdr[9]  = 'A';
    hdr[10] = 'V';
    hdr[11] = 'E';

    // fmt subchunk
    hdr[12] = 'f';
    hdr[13] = 'm';
    hdr[14] = 't';
    hdr[15] = ' ';
    write_u32_le(hdr + 16, kFmtChunkSize);
    write_u16_le(hdr + 20, audio_format);
    write_u16_le(hdr + 22, num_channels);
    write_u32_le(hdr + 24, static_cast<std::uint32_t>(sample_rate));
    write_u32_le(hdr + 28, byte_rate);
    write_u16_le(hdr + 32, block_align);
    write_u16_le(hdr + 34, bits_per_sample);

    // data subchunk
    hdr[36] = 'd';
    hdr[37] = 'a';
    hdr[38] = 't';
    hdr[39] = 'a';
    write_u32_le(hdr + 40, data_bytes);

    std::uint8_t* dst = hdr + kWavHeaderBytes;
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
