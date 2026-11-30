#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace symusic {

enum class AudioChannels : std::uint8_t { Mono = 1, Stereo = 2 };
enum class AudioEncoding : std::uint8_t { Pcm16, Float32 };

// Universal per-render contract shared across companion synth backend packages.
struct RenderOptions {
    AudioChannels              channels      = AudioChannels::Stereo;
    std::optional<std::size_t> sample_frames = {};    // empty => backend-chosen length
    double                     tail_seconds  = 1.0;   // >= 0, finite; ignored with sample_frames
};

// Interleaved float32 audio buffer (L, R, L, R, ... for stereo).
struct AudioBuffer {
    std::vector<float> samples;   // interleaved (sample_frames * channels)
    std::size_t        channels    = 0;
    int                sample_rate = 0;

    // Returns samples.size() / channels, or 0 when channels == 0.
    [[nodiscard]] std::size_t sample_frames() const noexcept;

    // Encodes this buffer as a RIFF/WAVE byte vector.
    // Throws std::invalid_argument on invalid channels, sample_rate, frame count, or non-finite
    // samples; std::overflow_error if byte rate or RIFF size exceeds 32-bit WAV limits.
    [[nodiscard]] std::vector<std::uint8_t> to_wav(
        AudioEncoding encoding = AudioEncoding::Pcm16
    ) const;
};

// Pure-MIT WAV encoder accepting an interleaved float32 sample span.
// Pcm16 clamps samples to [-1, 1], scales in double by 32767.0, and rounds half away from zero.
// Float32 writes finite IEEE-754 float32 samples unchanged in little-endian byte order.
// Throws std::invalid_argument on invalid channels, encoding, sample_rate <= 0, partial frames, or
// non-finite samples; std::overflow_error if byte rate or RIFF chunk size exceeds UINT32_MAX.
[[nodiscard]] std::vector<std::uint8_t> to_wav(
    std::span<const float> samples,
    int                    sample_rate,
    AudioChannels          channels,
    AudioEncoding          encoding = AudioEncoding::Pcm16
);

// Encodes audio and writes the resulting WAV bytes to path.
// Validates and encodes before opening path; reports I/O failures as
// std::filesystem::filesystem_error with the underlying system error code.
void write_wav(
    const std::filesystem::path& path,
    const AudioBuffer&           audio,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

void write_wav(
    const std::filesystem::path& path,
    std::span<const float>       samples,
    int                          sample_rate,
    AudioChannels                channels,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

}   // namespace symusic
