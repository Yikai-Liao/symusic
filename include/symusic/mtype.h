#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "symusic/time_unit.h"

namespace symusic {

using i8  = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using f32 = float;
using f64 = double;

template<typename T>
using vec = std::vector<T>;

/** Thrown when input bytes violate a file format specification (e.g., malformed MIDI). */
class ParseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/** Sort direction for event and track ordering operations. */
enum class SortOrder : u8 { Ascending, Descending };

/** Policy for MIDI channel data bytes exceeding 127: throw `ParseError` or clamp to 127. */
enum class ByteOverflow : u8 { Raise, Clamp };

/** Boundary policy for notes straddling a `clip` window: keep unchanged, drop, or trim. */
enum class ClipMode : u8 { Keep, Drop, Cut };

/** Piano-roll channel: onset tick (`Onset`), span `[time, end)` (`Frame`), or end (`Offset`). */
enum class PianorollMode : u8 { Onset, Frame, Offset };

/** Interleaved audio channel layout; enumerator value equals the channel count. */
enum class AudioChannels : u8 { Mono = 1, Stereo = 2 };

/** Sample encoding for WAV export: signed 16-bit PCM or IEEE-754 32-bit float. */
enum class AudioEncoding : u8 { Pcm16, Float32 };

/** Options for `Score::from_midi` and `Score::read_midi`. */
struct MidiReadOptions {
    ByteOverflow overflow = ByteOverflow::Raise;
};

/**
 * Boundary policies for notes straddling `[start, end)` in `clip`.
 *
 * `head` applies to notes starting before `start`; `tail` applies to notes ending after `end`.
 */
struct ClipOptions {
    ClipMode head = ClipMode::Drop;
    ClipMode tail = ClipMode::Keep;
};

/**
 * Options for `Track::pianoroll` and `Score::pianoroll`.
 *
 * `pitch_range` is half-open `[low, high)` requiring `0 <= low < high <= 128`. Active cells store
 * `note.velocity` when `encode_velocity` is true, or `1` when false.
 */
struct PianorollOptions {
    vec<PianorollMode> modes           = {PianorollMode::Frame, PianorollMode::Onset};
    std::pair<u8, u8>  pitch_range     = {u8{0}, u8{128}};
    bool               encode_velocity = false;
};

}   // namespace symusic
