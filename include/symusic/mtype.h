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

class ParseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

enum class SortOrder : u8 { Ascending, Descending };
enum class ByteOverflow : u8 { Raise, Clamp };
enum class ClipMode : u8 { Keep, Drop, Cut };
enum class PianorollMode : u8 { Onset, Frame, Offset };
enum class AudioChannels : u8 { Mono = 1, Stereo = 2 };
enum class AudioEncoding : u8 { Pcm16, Float32 };

struct MidiReadOptions {
    ByteOverflow overflow = ByteOverflow::Raise;
};

struct ClipOptions {
    ClipMode head = ClipMode::Drop;
    ClipMode tail = ClipMode::Keep;
};

struct PianorollOptions {
    vec<PianorollMode> modes           = {PianorollMode::Frame, PianorollMode::Onset};
    std::pair<u8, u8>  pitch_range     = {0, 128};   // half-open [low, high)
    bool               encode_velocity = false;
};

}   // namespace symusic
