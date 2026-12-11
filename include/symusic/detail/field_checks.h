#pragma once

#include <bit>
#include <cmath>
#include <concepts>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

#include "symusic/mtype.h"

#if defined(_MSC_VER)
#define SYMUSIC_DETAIL_ALWAYS_INLINE __forceinline
#define SYMUSIC_DETAIL_COLD_NORETURN [[noreturn]] __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define SYMUSIC_DETAIL_ALWAYS_INLINE __attribute__((always_inline)) inline
#define SYMUSIC_DETAIL_COLD_NORETURN [[noreturn]] [[gnu::cold, gnu::noinline]]
#else
#define SYMUSIC_DETAIL_ALWAYS_INLINE inline
#define SYMUSIC_DETAIL_COLD_NORETURN [[noreturn]]
#endif

namespace symusic::detail {

// Out-of-line cold throw helpers kept off the inline validation hot paths.
SYMUSIC_DETAIL_COLD_NORETURN void throw_non_finite(const char* field_name);
SYMUSIC_DETAIL_COLD_NORETURN void throw_non_finite_field(const char* field_name);
SYMUSIC_DETAIL_COLD_NORETURN void throw_f32_field_error(const char* field_name, f64 value);
SYMUSIC_DETAIL_COLD_NORETURN void throw_f32_duration_error(f64 value);
SYMUSIC_DETAIL_COLD_NORETURN void throw_tick_range_overflow(const char* field_name, i64 value);
SYMUSIC_DETAIL_COLD_NORETURN void throw_negative_duration_i64(i64 value);
SYMUSIC_DETAIL_COLD_NORETURN void throw_int_range_oom(const char* field_name, i64 low, i64 high);
SYMUSIC_DETAIL_COLD_NORETURN void throw_int_range_error(
    const char* field_name, i64 low, i64 high, i64 value
);
SYMUSIC_DETAIL_COLD_NORETURN void throw_denominator_error(i64 value);
SYMUSIC_DETAIL_COLD_NORETURN void throw_denominator_range_error();
SYMUSIC_DETAIL_COLD_NORETURN void throw_drum_channel_error(u8 channel);

/** Narrow `value` to `f32`; throws `invalid_argument` (non-finite) or `overflow_error`. */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE f32
checked_f32(const f64 value, const char* field_name) {
    if (!(std::abs(value) <= static_cast<f64>(std::numeric_limits<f32>::max()))) [[unlikely]] {
        throw_f32_field_error(field_name, value);
    }
    return static_cast<f32>(value);
}

/** Validate finite `f32` `value`; throws `invalid_argument` if non-finite. */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE f32
checked_f32_value(const f32 value, const char* field_name) {
    if ((std::bit_cast<u32>(value) & 0x7f800000u) == 0x7f800000u) [[unlikely]] {
        throw_non_finite_field(field_name);
    }
    return value;
}

/** Validate finite `f32` duration `>= 0` (allows `-0.0f`); throws `invalid_argument`. */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE f32 checked_f32_duration_value(const f32 value) {
    const u32 bits = std::bit_cast<u32>(value);
    if (bits >= 0x7f800000u) [[unlikely]] {
        if (bits != 0x80000000u) { throw_f32_duration_error(static_cast<f64>(value)); }
    }
    return value;
}

/** Narrow wide time input to `T::unit`; throws `invalid_argument` (non-finite) or `overflow_error`.
 */
template<TType T>
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE typename T::unit checked_time_input(
    const time_input_t<T> value, const char* field_name
) {
    if constexpr (std::same_as<T, Tick>) {
        if (!std::in_range<i32>(value)) [[unlikely]] {
            throw_tick_range_overflow(field_name, value);
        }
        return static_cast<i32>(value);
    } else {
        return checked_f32(value, field_name);
    }
}

/** Validate `value >= 0` and narrow to `T::unit`; throws `invalid_argument` or `overflow_error`. */
template<TType T>
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE typename T::unit checked_duration_input(
    const time_input_t<T> value
) {
    if constexpr (std::same_as<T, Tick>) {
        if (value < 0) [[unlikely]] { throw_negative_duration_i64(value); }
        return checked_time_input<Tick>(value, "duration");
    } else {
        if (!(value >= 0.0 && value <= static_cast<f64>(std::numeric_limits<f32>::max())))
            [[unlikely]] {
            throw_f32_duration_error(value);
        }
        return static_cast<f32>(value);
    }
}

/** Validate or narrow time `value` to `T::unit`; throws `invalid_argument` or `overflow_error`. */
template<TType T, typename Input>
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE typename T::unit checked_time_value(
    const Input value, const char* field_name
) {
    if constexpr (std::same_as<T, Tick> && std::same_as<Input, i32>) {
        return value;
    } else if constexpr (!std::same_as<T, Tick> && std::same_as<Input, f32>) {
        return checked_f32_value(value, field_name);
    } else {
        return checked_time_input<T>(static_cast<time_input_t<T>>(value), field_name);
    }
}

/** Validate `value >= 0` as `T::unit`; throws `invalid_argument` or `overflow_error`. */
template<TType T, typename Input>
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE typename T::unit checked_duration_value(
    const Input value
) {
    if constexpr (std::same_as<T, Tick> && std::same_as<Input, i32>) {
        if (value < 0) [[unlikely]] { throw_negative_duration_i64(value); }
        return value;
    } else if constexpr (!std::same_as<T, Tick> && std::same_as<Input, f32>) {
        return checked_f32_duration_value(value);
    } else {
        return checked_duration_input<T>(static_cast<time_input_t<T>>(value));
    }
}

/** Validate integer `value` in `[low, high]` and `Target` range; throws `invalid_argument`. */
template<typename Target, typename Input>
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE Target
checked_int_range(const Input value, const i64 low, const i64 high, const char* field_name) {
    static_assert(std::integral<Target> && std::integral<Input>);
    if constexpr (std::is_unsigned_v<Input> && sizeof(Input) >= sizeof(i64)) {
        if (!std::in_range<i64>(value)) [[unlikely]] { throw_int_range_oom(field_name, low, high); }
    }
    const auto wide = static_cast<i64>(value);
    if (low > high
        || static_cast<u64>(wide) - static_cast<u64>(low)
               > static_cast<u64>(high) - static_cast<u64>(low)
        || !std::in_range<Target>(wide)) [[unlikely]] {
        throw_int_range_error(field_name, low, high, wide);
    }
    return static_cast<Target>(wide);
}

/** Validate MIDI time-signature denominator (power of 2 in `[1, 128]`); throws `invalid_argument`.
 */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE u8 checked_time_signature_denominator(const i64 value) {
    if (static_cast<u64>(value) - 1u >= 128u || (value & (value - 1)) != 0) [[unlikely]] {
        throw_denominator_error(value);
    }
    return static_cast<u8>(value);
}


/** Validate General MIDI program in `[0, 127]`; throws `invalid_argument`. */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE u8 checked_program(const i64 value) {
    return checked_int_range<u8>(value, 0, 127, "program");
}

/** Validate ticks-per-quarter in `[1, INT32_MAX]`; throws `invalid_argument`. */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE i32 checked_tpq(const i64 value) {
    return checked_int_range<i32>(value, 1, std::numeric_limits<i32>::max(), "tpq");
}


/** Validate optional MIDI channel (`[0, 15]`, and `9` when `is_drum` is true); throws `invalid_argument`. */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE std::optional<u8> checked_track_channel(
    const std::optional<i64> channel, const bool is_drum
) {
    if (!channel.has_value()) { return std::nullopt; }
    const u8 ch = checked_int_range<u8>(*channel, 0, 15, "channel");
    if (is_drum && ch != 9u) [[unlikely]] { throw_drum_channel_error(ch); }
    return ch;
}

/** Validate stored optional `u8` MIDI channel against `is_drum`; throws `invalid_argument`. */
[[nodiscard]] SYMUSIC_DETAIL_ALWAYS_INLINE std::optional<u8> checked_stored_track_channel(
    const std::optional<u8> channel, const bool is_drum
) {
    if (!channel.has_value()) { return std::nullopt; }
    return checked_track_channel(static_cast<i64>(*channel), is_drum);
}

}   // namespace symusic::detail
