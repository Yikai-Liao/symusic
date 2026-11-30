#pragma once

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace symusic {

template<typename Unit>
struct TimeUnit {
    using unit = Unit;
};

struct Tick : TimeUnit<std::int32_t> {};
struct Quarter : TimeUnit<float> {};
struct Second : TimeUnit<float> {};

// Closed unit concept: rejects user-defined TimeUnit subclasses at compile time.
template<typename T>
concept TType = std::same_as<T, Tick> || std::same_as<T, Quarter> || std::same_as<T, Second>;

// Empty tag base (zero data members) so every numeric event stays std::is_standard_layout
// and std::is_trivially_copyable.
template<TType T>
struct TimeStamp {
    using ttype = T;
    using unit  = typename T::unit;

    bool operator==(const TimeStamp&) const = default;
};

// Native wide numeric inputs, range-checked at runtime before narrowing to storage types.
template<TType T>
using time_input_t = std::conditional_t<std::same_as<T, Tick>, std::int64_t, double>;

}   // namespace symusic
