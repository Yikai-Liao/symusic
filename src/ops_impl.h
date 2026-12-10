#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>

#include "symusic/detail/event_fields.h"
#include "symusic/event.h"
#include "utils.h"

namespace symusic::detail {

[[nodiscard]] inline auto track_sort_key(
    const bool is_drum, const u8 program, const std::string_view name, const std::size_t note_count
) noexcept {
    return std::tuple{is_drum, program, name, note_count};
}

// Default sort keys per semantics.md#sort-keys:
//   Note -> (time, duration, pitch, velocity)
//   Every other event (including ControlChange) -> time
template<TimeEvent E>
[[nodiscard]] inline auto event_sort_key(const E& event) noexcept {
    if constexpr (std::same_as<E, Note<typename E::ttype>>) {
        return std::tie(event.time, event.duration, event.pitch, event.velocity);
    } else {
        return event.time;
    }
}

template<TimeEvent E>
[[nodiscard]] inline auto event_less(const SortOrder order) noexcept {
    return [order](const E& lhs, const E& rhs) noexcept {
        // Swap operands (not `!(lhs < rhs)`) to keep strict weak ordering for stable_sort.
        if (order == SortOrder::Descending) { return event_sort_key(rhs) < event_sort_key(lhs); }
        return event_sort_key(lhs) < event_sort_key(rhs);
    };
}

template<TimeEvent E, std::ranges::random_access_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
inline void sort_events_in_range(R& events, const SortOrder order = SortOrder::Ascending) {
    std::stable_sort(std::ranges::begin(events), std::ranges::end(events), event_less<E>(order));
}

template<std::ranges::input_range R>
[[nodiscard]] inline bool is_sorted_by(const R& events, const auto& cmp) {
    auto       it  = std::ranges::begin(events);
    const auto end = std::ranges::end(events);
    if (it == end) { return true; }
    auto prev = it;
    ++it;
    for (; it != end; ++prev, ++it) {
        if (cmp(*it, *prev)) { return false; }
    }
    return true;
}

template<TimeEvent E>
[[nodiscard]] inline wide_time_t<typename E::unit> wide_end(const E& event) {
    using wide = wide_time_t<typename E::unit>;
    if constexpr (HasDuration<E>) {
        return static_cast<wide>(event.time) + static_cast<wide>(event.duration);
    } else {
        return static_cast<wide>(event.time);
    }
}

template<TimeEvent E, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
[[nodiscard]] inline std::optional<typename E::unit> events_start(const R& events) {
    using unit = typename E::unit;
    std::optional<unit> earliest;
    for (const E& event : events) {
        if (!earliest.has_value() || event.time < *earliest) { earliest = event.time; }
    }
    return earliest;
}

template<TimeEvent E, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
[[nodiscard]] inline std::optional<typename E::unit> events_end(const R& events) {
    using unit = typename E::unit;
    std::optional<unit> latest;
    for (const E& event : events) {
        unit candidate{};
        if constexpr (HasDuration<E>) {
            candidate = event.end();
        } else {
            candidate = event.time;
        }
        if (!latest.has_value() || candidate > *latest) { latest = candidate; }
    }
    return latest;
}

// Derive closed sustain regions from CC64 controls (press >= 64, release < 64).
// Same-time CC64 events preserve list order via std::stable_sort by time alone.
template<TType T, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, ControlChange<T>>
[[nodiscard]] inline vec<Pedal<T>> derive_pedals(const R& controls) {
    using unit = typename T::unit;
    vec<const ControlChange<T>*> sustain;
    for (const ControlChange<T>& control : controls) {
        if (control.number == 64) {
            if constexpr (std::floating_point<unit>) {
                if (!std::isfinite(control.time)) { throw_non_finite("control time"); }
            }
            sustain.push_back(&control);
        }
    }
    std::stable_sort(
        sustain.begin(),
        sustain.end(),
        [](const ControlChange<T>* lhs, const ControlChange<T>* rhs) {
            return lhs->time < rhs->time;
        }
    );

    // Nested presses while down are ignored (first press wins); unmatched releases and unclosed
    // trailing presses are dropped.
    vec<Pedal<T>>       result;
    std::optional<unit> press_time;
    for (const ControlChange<T>* control : sustain) {
        if (control->value >= 64) {
            if (!press_time.has_value()) { press_time = control->time; }
        } else if (press_time.has_value()) {
            const unit dur = sub_time<unit>(control->time, *press_time);
            result.emplace_back(
                static_cast<time_input_t<T>>(*press_time), static_cast<time_input_t<T>>(dur)
            );
            press_time.reset();
        }
    }
    return result;
}

// Validate [start, end) clip bounds per semantics.md#clip.
template<TType T>
[[nodiscard]] inline std::pair<typename T::unit, typename T::unit> checked_clip_bounds(
    const time_input_t<T> start, const time_input_t<T> end
) {
    const auto s = checked_time_input<T>(start, "start");
    const auto e = checked_time_input<T>(end, "end");
    if (start > end) {
        throw std::invalid_argument(
            "clip start must be <= end, got start=" + std::to_string(start)
            + ", end=" + std::to_string(end)
        );
    }
    return {s, e};
}

// Half-open [start, end) selection for point events (controls, pitch bends, lyrics, markers).
template<TimeEvent E, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
[[nodiscard]] inline vec<E> clip_point_events(
    const R& events, const typename E::unit start, const typename E::unit end
) {
    using unit = typename E::unit;
    vec<E> result;
    if constexpr (!std::floating_point<unit>) {
        if (start == end) { return result; }
    }
    for (const E& event : events) {
        if constexpr (std::floating_point<unit>) {
            if (!std::isfinite(event.time)) {
                throw std::invalid_argument("clip: event time must be finite");
            }
        }
        if (start < end && event.time >= start && event.time < end) { result.push_back(event); }
    }
    return result;
}

inline void validate_clip_mode(const ClipMode mode, const char* const name) {
    if (mode != ClipMode::Keep && mode != ClipMode::Drop && mode != ClipMode::Cut) {
        throw std::invalid_argument(std::string("invalid ClipMode for ") + name);
    }
}

inline void validate_clip_options(const ClipOptions& opts) {
    validate_clip_mode(opts.head, "head");
    validate_clip_mode(opts.tail, "tail");
}

// Clip notes over half-open [start, end) with head/tail ClipMode (semantics.md#clip).
template<TType T, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, Note<T>>
[[nodiscard]] inline vec<Note<T>> clip_notes(
    const R&               notes,
    const typename T::unit start,
    const typename T::unit end,
    const ClipOptions&     opts
) {
    vec<Note<T>>   result;
    using unit     = typename T::unit;
    using wide     = wide_time_t<unit>;
    const wide w_s = static_cast<wide>(start);
    const wide w_e = static_cast<wide>(end);

    for (const Note<T>& note : notes) {
        if constexpr (std::floating_point<unit>) {
            if (!std::isfinite(note.time) || !std::isfinite(note.duration)) {
                throw std::invalid_argument("note time and duration must be finite in clip");
            }
        }
        if (note.duration < unit{0}) {
            throw std::invalid_argument("note duration must be non-negative in clip");
        }
        if (start == end) { continue; }
        const wide n_s = static_cast<wide>(note.time);
        if (note.duration == unit{0}) {
            // Zero-duration notes have neither head nor tail; kept iff time in [start, end).
            if (n_s >= w_s && n_s < w_e) { result.push_back(note); }
            continue;
        }
        const wide n_e = n_s + static_cast<wide>(note.duration);
        // Touching the window without entering it (n_e <= start or n_s >= end) is dropped.
        if (n_e <= w_s || n_s >= w_e) { continue; }

        const bool has_head = n_s < w_s;
        const bool has_tail = n_e > w_e;
        if ((has_head && opts.head == ClipMode::Drop)
            || (has_tail && opts.tail == ClipMode::Drop)) {
            continue;
        }
        const bool cut_head = has_head && opts.head == ClipMode::Cut;
        const bool cut_tail = has_tail && opts.tail == ClipMode::Cut;
        if (!cut_head && !cut_tail) {
            result.push_back(note);
            continue;
        }
        const wide new_s   = cut_head ? w_s : n_s;
        const wide new_e   = cut_tail ? w_e : n_e;
        Note<T>    clipped = note;
        clipped.time       = narrow_time<unit>(new_s);
        clipped.duration   = narrow_time<unit>(new_e - new_s);
        result.push_back(clipped);
    }
    return result;
}

// Select the last active event at or before the left boundary (last in list order on ties).
// Each caller defines its right boundary and how to map the retained times.
template<TimeEvent E, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
[[nodiscard]] inline vec<E> select_state_events(
    const R&               events,
    const typename E::unit start,
    const typename E::unit new_start,
    auto&&                 inside,
    auto&&                 map_time
) {
    std::optional<E> active;
    vec<E>           result;
    for (const E& event : events) {
        // Evaluate `inside` unconditionally so callers validate finiteness for every event,
        // including events at or before `start`.
        const bool in_range = inside(event.time);
        if (event.time <= start) {
            // `>=` breaks equal-time ties in favor of the last event in list order.
            if (!active || event.time >= active->time) { active = event; }
        } else if (in_range) {
            result.push_back(event);
            result.back().time = map_time(event.time);
        }
    }
    if (active) {
        active->time = new_start;
        result.insert(result.begin(), std::move(*active));
    }
    return result;
}

// Clip keeps events in (t0, t1) and carries the active event to t0.
template<TimeEvent E, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
[[nodiscard]] inline vec<E> clip_state_events(
    const R& events, const typename E::unit t0, const wide_time_t<typename E::unit> t1
) {
    using unit = typename E::unit;
    return select_state_events<E>(
        events,
        t0,
        t0,
        [t1](const unit time) {
            if constexpr (std::floating_point<unit>) {
                if (!std::isfinite(time)) {
                    throw std::invalid_argument("clip: event time must be finite");
                }
            }
            return time < t1;
        },
        std::identity{}
    );
}

// Validate piecewise-linear warp anchors per semantics.md#warping-time:
// equal length >= 2, finite, and both original and target strictly increasing.
template<TType T>
inline void validate_adjust_anchors(
    const std::span<const typename T::unit> original, const std::span<const typename T::unit> target
) {
    using unit = typename T::unit;
    if (original.size() != target.size()) {
        throw std::invalid_argument("adjust_time: original and target must have the same length");
    }
    if (original.size() < 2) {
        throw std::invalid_argument(
            "adjust_time: original and target must have at least 2 elements"
        );
    }
    if constexpr (std::floating_point<unit>) {
        for (const unit v : original) {
            if (!std::isfinite(v)) {
                throw std::invalid_argument("adjust_time: original anchors must be finite");
            }
        }
        for (const unit v : target) {
            if (!std::isfinite(v)) {
                throw std::invalid_argument("adjust_time: target anchors must be finite");
            }
        }
    }
    for (std::size_t i = 1; i < original.size(); ++i) {
        if (!(original[i] > original[i - 1])) {
            throw std::invalid_argument(
                "adjust_time: original anchors must be strictly increasing"
            );
        }
        if (!(target[i] > target[i - 1])) {
            throw std::invalid_argument("adjust_time: target anchors must be strictly increasing");
        }
    }
}

// Precondition: anchors are strictly increasing and original.front() <= time <= original.back(),
// so `right` is dereferenceable and `index >= 1` whenever `*right != time`.
template<TType T>
[[nodiscard]] inline typename T::unit map_adjusted_time(
    const wide_time_t<typename T::unit>     time,
    const std::span<const typename T::unit> original,
    const std::span<const typename T::unit> target
) {
    const auto right = std::lower_bound(original.begin(), original.end(), time);
    const auto index = static_cast<std::size_t>(right - original.begin());
    if (*right == time) { return target[index]; }

    const std::size_t left = index - 1;
    const f64 orig_span    = static_cast<f64>(original[index]) - static_cast<f64>(original[left]);
    const f64 target_span  = static_cast<f64>(target[index]) - static_cast<f64>(target[left]);
    const f64 offset = (static_cast<f64>(time) - static_cast<f64>(original[left])) / orig_span;
    const f64 mapped = static_cast<f64>(target[left]) + offset * target_span;

    if constexpr (std::same_as<T, Tick>) {
        return round_to_i32(mapped);
    } else {
        return checked_f32(mapped, "adjusted time");
    }
}

// Warp events over validated anchors, dropping events outside [original.front(), original.back()].
// Notes are kept only when both onset and end lie inside [original.front(), original.back()].
template<TimeEvent E, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
[[nodiscard]] inline vec<E> adjust_time_events(
    const R&                                events,
    const std::span<const typename E::unit> original,
    const std::span<const typename E::unit> target
) {
    using T       = typename E::ttype;
    using unit    = typename E::unit;
    using wide    = wide_time_t<unit>;
    const wide lo = static_cast<wide>(original.front());
    const wide hi = static_cast<wide>(original.back());

    vec<E> result;
    for (const E& event : events) {
        if constexpr (std::floating_point<unit>) {
            if (!std::isfinite(event.time)) {
                throw std::invalid_argument("adjust_time: event time must be finite");
            }
            if constexpr (HasDuration<E>) {
                if (!std::isfinite(event.duration)) {
                    throw std::invalid_argument("adjust_time: event duration must be finite");
                }
            }
        }
        if constexpr (HasDuration<E>) {
            if (event.duration < unit{0}) {
                throw std::invalid_argument("adjust_time: event duration must be non-negative");
            }
        }
        const wide start_w = static_cast<wide>(event.time);
        const wide end_w   = wide_end(event);
        if (start_w < lo || start_w > hi || end_w < lo || end_w > hi) { continue; }

        E          warped    = event;
        const unit new_start = map_adjusted_time<T>(event.time, original, target);
        warped.time          = new_start;
        if constexpr (HasDuration<E>) {
            // Warp onset and end independently so note boundaries align with target anchors.
            const unit mapped_end = map_adjusted_time<T>(end_w, original, target);
            if constexpr (std::same_as<T, Tick>) {
                warped.duration = sub_time<i32>(mapped_end, new_start);
            } else {
                warped.duration = checked_f32(
                    static_cast<f64>(mapped_end) - static_cast<f64>(new_start), "adjusted duration"
                );
            }
        }
        result.push_back(std::move(warped));
    }
    return result;
}

// Warp timeline state events (Tempo, TimeSignature, KeySignature): carries the event active
// at original[0] to target[0] (last in list order among equal times), and warps events in
// (original[0], original[-1]].
template<TimeEvent E, std::ranges::input_range R>
    requires std::same_as<std::ranges::range_value_t<R>, E>
[[nodiscard]] inline vec<E> adjust_time_state_events(
    const R&                                events,
    const std::span<const typename E::unit> original,
    const std::span<const typename E::unit> target
) {
    using T    = typename E::ttype;
    using unit = typename E::unit;
    return select_state_events<E>(
        events,
        original.front(),
        target.front(),
        [&](const unit time) {
            if constexpr (std::floating_point<unit>) {
                if (!std::isfinite(time)) {
                    throw std::invalid_argument("adjust_time: event time must be finite");
                }
            }
            return time <= original.back();
        },
        [&](const unit time) { return map_adjusted_time<T>(time, original, target); }
    );
}

// Transactional field update batch for strong exception guarantee on mutators.
template<typename V>
class FieldUpdates {
public:
    void add(V& field, const V next_value) { updates_.emplace_back(&field, next_value); }

    void apply() const noexcept {
        for (const auto& [field, value] : updates_) { *field = value; }
    }

private:
    vec<std::pair<V*, V>> updates_;
};

template<TType T, typename Updates, std::ranges::input_range R>
inline void plan_shift_time(R& events, const typename T::unit offset, Updates& updates) {
    for (auto& event : events) { updates.add(event.time, shifted_time<T>(event.time, offset)); }
}

template<typename Updates, std::ranges::input_range R>
inline void plan_shift_pitch(R& notes, const i64 offset, Updates& updates) {
    for (auto& note : notes) {
        updates.add(note.pitch, checked_shift_midi7(note.pitch, offset, "pitch"));
    }
}

template<typename Updates, std::ranges::input_range R>
inline void plan_shift_velocity(R& notes, const i64 offset, Updates& updates) {
    for (auto& note : notes) {
        updates.add(note.velocity, checked_shift_midi7(note.velocity, offset, "velocity"));
    }
}

}   // namespace symusic::detail
