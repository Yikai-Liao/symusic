#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "conversion_impl.h"
#include "ops_impl.h"
#include "pianoroll_impl.h"
#include "symusic/detail/event_fields.h"
#include "symusic/score.h"
#include "track_impl.h"

namespace symusic {

namespace detail {

// Shared beat/downbeat algorithm in f64 quarters (semantics.md#beats-and-downbeats).
// Works for both core Score<T> and Python symusic::py::Score<T> over any ranges.
template<TType T, std::ranges::input_range TsRange, std::ranges::input_range TempoRange>
    requires std::same_as<std::ranges::range_value_t<TsRange>, TimeSignature<T>>
             && std::same_as<std::ranges::range_value_t<TempoRange>, Tempo<T>>
[[nodiscard]] inline vec<typename T::unit> compute_beats_or_downbeats(
    const i32              tpq,
    const bool             score_is_empty,
    const typename T::unit score_end,
    const TsRange&         time_signatures_range,
    const TempoRange&      tempos_range,
    const time_input_t<T>  start_input,
    const bool             downbeats_only
) {
    using unit         = typename T::unit;
    const unit start_u = checked_time_input<T>(start_input, "start");
    if (score_is_empty || start_u >= score_end) { return {}; }

    // Float units use 1e-4 quarter-note tolerance to absorb f32/f64 boundary drift; Tick is exact.
    constexpr f64 TOL = std::same_as<T, Tick> ? 0.0 : 1e-4;

    // Build tempo map only when Second unit needs tempo-map integration; for Tick/Quarter,
    // quarters are linear in tpq (avoiding unnecessary tempo validation if untouched).
    std::optional<TempoMap<T>> tempo_map;
    if constexpr (std::same_as<T, Second>) { tempo_map.emplace(tpq, tempos_range); }

    const f64  tpq_d    = static_cast<f64>(tpq);
    const auto to_q_f64 = [&](const unit t) -> f64 {
        if constexpr (std::same_as<T, Tick>) {
            return static_cast<f64>(t) / tpq_d;
        } else if constexpr (std::same_as<T, Quarter>) {
            return static_cast<f64>(t);
        } else {
            return tempo_map->to_quarters_f64(static_cast<f64>(t));
        }
    };
    const auto from_q_f64 = [&](const f64 q) -> unit {
        if constexpr (std::same_as<T, Tick>) {
            return round_to_i32(q * tpq_d);
        } else if constexpr (std::same_as<T, Quarter>) {
            return checked_f32(q, "beat time");
        } else {
            return checked_f32(tempo_map->quarters_to_seconds_f64(q), "beat time");
        }
    };

    const f64 start_q = to_q_f64(start_u);
    const f64 end_q   = to_q_f64(score_end);
    if (!(start_q < end_q - TOL)) { return {}; }

    struct TsPoint {
        f64         time_q;
        u8          numerator;
        u8          denominator;
        std::size_t list_index;
    };

    vec<TsPoint> ts_sorted;
    for (const TimeSignature<T>& ts : time_signatures_range) {
        if constexpr (std::floating_point<unit>) {
            if (!std::isfinite(ts.time)) { throw_non_finite("time signature time"); }
        }
        if (ts.numerator == 0 || ts.denominator == 0) {
            throw std::invalid_argument("time signature numerator and denominator must be > 0");
        }
        ts_sorted.push_back({to_q_f64(ts.time), ts.numerator, ts.denominator, ts_sorted.size()});
    }
    std::stable_sort(ts_sorted.begin(), ts_sorted.end(), [](const TsPoint& a, const TsPoint& b) {
        return a.time_q < b.time_q;
    });

    // Equal-time grouping comparing each event against the first event of its group (no chaining),
    // selecting the last in list order as active.
    vec<TsPoint> groups;
    groups.reserve(ts_sorted.size());
    std::size_t idx = 0;
    while (idx < ts_sorted.size()) {
        const f64 group_start = ts_sorted[idx].time_q;
        TsPoint   active      = ts_sorted[idx++];
        f64       group_end   = group_start;
        while (idx < ts_sorted.size() && ts_sorted[idx].time_q - group_start <= TOL) {
            const auto& point = ts_sorted[idx++];
            if (point.list_index > active.list_index) { active = point; }
            group_end = point.time_q;
        }
        active.time_q = group_end;
        groups.push_back(active);
    }

    // Compound meters (numerator divisible by 3, excluding 3) group 3 subdivisions per beat;
    // simple meters (including 3/4) use 4/denominator quarters per beat.
    auto meter_params
        = [](const u8 numerator, const u8 denominator) -> std::pair<f64, std::size_t> {
        if (numerator % 3 == 0 && numerator != 3) {
            return {12.0 / static_cast<f64>(denominator), static_cast<std::size_t>(numerator / 3)};
        }
        return {4.0 / static_cast<f64>(denominator), static_cast<std::size_t>(numerator)};
    };

    auto [beat_step, beats_per_bar] = meter_params(4, 4);
    std::size_t next_ts             = 0;
    while (next_ts < groups.size() && groups[next_ts].time_q <= start_q + TOL) {
        std::tie(beat_step, beats_per_bar)
            = meter_params(groups[next_ts].numerator, groups[next_ts].denominator);
        ++next_ts;
    }

    vec<unit>   result;
    f64         cur         = start_q;
    std::size_t beat_in_bar = 0;
    while (cur < end_q - TOL) {
        if (!downbeats_only || (beat_in_bar % beats_per_bar == 0)) {
            result.push_back(from_q_f64(cur));
        }
        f64 next = cur + beat_step;
        ++beat_in_bar;
        // A time signature truncates any partial bar and resets beat_in_bar to a downbeat.
        if (next_ts < groups.size() && next >= groups[next_ts].time_q - TOL) {
            next = groups[next_ts].time_q;
            std::tie(beat_step, beats_per_bar)
                = meter_params(groups[next_ts].numerator, groups[next_ts].denominator);
            ++next_ts;
            beat_in_bar = 0;
        }
        // Guard against non-advancing steps under extreme float magnitudes.
        if (!(next > cur)) { break; }
        cur = next;
    }
    return result;
}

template<class Score>
auto score_event_lists(Score& score) {
    return std::tie(score.time_signatures, score.key_signatures, score.tempos, score.markers);
}

template<class Score>
void visit_score_globals(Score& score, auto&& visit) {
    std::apply([&](auto&... lists) { (visit(lists), ...); }, score_event_lists(score));
}

template<class Score>
void visit_score_lists(Score& score, auto&& visit) {
    for (auto& track : stored_range(score.tracks)) { visit_track_lists(track, visit); }
    visit_score_globals(score, visit);
}

template<bool End, class Score>
auto score_bound(const Score& score) {
    std::optional<typename Score::unit> result;
    for (const auto& track : stored_range(score.tracks)) {
        merge_bound<End>(result, track_bound<End>(track));
    }
    visit_score_globals(score, [&](const auto& list) {
        merge_bound<End>(result, event_bound<End>(stored_range(list)));
    });
    return result.value_or(typename Score::unit{0});
}

template<class Score>
bool score_is_empty(const Score& score) {
    return std::apply(
               [](const auto&... lists) { return (stored_range(lists).empty() && ...); },
               score_event_lists(score)
           )
           && std::ranges::all_of(stored_range(score.tracks), [](const auto& track) {
                  return track_is_empty(track);
              });
}

template<class Score>
std::size_t score_note_count(const Score& score) {
    std::size_t total = 0;
    for (const auto& track : stored_range(score.tracks)) {
        total += stored_range(track.notes).size();
    }
    return total;
}

template<class Score>
bool score_equal(const Score& a, const Score& b, i32 a_tpq, i32 b_tpq) {
    if (a_tpq != b_tpq || !(stored_range(a.tracks) == stored_range(b.tracks))) { return false; }
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
        return (
            (stored_range(std::get<I>(score_event_lists(a)))
             == stored_range(std::get<I>(score_event_lists(b))))
            && ...
        );
    }(std::make_index_sequence<std::tuple_size_v<decltype(score_event_lists(a))>>{});
}

template<class Score>
auto score_beats(
    const Score& score, i32 tpq, time_input_t<typename Score::ttype> start, bool down
) {
    using T          = typename Score::ttype;
    const bool empty = score_is_empty(score);
    return compute_beats_or_downbeats<T>(
        tpq,
        empty,
        empty ? typename T::unit{0} : score_bound<true>(score),
        stored_range(score.time_signatures),
        stored_range(score.tempos),
        start,
        down
    );
}

}   // namespace detail

template<TType T>
Score<T>::Score(const i64 tpq) : tpq_{detail::checked_tpq(tpq)} {}

template<TType T>
Score<T>::Score(
    const i64             tpq,
    vec<Track<T>>         tracks,
    vec<TimeSignature<T>> time_signatures,
    vec<KeySignature<T>>  key_signatures,
    vec<Tempo<T>>         tempos,
    vec<TextEvent<T>>     markers
) :
    tracks{std::move(tracks)}, time_signatures{std::move(time_signatures)},
    key_signatures{std::move(key_signatures)}, tempos{std::move(tempos)},
    markers{std::move(markers)}, tpq_{detail::checked_tpq(tpq)} {}

template<TType T>
i32 Score<T>::tpq() const {
    return tpq_;
}

template<TType T>
typename T::unit Score<T>::start() const {
    return detail::score_bound<false>(*this);
}

template<TType T>
typename T::unit Score<T>::end() const {
    return detail::score_bound<true>(*this);
}

template<TType T>
std::size_t Score<T>::note_count() const {
    return detail::score_note_count(*this);
}

template<TType T>
std::size_t Score<T>::track_count() const {
    return tracks.size();
}

template<TType T>
bool Score<T>::is_empty() const {
    return detail::score_is_empty(*this);
}

template<TType T>
vec<typename T::unit> Score<T>::beats(const time_input_t<T> start) const {
    return detail::score_beats(*this, tpq_, start, false);
}

template<TType T>
vec<typename T::unit> Score<T>::downbeats(const time_input_t<T> start) const {
    return detail::score_beats(*this, tpq_, start, true);
}

template<TType T>
bool Score<T>::operator==(const Score& other) const {
    return detail::score_equal(*this, other, tpq_, other.tpq_);
}

template<TType T>
void Score<T>::sort(const SortOrder order) {
    detail::visit_score_lists(*this, [&](auto& list) {
        detail::sort_events_in_range<std::ranges::range_value_t<decltype(list)>>(list, order);
    });
}

template<TType T>
void Score<T>::shift_time(const time_input_t<T> offset) {
    const unit                 checked = detail::checked_time_input<T>(offset, "offset");
    detail::FieldUpdates<unit> updates;
    detail::visit_score_lists(*this, [&](auto& list) {
        detail::plan_shift_time<T>(list, checked, updates);
    });
    updates.apply();
}

template<TType T>
void Score<T>::shift_pitch(const i64 offset) {
    detail::FieldUpdates<i8> updates;
    for (Track<T>& track : tracks) { detail::plan_shift_pitch(track.notes, offset, updates); }
    updates.apply();
}

template<TType T>
void Score<T>::shift_velocity(const i64 offset) {
    detail::FieldUpdates<i8> updates;
    for (Track<T>& track : tracks) { detail::plan_shift_velocity(track.notes, offset, updates); }
    updates.apply();
}

namespace detail {

template<TType T>
Score<T> clip_score(
    const auto& source, i32 tpq, time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts
) {
    using unit        = typename T::unit;
    const auto [s, e] = detail::checked_clip_bounds<T>(start, end);
    detail::validate_clip_options(opts);

    Score<T> result(tpq);
    result.tracks.reserve(stored_range(source.tracks).size());

    if (s == e) {
        // Empty window: validate stored tracks and events, keeping track metadata with zero events.
        for (const auto& track : stored_range(source.tracks)) {
            result.tracks.push_back(detail::clip_track<T>(track, s, e, opts));
        }
        const auto check_finite = [](const auto& list) {
            using E = std::ranges::range_value_t<decltype(list)>;
            if constexpr (std::floating_point<typename E::unit>) {
                for (const E& event : list) {
                    if (!std::isfinite(event.time)) {
                        throw std::invalid_argument("clip: event time must be finite");
                    }
                }
            }
        };
        check_finite(stored_range(source.time_signatures));
        check_finite(stored_range(source.key_signatures));
        check_finite(stored_range(source.tempos));
        check_finite(stored_range(source.markers));
        return result;
    }

    // Expand the state-event window [t0, t1) to cover any kept overhanging notes (ClipMode::Keep);
    // point markers stay strictly clipped to [s, e).
    using wide = detail::wide_time_t<unit>;
    unit t0    = s;
    wide t1    = static_cast<wide>(e);

    for (const auto& track : stored_range(source.tracks)) {
        Track<T> clipped = detail::clip_track<T>(track, s, e, opts);
        for (const auto& note : clipped.notes) {
            t0 = std::min(t0, note.time);
            t1 = std::max(t1, detail::wide_end(note));
        }
        result.tracks.push_back(std::move(clipped));
    }

    result.time_signatures
        = detail::clip_state_events<TimeSignature<T>>(stored_range(source.time_signatures), t0, t1);
    result.key_signatures
        = detail::clip_state_events<KeySignature<T>>(stored_range(source.key_signatures), t0, t1);
    result.tempos  = detail::clip_state_events<Tempo<T>>(stored_range(source.tempos), t0, t1);
    result.markers = detail::clip_point_events<TextEvent<T>>(stored_range(source.markers), s, e);
    return result;
}

template<TType T>
Score<T> adjust_score_time(
    const auto&                       source,
    i32                               tpq,
    std::span<const typename T::unit> original,
    std::span<const typename T::unit> target
) {
    detail::validate_adjust_anchors<T>(original, target);
    Score<T> result(tpq);
    result.tracks.reserve(stored_range(source.tracks).size());
    for (const auto& track : stored_range(source.tracks)) {
        result.tracks.push_back(detail::adjust_track_time<T>(track, original, target));
    }
    result.time_signatures = detail::adjust_time_state_events<TimeSignature<T>>(
        stored_range(source.time_signatures), original, target
    );
    result.key_signatures = detail::adjust_time_state_events<KeySignature<T>>(
        stored_range(source.key_signatures), original, target
    );
    result.tempos
        = detail::adjust_time_state_events<Tempo<T>>(stored_range(source.tempos), original, target);
    result.markers
        = detail::adjust_time_events<TextEvent<T>>(stored_range(source.markers), original, target);
    return result;
}

template<TType To, TType T>
[[nodiscard]] Score<To> convert_score(
    const auto& source, const i32 tpq, const typename To::unit min_duration, const auto& mapper
) {
    Score<To> result(tpq);
    result.time_signatures = detail::convert_point_events<To, T, TimeSignature>(
        stored_range(source.time_signatures), mapper
    );
    result.key_signatures = detail::convert_point_events<To, T, KeySignature>(
        stored_range(source.key_signatures), mapper
    );
    result.tempos = detail::convert_point_events<To, T, Tempo>(stored_range(source.tempos), mapper);
    result.markers
        = detail::convert_point_events<To, T, TextEvent>(stored_range(source.markers), mapper);

    result.tracks.reserve(stored_range(source.tracks).size());
    for (const auto& track : stored_range(source.tracks)) {
        Track<To> converted(track.name, track.program, track.is_drum);
        converted.channel = detail::checked_stored_track_channel(track.channel, track.is_drum);
        converted.notes
            = detail::convert_note_events<To, T>(stored_range(track.notes), mapper, min_duration);
        converted.controls = detail::convert_point_events<To, T, ControlChange>(
            stored_range(track.controls), mapper
        );
        converted.pitch_bends = detail::convert_point_events<To, T, PitchBend>(
            stored_range(track.pitch_bends), mapper
        );
        converted.lyrics
            = detail::convert_point_events<To, T, TextEvent>(stored_range(track.lyrics), mapper);
        result.tracks.push_back(std::move(converted));
    }
    return result;
}

template<TType To, TType From>
Score<To> convert_score_units(const auto& source, i32 tpq, time_input_t<To> min_duration) {
    const auto min_dur = checked_duration_input<To>(min_duration);
    const auto mapper  = make_unit_mapper<To, From>(tpq, stored_range(source.tempos));
    return convert_score<To, From>(source, tpq, min_dur, mapper);
}

template<TType From>
Score<Tick> resample_score(const auto& source, i32 tpq, i64 target_tpq_in, i64 min_duration) {
    const auto target_tpq = checked_tpq(target_tpq_in);
    const auto min_dur    = checked_duration_input<Tick>(min_duration);
    const auto mapper = make_resample_mapper<From>(tpq, target_tpq, stored_range(source.tempos));
    return convert_score<Tick, From>(source, target_tpq, min_dur, mapper);
}

}   // namespace detail

template<TType T>
Score<T> Score<T>::clip(time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts) const {
    return detail::clip_score<T>(*this, tpq_, start, end, opts);
}

template<TType T>
Score<T> Score<T>::adjust_time(std::span<const unit> original, std::span<const unit> target) const {
    return detail::adjust_score_time<T>(*this, tpq_, original, target);
}

template<TType T>
template<TType To>
Score<To> Score<T>::to(const time_input_t<To> min_duration) const {
    return detail::convert_score_units<To, T>(*this, tpq_, min_duration);
}

template<TType T>
Score<Tick> Score<T>::resample(const i64 tpq, const i64 min_duration) const {
    return detail::resample_score<T>(*this, tpq_, tpq, min_duration);
}

template<TType T>
ScorePianoroll Score<T>::pianoroll(const PianorollOptions& opts) const
    requires std::same_as<T, Tick>
{
    return detail::build_score_pianoroll(
        tracks, [](const Track<Tick>& track) -> const vec<Note<Tick>>& { return track.notes; }, opts
    );
}

}   // namespace symusic
