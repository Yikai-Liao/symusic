#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace symusic {

/**
 * Channel layout for rendered and encoded audio.
 *
 * Underlying values equal the channel count (`1` for `Mono`, `2` for `Stereo`).
 */
enum class AudioChannels : std::uint8_t { Mono = 1, Stereo = 2 };

/**
 * Sample encoding for WAV output.
 *
 * - `Pcm16`: signed 16-bit little-endian linear PCM (format tag 1, 44-byte header).
 * - `Float32`: 32-bit IEEE-754 little-endian float (format tag 3, 58-byte header with `fact`).
 */
enum class AudioEncoding : std::uint8_t { Pcm16, Float32 };

/**
 * Per-render options shared across companion synthesizer backends.
 *
 * When `sample_frames` is set, rendering produces that exact frame count and ignores
 * `tail_seconds`. When empty, the backend chooses the length and appends `tail_seconds`
 * (finite, `>= 0`) after the score ends.
 */
struct RenderOptions {
    AudioChannels              channels      = AudioChannels::Stereo;
    std::optional<std::size_t> sample_frames = {};
    double                     tail_seconds  = 1.0;
};

/**
 * Owned buffer of interleaved IEEE-754 float32 audio samples.
 *
 * Samples are channel-interleaved (`L, R, L, R, ...` for stereo), with `sample_rate` in Hz.
 * A default-constructed buffer is empty (`channels == 0`, `sample_rate == 0`).
 */
struct AudioBuffer {
    std::vector<float> samples;
    std::size_t        channels    = 0;
    int                sample_rate = 0;

    /**
     * Return the number of complete frames (`samples.size() / channels`), or `0` when
     * `channels == 0`.
     */
    [[nodiscard]] std::size_t sample_frames() const noexcept;

    /**
     * Encode this buffer as a complete RIFF/WAVE byte stream.
     *
     * Validates `channels` as 1 (`Mono`) or 2 (`Stereo`) and delegates to the free `to_wav`
     * overload.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `channels` is not 1 or 2, or any validation check in `to_wav` fails.
     * std::overflow_error
     *     If byte rate, RIFF chunk size, or total allocation size overflows.
     */
    [[nodiscard]] std::vector<std::uint8_t> to_wav(
        AudioEncoding encoding = AudioEncoding::Pcm16
    ) const;
};

/**
 * Encode interleaved float32 samples into a complete RIFF/WAVE byte stream.
 *
 * `Pcm16` clamps each sample to `[-1, 1]`, scales by `32767.0` in `double`, and rounds half
 * away from zero into signed 16-bit little-endian integers (44-byte header). `Float32` writes
 * finite IEEE-754 float32 samples unchanged in little-endian byte order with an 18-byte `fmt `
 * chunk (`cbSize = 0`) and a 12-byte `fact` chunk (58-byte header).
 *
 * Parameters
 * ----------
 * samples : std::span<const float>
 *     Interleaved samples; length must be a multiple of `channels` and all values finite.
 *     An empty span produces a valid 0-frame WAV header.
 * sample_rate : int
 *     Sampling rate in Hz; must be `> 0`.
 * channels : AudioChannels
 *     Must be `Mono` (1) or `Stereo` (2).
 * encoding : AudioEncoding, default Pcm16
 *     Target sample encoding.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If `channels` or `encoding` is invalid, `sample_rate <= 0`, `samples.size()` is not a
 *     multiple of `channels`, or any sample is NaN or Inf.
 * std::overflow_error
 *     If byte rate or RIFF chunk size exceeds `UINT32_MAX`, or total byte size exceeds
 *     `size_t`. Overflow is checked before reading `samples`.
 */
[[nodiscard]] std::vector<std::uint8_t> to_wav(
    std::span<const float> samples,
    int                    sample_rate,
    AudioChannels          channels,
    AudioEncoding          encoding = AudioEncoding::Pcm16
);

/**
 * Encode `audio` as WAV and write the complete byte stream to `path`.
 *
 * Validation and encoding finish in memory before `path` is opened, so invalid input never
 * creates or truncates the target file. Existing files at `path` are truncated and overwritten.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     Propagated from `to_wav` on invalid audio metadata or non-finite samples.
 * std::overflow_error
 *     Propagated from `to_wav` on byte-rate or RIFF size overflow.
 * std::filesystem::filesystem_error
 *     On open, write, or close failure, carrying the underlying OS error code.
 *
 * Notes
 * -----
 * On POSIX, `SIGPIPE` is suppressed without modifying process-wide signal handlers, so writing
 * to a closed pipe or FIFO throws `filesystem_error` (`std::errc::broken_pipe`) instead of
 * terminating the process.
 */
void write_wav(
    const std::filesystem::path& path,
    const AudioBuffer&           audio,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

/**
 * Encode raw interleaved samples as WAV and write the complete byte stream to `path`.
 *
 * Validates via `to_wav` before opening `path` and shares the truncation, error, and POSIX
 * `SIGPIPE` semantics of the `AudioBuffer` overload.
 */
void write_wav(
    const std::filesystem::path& path,
    std::span<const float>       samples,
    int                          sample_rate,
    AudioChannels                channels,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

}   // namespace symusic
