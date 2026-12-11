#pragma once

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace symusic {

/** Base tag binding a time-unit type to its scalar storage type `unit`. */
template<typename Unit>
struct TimeUnit {
    using unit = Unit;
};

/** Discrete MIDI tick unit stored as `i32` (resolution given by `Score::tpq`). */
struct Tick : TimeUnit<std::int32_t> {};

/** Musical quarter-note unit stored as `f32`. */
struct Quarter : TimeUnit<float> {};

/** Wall-clock second unit stored as `f32`. */
struct Second : TimeUnit<float> {};

/** Closed set of supported time units (`Tick`, `Quarter`, `Second`); rejects user subclasses. */
template<typename T>
concept TType = std::same_as<T, Tick> || std::same_as<T, Quarter> || std::same_as<T, Second>;

/**
 * Empty tag base inherited by every timed event type.
 *
 * Notes
 * -----
 * Holds zero data members so numeric events stay standard-layout and trivially copyable.
 */
template<TType T>
struct TimeStamp {
    using ttype = T;
    using unit  = typename T::unit;

    bool operator==(const TimeStamp&) const = default;
};

/** Wide input scalar (`i64` for `Tick`, `f64` for `Quarter`/`Second`), checked before narrowing. */
template<TType T>
using time_input_t = std::conditional_t<std::same_as<T, Tick>, std::int64_t, double>;

}   // namespace symusic
