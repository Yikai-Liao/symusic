#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <limits>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "symusic/detail/event_fields.h"
#include "symusic/detail/tempo_map.h"
#include "symusic/event.h"
#include "utils.h"

namespace symusic::detail {

template<TType To, TType From>
[[nodiscard]] inline typename To::unit convert_scalar_f64(
    const TempoMap<From>& map, const f64 time
) {
    if constexpr (std::same_as<To, Tick>) {
        return round_to_i32(map.to_ticks_f64(time, map.tpq()));
    } else if constexpr (std::same_as<To, Quarter>) {
        return checked_f32(map.to_quarters_f64(time), "converted time");
    } else {
        return checked_f32(map.to_seconds_f64(time), "converted time");
    }
}

// Reconstruct an event of target unit To from source event of unit From with new timestamps.
template<template<class> class Event, TType To, TType From>
[[nodiscard]] inline Event<To> retime_point_event(
    const typename To::unit new_time, const Event<From>& source
) {
    Event<To> out;
    out.time = new_time;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        ((out.*std::get<I + 1>(event_fields<Event<To>>).second
          = source.*std::get<I + 1>(event_fields<Event<From>>).second),
         ...);
    }(std::make_index_sequence<event_field_count<Event<From>> - 1>{});
    return out;
}

template<TType To, TType From, template<class> class Event, std::ranges::input_range R>
    requires TimeEvent<Event<From>> && std::same_as<std::ranges::range_value_t<R>, Event<From>>
[[nodiscard]] inline vec<Event<To>> convert_point_events(const R& events, auto&& map_time) {
    vec<Event<To>> out;
    if constexpr (std::ranges::sized_range<R>) { out.reserve(std::ranges::size(events)); }
    for (const Event<From>& event : events) {
        if constexpr (std::floating_point<typename From::unit>) {
            if (!std::isfinite(event.time)) { throw_non_finite("time"); }
        }
        out.push_back(
            retime_point_event<Event, To, From>(map_time(static_cast<f64>(event.time)), event)
        );
    }
    return out;
}

// Convert Note events by mapping onset and end independently so boundaries stay aligned across
// tempo changes without cumulative rounding drift (semantics.md#converting-between-units).
template<TType To, TType From, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, Note<From>>
[[nodiscard]] inline vec<Note<To>> convert_note_events(
    const R& events, auto&& map_time, const typename To::unit min_duration
) {
    using from_unit = typename From::unit;
    using to_unit   = typename To::unit;

    vec<Note<To>> out;
    if constexpr (std::ranges::sized_range<R>) { out.reserve(std::ranges::size(events)); }

    for (const Note<From>& note : events) {
        if constexpr (std::floating_point<from_unit>) {
            if (!std::isfinite(note.time) || !std::isfinite(note.duration)) {
                throw_non_finite("note time/duration");
            }
        }
        if (note.duration < from_unit{0}) {
            throw std::invalid_argument("note duration must be non-negative during conversion");
        }

        const f64 start_in = static_cast<f64>(note.time);
        f64       end_in{};
        if constexpr (std::same_as<From, Tick>) {
            // Check 32-bit tick end overflow explicitly; float units sum in f64 to avoid f32 drift.
            end_in = static_cast<f64>(note.end());
        } else {
            end_in = start_in + static_cast<f64>(note.duration);
        }

        const to_unit start_out = map_time(start_in);
        const to_unit end_out   = map_time(end_in);
        to_unit       dur_out;
        if constexpr (std::same_as<To, Tick>) {
            dur_out = sub_time<i32>(end_out, start_out);
        } else if constexpr (std::same_as<To, From>) {
            // Preserve duration verbatim on same-unit float identity to avoid subtraction drift.
            dur_out = note.duration;
        } else {
            dur_out = checked_f32(
                static_cast<f64>(end_out) - static_cast<f64>(start_out), "converted duration"
            );
        }
        if (dur_out < min_duration) { dur_out = min_duration; }

        Note<To> converted;
        converted.time     = start_out;
        converted.duration = dur_out;
        converted.pitch    = note.pitch;
        converted.velocity = note.velocity;
        out.push_back(converted);
    }
    return out;
}

template<TType To, TType From>
[[nodiscard]] inline auto make_unit_mapper(const i32 tpq, const auto& tempos) {
    if constexpr (std::same_as<To, From>) {
        // Same-unit identity: validates finiteness without touching tpq or tempos.
        return [](const f64 time) -> typename To::unit {
            if constexpr (std::same_as<To, Tick>) {
                return round_to_i32(time);
            } else {
                return checked_f32(time, "time");
            }
        };
    } else if constexpr (std::same_as<From, Tick> && std::same_as<To, Quarter>) {
        if (tpq < 1) { throw std::invalid_argument("tpq must be >= 1"); }
        const f64 tpq_d = static_cast<f64>(tpq);
        return [tpq_d](const f64 time) -> Quarter::unit {
            return checked_f32(time / tpq_d, "converted time");
        };
    } else if constexpr (std::same_as<From, Quarter> && std::same_as<To, Tick>) {
        if (tpq < 1) { throw std::invalid_argument("tpq must be >= 1"); }
        const f64 tpq_d = static_cast<f64>(tpq);
        return [tpq_d](const f64 time) -> Tick::unit {
            if (!std::isfinite(time)) { throw_non_finite("time"); }
            return round_to_i32(time * tpq_d);
        };
    } else {
        TempoMap<From> map(tpq, tempos);
        return [map = std::move(map)](const f64 time) ->
               typename To::unit { return convert_scalar_f64<To>(map, time); };
    }
}

template<TType From>
[[nodiscard]] inline auto make_resample_mapper(
    const i32 src_tpq, const i32 target_tpq, const auto& tempos
) {
    if (src_tpq < 1) { throw std::invalid_argument("source tpq must be >= 1"); }
    if (target_tpq < 1) { throw std::invalid_argument("target tpq must be >= 1"); }
    const f64 target_d = static_cast<f64>(target_tpq);

    if constexpr (std::same_as<From, Tick>) {
        const f64 scale = target_d / static_cast<f64>(src_tpq);
        return [scale](const f64 time) -> Tick::unit { return round_to_i32(time * scale); };
    } else if constexpr (std::same_as<From, Quarter>) {
        return [target_d](const f64 time) -> Tick::unit {
            if (!std::isfinite(time)) { throw_non_finite("time"); }
            return round_to_i32(time * target_d);
        };
    } else {
        TempoMap<Second> map(src_tpq, tempos);
        return [map = std::move(map), target_d](const f64 time) -> Tick::unit {
            return round_to_i32(map.to_ticks_f64(time, target_d));
        };
    }
}

}   // namespace symusic::detail
