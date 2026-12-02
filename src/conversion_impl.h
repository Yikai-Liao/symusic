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
#include "symusic/event.h"
#include "utils.h"

namespace symusic::detail {

constexpr i32 kDefaultMspq = 500000;   // 120 qpm

// Piecewise-linear f64 tempo map integrating outward from time 0 in both directions.
// Works over any input range of Tempo<From> (std::vector or pyvec::PyVec).
template<TType From>
class TempoMap {
public:
    using from_unit = typename From::unit;

    template<std::ranges::input_range R>
        requires std::same_as<std::ranges::range_value_t<R>, Tempo<From>>
    TempoMap(const i32 tpq, const R& tempo_range) : tpq_(static_cast<f64>(tpq)) {
        if (tpq < 1) {
            throw std::invalid_argument("tpq must be >= 1, got " + std::to_string(tpq));
        }

        vec<Tempo<From>> sorted;
        for (const Tempo<From>& t : tempo_range) {
            if constexpr (std::floating_point<from_unit>) {
                if (!std::isfinite(t.time)) {
                    throw std::invalid_argument("tempo time must be finite");
                }
            }
            if (t.mspq <= 0) {
                throw std::invalid_argument(
                    "tempo mspq must be positive, got " + std::to_string(t.mspq)
                );
            }
            sorted.push_back(t);
        }

        std::stable_sort(sorted.begin(), sorted.end(), [](const auto& lhs, const auto& rhs) {
            return lhs.time < rhs.time;
        });

        // Deduplicate equal timestamps keeping the last tempo in list order (semantics.md).
        vec<Tempo<From>> unique_tempos;
        unique_tempos.reserve(sorted.size() + 1);
        for (const Tempo<From>& t : sorted) {
            if (!unique_tempos.empty() && unique_tempos.back().time == t.time) {
                unique_tempos.back() = t;
            } else {
                unique_tempos.push_back(t);
            }
        }

        // Anchor time 0 so 0 maps to 0 in every unit; carry an active negative-time tempo across 0.
        const auto zero_it = std::lower_bound(
            unique_tempos.begin(),
            unique_tempos.end(),
            from_unit{0},
            [](const Tempo<From>& t, const from_unit zero) { return t.time < zero; }
        );
        const auto origin = static_cast<std::size_t>(zero_it - unique_tempos.begin());
        if (zero_it == unique_tempos.end() || zero_it->time != from_unit{0}) {
            const i32 active_mspq
                = (zero_it == unique_tempos.begin()) ? kDefaultMspq : std::prev(zero_it)->mspq;
            Tempo<From> anchor;
            anchor.time = from_unit{0};
            anchor.mspq = active_mspq;
            unique_tempos.insert(zero_it, anchor);
        }

        const std::size_t count = unique_tempos.size();
        from_times_.reserve(count + 1);
        mspqs_.reserve(count);
        for (const Tempo<From>& t : unique_tempos) {
            from_times_.push_back(static_cast<f64>(t.time));
            mspqs_.push_back(static_cast<f64>(t.mspq));
        }
        from_times_.push_back(std::numeric_limits<f64>::infinity());

        // Integrate seconds and quarters in f64 outward from the origin.
        sec_times_.assign(count, 0.0);
        quarter_times_.assign(count, 0.0);

        if constexpr (std::same_as<From, Tick>) {
            for (std::size_t i = 0; i < count; ++i) { quarter_times_[i] = from_times_[i] / tpq_; }
            for (std::size_t i = origin + 1; i < count; ++i) {
                const f64 sec_per_tick = mspqs_[i - 1] / (1000000.0 * tpq_);
                sec_times_[i]
                    = sec_times_[i - 1] + sec_per_tick * (from_times_[i] - from_times_[i - 1]);
            }
            for (std::size_t i = origin; i > 0; --i) {
                const f64 sec_per_tick = mspqs_[i - 1] / (1000000.0 * tpq_);
                sec_times_[i - 1]
                    = sec_times_[i] + sec_per_tick * (from_times_[i - 1] - from_times_[i]);
            }
        } else if constexpr (std::same_as<From, Quarter>) {
            for (std::size_t i = 0; i < count; ++i) { quarter_times_[i] = from_times_[i]; }
            for (std::size_t i = origin + 1; i < count; ++i) {
                const f64 sec_per_q = mspqs_[i - 1] / 1000000.0;
                sec_times_[i]
                    = sec_times_[i - 1] + sec_per_q * (from_times_[i] - from_times_[i - 1]);
            }
            for (std::size_t i = origin; i > 0; --i) {
                const f64 sec_per_q = mspqs_[i - 1] / 1000000.0;
                sec_times_[i - 1]
                    = sec_times_[i] + sec_per_q * (from_times_[i - 1] - from_times_[i]);
            }
        } else {
            for (std::size_t i = 0; i < count; ++i) { sec_times_[i] = from_times_[i]; }
            for (std::size_t i = origin + 1; i < count; ++i) {
                const f64 q_per_sec = 1000000.0 / mspqs_[i - 1];
                quarter_times_[i]
                    = quarter_times_[i - 1] + q_per_sec * (from_times_[i] - from_times_[i - 1]);
            }
            for (std::size_t i = origin; i > 0; --i) {
                const f64 q_per_sec = 1000000.0 / mspqs_[i - 1];
                quarter_times_[i - 1]
                    = quarter_times_[i] + q_per_sec * (from_times_[i - 1] - from_times_[i]);
            }
        }
        quarter_times_.push_back(std::numeric_limits<f64>::infinity());
    }

    [[nodiscard]] f64 to_quarters_f64(const f64 time) const {
        if (!std::isfinite(time)) { throw_non_finite("time"); }
        if constexpr (std::same_as<From, Tick>) {
            return time / tpq_;
        } else if constexpr (std::same_as<From, Quarter>) {
            return time;
        } else {
            if (time < from_times_.front()) {
                const f64 q_per_sec = 1000000.0 / static_cast<f64>(kDefaultMspq);
                return quarter_times_.front() + q_per_sec * (time - from_times_.front());
            }
            const std::size_t idx       = from_segment(time);
            const f64         q_per_sec = 1000000.0 / mspqs_[idx];
            return quarter_times_[idx] + q_per_sec * (time - from_times_[idx]);
        }
    }

    [[nodiscard]] f64 to_seconds_f64(const f64 time) const {
        if (!std::isfinite(time)) { throw_non_finite("time"); }
        if constexpr (std::same_as<From, Second>) {
            return time;
        } else {
            if (time < from_times_.front()) {
                const f64 factor = std::same_as<From, Tick> ?
                                       static_cast<f64>(kDefaultMspq) / (1000000.0 * tpq_) :
                                       static_cast<f64>(kDefaultMspq) / 1000000.0;
                return sec_times_.front() + factor * (time - from_times_.front());
            }
            const std::size_t idx    = from_segment(time);
            const f64         factor = std::same_as<From, Tick> ? mspqs_[idx] / (1000000.0 * tpq_) :
                                                                  mspqs_[idx] / 1000000.0;
            return sec_times_[idx] + factor * (time - from_times_[idx]);
        }
    }

    // Inverse mapping from f64 quarters to f64 seconds (used by Score<Second>::beats/downbeats).
    [[nodiscard]] f64 quarters_to_seconds_f64(const f64 quarter) const {
        if (!std::isfinite(quarter)) { throw_non_finite("quarter"); }
        if (quarter < quarter_times_.front()) {
            const f64 sec_per_q = static_cast<f64>(kDefaultMspq) / 1000000.0;
            return sec_times_.front() + sec_per_q * (quarter - quarter_times_.front());
        }
        const auto pos  = std::upper_bound(quarter_times_.begin(), quarter_times_.end(), quarter)
                          - quarter_times_.begin();
        const auto last = static_cast<std::ptrdiff_t>(quarter_times_.size()) - 2;
        const auto idx  = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(pos - 1, 0, last));
        const f64  sec_per_q = mspqs_[idx] / 1000000.0;
        return sec_times_[idx] + sec_per_q * (quarter - quarter_times_[idx]);
    }

    [[nodiscard]] f64 to_ticks_f64(const f64 time, const f64 target_tpq) const {
        if (!std::isfinite(time)) { throw_non_finite("time"); }
        if constexpr (std::same_as<From, Tick>) {
            return time * (target_tpq / tpq_);
        } else {
            return to_quarters_f64(time) * target_tpq;
        }
    }

    template<TType To>
    [[nodiscard]] typename To::unit convert_scalar_f64(const f64 time) const {
        if constexpr (std::same_as<To, Tick>) {
            return round_to_i32(to_ticks_f64(time, tpq_));
        } else if constexpr (std::same_as<To, Quarter>) {
            return checked_f32(to_quarters_f64(time), "converted time");
        } else {
            return checked_f32(to_seconds_f64(time), "converted time");
        }
    }

    [[nodiscard]] Tick::unit resample_scalar_f64(const f64 time, const f64 target_tpq) const {
        return round_to_i32(to_ticks_f64(time, target_tpq));
    }

    [[nodiscard]] f64 tpq() const noexcept { return tpq_; }

private:
    [[nodiscard]] std::size_t from_segment(const f64 time) const noexcept {
        const auto pos
            = std::upper_bound(from_times_.begin(), from_times_.end(), time) - from_times_.begin();
        const auto last = static_cast<std::ptrdiff_t>(from_times_.size()) - 2;
        return static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(pos - 1, 0, last));
    }

    f64      tpq_;
    vec<f64> from_times_;
    vec<f64> sec_times_;
    vec<f64> quarter_times_;
    vec<f64> mspqs_;
};

// Reconstruct an event of target unit To from source event of unit From with new timestamps.
template<template<class> class Event, TType To, TType From>
[[nodiscard]] inline Event<To> retime_point_event(
    const typename To::unit new_time, const Event<From>& source
) {
    Event<To> out;
    out.time = new_time;
    if constexpr (std::same_as<Event<From>, ControlChange<From>>) {
        out.number = source.number;
        out.value  = source.value;
    } else if constexpr (std::same_as<Event<From>, TimeSignature<From>>) {
        out.numerator   = source.numerator;
        out.denominator = source.denominator;
    } else if constexpr (std::same_as<Event<From>, KeySignature<From>>) {
        out.fifths = source.fifths;
        out.minor  = source.minor;
    } else if constexpr (std::same_as<Event<From>, Tempo<From>>) {
        out.mspq = source.mspq;
    } else if constexpr (std::same_as<Event<From>, PitchBend<From>>) {
        out.value = source.value;
    } else if constexpr (std::same_as<Event<From>, TextEvent<From>>) {
        out.text = source.text;
    }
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

// Convert Note events by mapping onset and end independently
// (semantics.md#converting-between-units).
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
            // Check 32-bit tick end overflow explicitly per semantics.md.
            end_in = static_cast<f64>(note.end());
        } else {
            end_in = start_in + static_cast<f64>(note.duration);
        }

        const to_unit start_out = map_time(start_in);
        const to_unit end_out   = map_time(end_in);
        to_unit       dur_out{};
        if constexpr (std::same_as<To, Tick>) {
            dur_out = sub_time<i32>(end_out, start_out);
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
        // Same-unit identity: validates finiteness without touching tempos.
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
               typename To::unit { return map.template convert_scalar_f64<To>(time); };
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
            return map.resample_scalar_f64(time, target_d);
        };
    }
}

}   // namespace symusic::detail
