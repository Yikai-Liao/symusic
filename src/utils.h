#pragma once

#include <cmath>
#include <concepts>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "symusic/mtype.h"

namespace symusic::detail {

// Checked time arithmetic and UTF-8 helpers (repo-private; never installed).

#if defined(__GNUC__) || defined(__clang__)
#define SYMUSIC_COLD __attribute__((cold, noinline))
#else
#define SYMUSIC_COLD
#endif

[[noreturn]] SYMUSIC_COLD void throw_i32_overflow(i64 value);
[[noreturn]] SYMUSIC_COLD void throw_f64_not_i32(f64 value);
[[noreturn]] SYMUSIC_COLD void throw_f32_overflow(const char* field_name, f64 value);
[[noreturn]] SYMUSIC_COLD void throw_non_finite(const char* field_name);

// Lossy UTF-8 decoding using the Unicode / WHATWG maximal-subpart rule:
// valid UTF-8 (including leading U+FEFF) is preserved verbatim; each maximal
// subpart of an ill-formed sequence is replaced with U+FFFD (EF BF BD).
[[nodiscard]] std::string decode_utf8_lossy(std::string_view input);

inline i32 narrow_i32(const i64 value) {
    if (!std::in_range<i32>(value)) [[unlikely]] { throw_i32_overflow(value); }
    return static_cast<i32>(value);
}

inline i32 f64_to_i32(const f64 value) {
    if (!(value >= -2147483648.0 && value <= 2147483647.0)) [[unlikely]] {
        throw_f64_not_i32(value);
    }
    return static_cast<i32>(value);
}

inline i32 round_to_i32(const f64 value) { return f64_to_i32(std::round(value)); }

inline i32 round_to_i32(const f32 value) {
    const f32 rounded = std::roundf(value);
    if (!(rounded >= -2147483648.0f && rounded < 2147483648.0f)) [[unlikely]] {
        throw_f64_not_i32(static_cast<f64>(rounded));
    }
    return static_cast<i32>(rounded);
}

inline f32 checked_f32(const f64 value, const char* const field_name) {
    if (!std::isfinite(value)) [[unlikely]] { throw_non_finite(field_name); }
    if (value < static_cast<f64>(std::numeric_limits<f32>::lowest())
        || value > static_cast<f64>(std::numeric_limits<f32>::max())) [[unlikely]] {
        throw_f32_overflow(field_name, value);
    }
    const auto out = static_cast<f32>(value);
    if (!std::isfinite(out)) [[unlikely]] { throw_f32_overflow(field_name, value); }
    return out;
}

template<typename U>
inline U add_time(const U lhs, const U rhs) {
    if constexpr (std::integral<U>) {
#if defined(__GNUC__) || defined(__clang__)
        U result;
        if (__builtin_add_overflow(lhs, rhs, &result)) [[unlikely]] {
            throw_i32_overflow(static_cast<i64>(lhs) + static_cast<i64>(rhs));
        }
        return result;
#else
        return narrow_i32(static_cast<i64>(lhs) + static_cast<i64>(rhs));
#endif
    } else {
        if (!std::isfinite(lhs) || !std::isfinite(rhs)) [[unlikely]] { throw_non_finite("time"); }
        return checked_f32(static_cast<f64>(lhs) + static_cast<f64>(rhs), "time");
    }
}

template<typename U>
inline U sub_time(const U lhs, const U rhs) {
    if constexpr (std::integral<U>) {
#if defined(__GNUC__) || defined(__clang__)
        U result;
        if (__builtin_sub_overflow(lhs, rhs, &result)) [[unlikely]] {
            throw_i32_overflow(static_cast<i64>(lhs) - static_cast<i64>(rhs));
        }
        return result;
#else
        return narrow_i32(static_cast<i64>(lhs) - static_cast<i64>(rhs));
#endif
    } else {
        if (!std::isfinite(lhs) || !std::isfinite(rhs)) [[unlikely]] { throw_non_finite("time"); }
        return checked_f32(static_cast<f64>(lhs) - static_cast<f64>(rhs), "time");
    }
}

template<TType T>
inline typename T::unit shifted_time(const typename T::unit time, const typename T::unit offset) {
    if constexpr (std::same_as<T, Tick>) {
        return add_time<i32>(time, offset);
    } else {
        if (!std::isfinite(time)) [[unlikely]] { throw_non_finite("time"); }
        if (!std::isfinite(offset)) [[unlikely]] { throw_non_finite("offset"); }
        return checked_f32(static_cast<f64>(time) + static_cast<f64>(offset), "shifted time");
    }
}

// Wide intermediate for comparisons that must not overflow or lose float precision.
template<typename U>
using wide_time_t = std::conditional_t<std::integral<U>, i64, f64>;

template<typename U>
inline U narrow_time(const wide_time_t<U> value) {
    if constexpr (std::integral<U>) {
        return narrow_i32(value);
    } else {
        return checked_f32(value, "time");
    }
}

inline i8 checked_shift_midi7(const i8 base, const i64 offset, const char* const field_name) {
    if (offset < -256 || offset > 256) [[unlikely]] {
        throw std::invalid_argument(
            std::string(field_name) + " shift offset " + std::to_string(offset) + " leaves [0, 127]"
        );
    }
    const i64 next = static_cast<i64>(base) + offset;
    if (next < 0 || next > 127) [[unlikely]] {
        throw std::invalid_argument(
            std::string("shifted ") + field_name + " must be in [0, 127], got "
            + std::to_string(next)
        );
    }
    return static_cast<i8>(next);
}

}   // namespace symusic::detail
