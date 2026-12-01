#pragma once

#include <cmath>
#include <concepts>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "symusic/event.h"

namespace symusic::detail {

/**
 * Single-authority `(name, member_ptr)` descriptors for each `TimeEvent`.
 *
 * Notes
 * -----
 * Field order defines the column layout of `EventColumns`, `events_from_columns`, and NumPy views.
 */
template<TimeEvent E>
inline constexpr auto event_fields = std::tuple{};

template<TType T>
inline constexpr auto event_fields<Note<T>> = std::tuple{
    std::pair<std::string_view, decltype(&Note<T>::time)>{"time", &Note<T>::time},
    std::pair<std::string_view, decltype(&Note<T>::duration)>{"duration", &Note<T>::duration},
    std::pair<std::string_view, decltype(&Note<T>::pitch)>{"pitch", &Note<T>::pitch},
    std::pair<std::string_view, decltype(&Note<T>::velocity)>{"velocity", &Note<T>::velocity},
};

template<TType T>
inline constexpr auto event_fields<Pedal<T>> = std::tuple{
    std::pair<std::string_view, decltype(&Pedal<T>::time)>{"time", &Pedal<T>::time},
    std::pair<std::string_view, decltype(&Pedal<T>::duration)>{"duration", &Pedal<T>::duration},
};

template<TType T>
inline constexpr auto event_fields<ControlChange<T>> = std::tuple{
    std::pair<std::string_view, decltype(&ControlChange<T>::time)>{"time", &ControlChange<T>::time},
    std::pair<std::string_view, decltype(&ControlChange<T>::number)>{
        "number", &ControlChange<T>::number
    },
    std::pair<std::string_view, decltype(&ControlChange<T>::value)>{
        "value", &ControlChange<T>::value
    },
};

template<TType T>
inline constexpr auto event_fields<TimeSignature<T>> = std::tuple{
    std::pair<std::string_view, decltype(&TimeSignature<T>::time)>{"time", &TimeSignature<T>::time},
    std::pair<std::string_view, decltype(&TimeSignature<T>::numerator)>{
        "numerator", &TimeSignature<T>::numerator
    },
    std::pair<std::string_view, decltype(&TimeSignature<T>::denominator)>{
        "denominator", &TimeSignature<T>::denominator
    },
};

template<TType T>
inline constexpr auto event_fields<KeySignature<T>> = std::tuple{
    std::pair<std::string_view, decltype(&KeySignature<T>::time)>{"time", &KeySignature<T>::time},
    std::pair<std::string_view, decltype(&KeySignature<T>::fifths)>{
        "fifths", &KeySignature<T>::fifths
    },
    std::pair<std::string_view, decltype(&KeySignature<T>::minor)>{
        "minor", &KeySignature<T>::minor
    },
};

template<TType T>
inline constexpr auto event_fields<Tempo<T>> = std::tuple{
    std::pair<std::string_view, decltype(&Tempo<T>::time)>{"time", &Tempo<T>::time},
    std::pair<std::string_view, decltype(&Tempo<T>::mspq)>{"mspq", &Tempo<T>::mspq},
};

template<TType T>
inline constexpr auto event_fields<PitchBend<T>> = std::tuple{
    std::pair<std::string_view, decltype(&PitchBend<T>::time)>{"time", &PitchBend<T>::time},
    std::pair<std::string_view, decltype(&PitchBend<T>::value)>{"value", &PitchBend<T>::value},
};

template<TType T>
inline constexpr auto event_fields<TextEvent<T>> = std::tuple{
    std::pair<std::string_view, decltype(&TextEvent<T>::time)>{"time", &TextEvent<T>::time},
    std::pair<std::string_view, decltype(&TextEvent<T>::text)>{"text", &TextEvent<T>::text},
};

/** Unqualified type name of `E` (e.g., `"Note"`), used for formatting and diagnostics. */
template<TimeEvent E>
inline constexpr std::string_view event_name{};

template<TType T>
inline constexpr std::string_view event_name<Note<T>> = "Note";
template<TType T>
inline constexpr std::string_view event_name<Pedal<T>> = "Pedal";
template<TType T>
inline constexpr std::string_view event_name<ControlChange<T>> = "ControlChange";
template<TType T>
inline constexpr std::string_view event_name<TimeSignature<T>> = "TimeSignature";
template<TType T>
inline constexpr std::string_view event_name<KeySignature<T>> = "KeySignature";
template<TType T>
inline constexpr std::string_view event_name<Tempo<T>> = "Tempo";
template<TType T>
inline constexpr std::string_view event_name<PitchBend<T>> = "PitchBend";
template<TType T>
inline constexpr std::string_view event_name<TextEvent<T>> = "TextEvent";

template<TimeEvent E>
inline constexpr std::size_t event_field_count = std::tuple_size_v<decltype(event_fields<E>)>;

template<TimeEvent E, std::size_t I>
using EventField
    = std::remove_cvref_t<decltype(std::declval<E>().*std::get<I>(event_fields<E>).second)>;

/** Column storage type for `EventColumns<E>` (`KeySignature::minor` is `u8`, not `bool`). */
template<TimeEvent E, std::size_t I>
using ColumnValue = std::
    conditional_t<std::same_as<E, KeySignature<typename E::ttype>> && I == 2, u8, EventField<E, I>>;

/** Invoke `visit(field_name, member_ptr)` for each field of `E` in descriptor order. */
template<TimeEvent E>
constexpr void for_event_field(auto&& visit) {
    std::apply(
        [&](const auto&... fields) { (visit(fields.first, fields.second), ...); }, event_fields<E>
    );
}

/** Narrow `value` to `f32`; throws `invalid_argument` (non-finite) or `overflow_error`. */
[[nodiscard]] inline f32 checked_f32(const f64 value, const char* field_name) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(std::string(field_name) + " must be finite");
    }
    if (value < static_cast<f64>(std::numeric_limits<f32>::lowest())
        || value > static_cast<f64>(std::numeric_limits<f32>::max())) {
        throw std::overflow_error(
            std::string(field_name) + " exceeds finite float32 range, got " + std::to_string(value)
        );
    }
    return static_cast<f32>(value);
}

/** Narrow wide time input to `T::unit`; throws `invalid_argument` (non-finite) or `overflow_error`.
 */
template<TType T>
[[nodiscard]] inline typename T::unit checked_time_input(
    const time_input_t<T> value, const char* const field_name
) {
    if constexpr (std::same_as<T, Tick>) {
        if (!std::in_range<i32>(value)) {
            throw std::overflow_error(
                std::string(field_name) + " must fit in 32-bit Tick range, got "
                + std::to_string(value)
            );
        }
        return static_cast<i32>(value);
    } else {
        return checked_f32(value, field_name);
    }
}

/** Validate `value >= 0` and narrow to `T::unit`; throws `invalid_argument` or `overflow_error`. */
template<TType T>
[[nodiscard]] inline typename T::unit checked_duration_input(const time_input_t<T> value) {
    if (value < 0) {
        throw std::invalid_argument("duration must be non-negative, got " + std::to_string(value));
    }
    return checked_time_input<T>(value, "duration");
}

/** Validate integer `value` in `[low, high]` and `Target` range; throws `invalid_argument`. */
template<typename Target, typename Input>
[[nodiscard]] inline Target checked_int_range(
    const Input value, const i64 low, const i64 high, const char* const field_name
) {
    static_assert(std::integral<Target> && std::integral<Input>);
    if (!std::in_range<i64>(value)) {
        throw std::invalid_argument(
            std::string(field_name) + " must be in [" + std::to_string(low) + ", "
            + std::to_string(high) + "]"
        );
    }
    const auto wide = static_cast<i64>(value);
    if (wide < low || wide > high || !std::in_range<Target>(wide)) {
        throw std::invalid_argument(
            std::string(field_name) + " must be in [" + std::to_string(low) + ", "
            + std::to_string(high) + "], got " + std::to_string(wide)
        );
    }
    return static_cast<Target>(wide);
}

/** Validate MIDI time-signature denominator (power of 2 in `[1, 128]`); throws `invalid_argument`.
 */
[[nodiscard]] inline u8 checked_time_signature_denominator(const i64 value) {
    if (value < 1 || value > 128 || (value & (value - 1)) != 0) {
        throw std::invalid_argument(
            "denominator must be a power of 2 in [1, 128], got " + std::to_string(value)
        );
    }
    return static_cast<u8>(value);
}

/**
 * Single-authority validator for field `I` of event `E`.
 *
 * Shared by event constructors and `events_from_columns`.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If `value` violates the field's domain constraint or is non-finite.
 * std::overflow_error
 *     If a time or duration input leaves the range of `E::unit`.
 */
template<TimeEvent E, std::size_t I, typename Input>
[[nodiscard]] inline EventField<E, I> checked_event_field(const Input value) {
    using T = typename E::ttype;
    if constexpr (I == 0) {
        return checked_time_input<T>(static_cast<time_input_t<T>>(value), "time");
    } else if constexpr (std::same_as<E, Note<T>>) {
        if constexpr (I == 1) {
            return checked_duration_input<T>(static_cast<time_input_t<T>>(value));
        } else if constexpr (I == 2) {
            return checked_int_range<i8>(value, 0, 127, "pitch");
        } else {
            return checked_int_range<i8>(value, 0, 127, "velocity");
        }
    } else if constexpr (std::same_as<E, Pedal<T>>) {
        return checked_duration_input<T>(static_cast<time_input_t<T>>(value));
    } else if constexpr (std::same_as<E, ControlChange<T>>) {
        if constexpr (I == 1) {
            return checked_int_range<u8>(value, 0, 127, "number");
        } else {
            return checked_int_range<u8>(value, 0, 127, "value");
        }
    } else if constexpr (std::same_as<E, TimeSignature<T>>) {
        if constexpr (I == 1) {
            return checked_int_range<u8>(value, 1, 255, "numerator");
        } else {
            if (!std::in_range<i64>(value)) {
                throw std::invalid_argument("denominator must be a power of 2 in [1, 128]");
            }
            return checked_time_signature_denominator(static_cast<i64>(value));
        }
    } else if constexpr (std::same_as<E, KeySignature<T>>) {
        if constexpr (I == 1) {
            return checked_int_range<i8>(value, -7, 7, "fifths");
        } else {
            if constexpr (std::same_as<std::remove_cvref_t<Input>, bool>) {
                return value;
            } else {
                return checked_int_range<u8>(value, 0, 1, "minor") != 0;
            }
        }
    } else if constexpr (std::same_as<E, Tempo<T>>) {
        return checked_int_range<i32>(value, 1, std::numeric_limits<i32>::max(), "mspq");
    } else if constexpr (std::same_as<E, PitchBend<T>>) {
        return checked_int_range<i32>(value, -8192, 8191, "value");
    }
}

/** Construct `E` from validated field values, routing `Tempo` through `Tempo::from_mspq`. */
template<TimeEvent E>
[[nodiscard]] inline E make_event_from_validated(auto&&... args) {
    using T = typename E::ttype;
    if constexpr (std::same_as<E, Tempo<T>>) {
        return Tempo<T>::from_mspq(std::forward<decltype(args)>(args)...);
    } else {
        return E(std::forward<decltype(args)>(args)...);
    }
}

}   // namespace symusic::detail
