#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>

#include "symusic/mtype.h"

namespace symusic {

/**
 * Per-render options shared across companion synthesizer backends.
 *
 * When `sample_frames` is set, rendering produces that exact frame count (truncating
 * without fade or padding with silence) and ignores `tail_seconds`. Otherwise, the
 * backend determines the score length and appends `tail_seconds` after the last event.
 */
struct RenderOptions {
    AudioChannels              channels      = AudioChannels::Stereo;
    std::optional<std::size_t> sample_frames = {};    // empty => backend-chosen length
    f64                        tail_seconds  = 1.0;   // >= 0, finite; ignored with sample_frames
};

/**
 * Interleaved `f32` audio buffer (`L, R, L, R, ...` for stereo).
 *
 * Samples are not normalized and may exceed `[-1, 1]`.
 */
struct AudioBuffer {
    vec<f32>    samples;           // interleaved (sample_frames * channels)
    std::size_t channels    = 0;   // 1 (Mono) or 2 (Stereo) for WAV export
    int         sample_rate = 0;   // Hz; must be > 0 for WAV export

    /** Return `samples.size() / channels` (truncated), or `0` when `channels == 0`. */
    [[nodiscard]] std::size_t sample_frames() const noexcept;

    /**
     * Encode this buffer as a RIFF/WAVE byte vector.
     *
     * Delegates to free `to_wav` after checking `channels` is `1` or `2`.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `channels` is not `1` or `2`, or any validation check in free `to_wav` fails.
     * std::overflow_error
     *     If the WAV byte rate or 32-bit RIFF size limits are exceeded.
     */
    [[nodiscard]] vec<u8> to_wav(AudioEncoding encoding = AudioEncoding::Pcm16) const;
};

/**
 * Encode interleaved `f32` samples as a little-endian RIFF/WAVE byte vector.
 *
 * `Pcm16` (format 1) emits a 44-byte RIFF/WAVE header (16-byte `fmt ` chunk + `data` chunk),
 * clamps each sample to `[-1, 1]`, scales in `f64` by `32767.0`, and rounds half away from zero
 * to signed 16-bit PCM. `Float32` (format 3) emits a 58-byte header (18-byte `fmt ` chunk with
 * `cbSize = 0` + 12-byte `fact` chunk storing the frame count + `data` chunk) and writes finite
 * IEEE-754 `f32` samples unchanged.
 *
 * Parameters
 * ----------
 * samples : std::span<const f32>
 *     Interleaved finite audio samples whose length must be a multiple of `channels`.
 * sample_rate : int
 *     Sample rate in Hz (`> 0`).
 * channels : AudioChannels
 *     `Mono` (1) or `Stereo` (2).
 * encoding : AudioEncoding
 *     `Pcm16` (default) or `Float32`.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If `channels` or `encoding` is invalid, `sample_rate <= 0`, `samples.size()` is not
 *     a multiple of `channels`, or any sample is NaN or infinite.
 * std::overflow_error
 *     If WAV byte rate (`sample_rate * channels * bytes_per_sample`) exceeds `UINT32_MAX`,
 *     the RIFF chunk size exceeds `UINT32_MAX` (4 GiB limit), or total bytes overflow `size_t`.
 */
[[nodiscard]] vec<u8> to_wav(
    std::span<const f32> samples,
    int                  sample_rate,
    AudioChannels        channels,
    AudioEncoding        encoding = AudioEncoding::Pcm16
);

/**
 * Encode `audio` as WAV and write the bytes to `path`.
 *
 * Validates and encodes in memory before opening `path`, so validation or overflow errors
 * leave the filesystem untouched. `path` must name a regular file (or a non-existent path to
 * create).
 *
 * Throws
 * ------
 * std::invalid_argument, std::overflow_error
 *     Same validation and size-limit errors as `AudioBuffer::to_wav`.
 * std::filesystem::filesystem_error
 *     If `path` names a directory (`EISDIR`) or any other non-regular file such as a FIFO,
 *     socket, or character/block device (`ESPIPE`), or if opening, writing, or closing `path`
 *     fails.
 */
void write_wav(
    const std::filesystem::path& path,
    const AudioBuffer&           audio,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

/**
 * Encode interleaved `samples` as WAV and write the bytes to `path`.
 *
 * Validates and encodes in memory via `to_wav` before opening `path`, so validation or
 * overflow errors leave the filesystem untouched. `path` must name a regular file (or a
 * non-existent path to create).
 *
 * Throws
 * ------
 * std::invalid_argument, std::overflow_error
 *     Same validation and size-limit errors as `to_wav`.
 * std::filesystem::filesystem_error
 *     If `path` names a directory (`EISDIR`) or any other non-regular file such as a FIFO,
 *     socket, or character/block device (`ESPIPE`), or if opening, writing, or closing `path`
 *     fails.
 */
void write_wav(
    const std::filesystem::path& path,
    std::span<const f32>         samples,
    int                          sample_rate,
    AudioChannels                channels,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

}   // namespace symusic
