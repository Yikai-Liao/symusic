#include "symusic/audio.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "io/common.h"
#include "wav_size.h"

namespace symusic {

namespace {

constexpr std::uint32_t PCM_FMT_CHUNK_SIZE   = 16u;
constexpr std::uint32_t FLOAT_FMT_CHUNK_SIZE = 18u;
constexpr std::uint16_t WAV_FORMAT_PCM       = 1u;
constexpr std::uint16_t WAV_FORMAT_FLOAT     = 3u;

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
    // Widen to double before symmetric 32767 scaling to avoid f32 tie drift, then round half away.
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

    const auto header_bytes
        = is_float ? detail::FLOAT_WAV_HEADER_BYTES : detail::PCM_WAV_HEADER_BYTES;
    // Validate RIFF 4 GiB limit before scanning samples; this also proves the u32 casts below fit.
    const auto total_bytes
        = detail::checked_wav_size(samples.size(), bytes_per_sample, header_bytes);

    for (const float sample : samples) {
        if (!std::isfinite(sample)) {
            throw std::invalid_argument("WAV samples must contain only finite values");
        }
    }

    const auto data_bytes      = static_cast<std::uint32_t>(total_bytes - header_bytes);
    const auto riff_chunk_size = header_bytes - detail::RIFF_PREFIX_BYTES + data_bytes;
    const auto byte_rate       = static_cast<std::uint32_t>(byte_rate_u64);
    const auto bits_per_sample = static_cast<std::uint16_t>(bytes_per_sample * 8u);

    std::vector<std::uint8_t> out(total_bytes);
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
    write_u32_le(hdr + 16, is_float ? FLOAT_FMT_CHUNK_SIZE : PCM_FMT_CHUNK_SIZE);
    write_u16_le(hdr + 20, audio_format);
    write_u16_le(hdr + 22, num_channels);
    write_u32_le(hdr + 24, static_cast<std::uint32_t>(sample_rate));
    write_u32_le(hdr + 28, byte_rate);
    write_u16_le(hdr + 32, block_align);
    write_u16_le(hdr + 34, bits_per_sample);

    if (is_float) {
        write_u16_le(hdr + 36, 0u);
        hdr[38] = 'f';
        hdr[39] = 'a';
        hdr[40] = 'c';
        hdr[41] = 't';
        write_u32_le(hdr + 42, 4u);
        write_u32_le(hdr + 46, data_bytes / block_align);
    }

    // data subchunk
    auto* data_chunk = hdr + (header_bytes - 8);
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
        // Write little-endian IEEE-754 binary32 via bit_cast to avoid aliasing UB.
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
    detail::write_binary_file(path, bytes);
}

void write_wav(
    const std::filesystem::path& path,
    const std::span<const float> samples,
    const int                    sample_rate,
    const AudioChannels          channels,
    const AudioEncoding          encoding
) {
    const auto bytes = to_wav(samples, sample_rate, channels, encoding);
    detail::write_binary_file(path, bytes);
}

}   // namespace symusic
