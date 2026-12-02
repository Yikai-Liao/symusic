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

    constexpr f64 kTol = std::same_as<T, Tick> ? 0.0 : 1e-4;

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
    if (!(start_q < end_q - kTol)) { return {}; }

    struct TsPoint {
        f64 time_q;
        u8  numerator;
        u8  denominator;
    };

    vec<TsPoint> ts_sorted;
    for (const TimeSignature<T>& ts : time_signatures_range) {
        if constexpr (std::floating_point<unit>) {
            if (!std::isfinite(ts.time)) { throw_non_finite("time signature time"); }
        }
        if (ts.numerator == 0 || ts.denominator == 0) {
            throw std::invalid_argument("time signature numerator and denominator must be > 0");
        }
        ts_sorted.push_back({to_q_f64(ts.time), ts.numerator, ts.denominator});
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
        const f64   group_start = ts_sorted[idx].time_q;
        std::size_t last        = idx;
        while (last + 1 < ts_sorted.size() && ts_sorted[last + 1].time_q - group_start <= kTol) {
            ++last;
        }
        groups.push_back(ts_sorted[last]);
        idx = last + 1;
    }

    auto meter_params
        = [](const u8 numerator, const u8 denominator) -> std::pair<f64, std::size_t> {
        if (numerator % 3 == 0 && numerator != 3) {
            return {12.0 / static_cast<f64>(denominator), static_cast<std::size_t>(numerator / 3)};
        }
        return {4.0 / static_cast<f64>(denominator), static_cast<std::size_t>(numerator)};
    };

    auto [beat_step, beats_per_bar] = meter_params(4, 4);
    std::size_t next_ts             = 0;
    while (next_ts < groups.size() && groups[next_ts].time_q <= start_q + kTol) {
        std::tie(beat_step, beats_per_bar)
            = meter_params(groups[next_ts].numerator, groups[next_ts].denominator);
        ++next_ts;
    }

    vec<unit>   result;
    f64         cur         = start_q;
    std::size_t beat_in_bar = 0;
    while (cur < end_q - kTol) {
        if (!downbeats_only || (beat_in_bar % beats_per_bar == 0)) {
            result.push_back(from_q_f64(cur));
        }
        f64 next = cur + beat_step;
        ++beat_in_bar;
        if (next_ts < groups.size() && next >= groups[next_ts].time_q - kTol) {
            next = groups[next_ts].time_q;
            std::tie(beat_step, beats_per_bar)
                = meter_params(groups[next_ts].numerator, groups[next_ts].denominator);
            ++next_ts;
            beat_in_bar = 0;
        }
        if (!(next > cur)) { break; }
        cur = next;
    }
    return result;
}

}   // namespace detail

template<TType T>
Score<T>::Score(const i64 tpq) :
    tpq_{detail::checked_int_range<i32>(tpq, 1, std::numeric_limits<i32>::max(), "tpq")} {}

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
    markers{std::move(markers)},
    tpq_{detail::checked_int_range<i32>(tpq, 1, std::numeric_limits<i32>::max(), "tpq")} {}

template<TType T>
i32 Score<T>::tpq() const {
    return tpq_;
}

template<TType T>
typename T::unit Score<T>::start() const {
    std::optional<unit> earliest;
    const auto          merge = [&](const std::optional<unit> candidate) {
        if (candidate.has_value() && (!earliest.has_value() || *candidate < *earliest)) {
            earliest = *candidate;
        }
    };
    for (const Track<T>& track : tracks) {
        if (!track.is_empty()) { merge(track.start()); }
    }
    merge(detail::events_start<TimeSignature<T>>(time_signatures));
    merge(detail::events_start<KeySignature<T>>(key_signatures));
    merge(detail::events_start<Tempo<T>>(tempos));
    merge(detail::events_start<TextEvent<T>>(markers));
    return earliest.value_or(unit{0});
}

template<TType T>
typename T::unit Score<T>::end() const {
    std::optional<unit> latest;
    const auto          merge = [&](const std::optional<unit> candidate) {
        if (candidate.has_value() && (!latest.has_value() || *candidate > *latest)) {
            latest = *candidate;
        }
    };
    for (const Track<T>& track : tracks) {
        if (!track.is_empty()) { merge(track.end()); }
    }
    merge(detail::events_end<TimeSignature<T>>(time_signatures));
    merge(detail::events_end<KeySignature<T>>(key_signatures));
    merge(detail::events_end<Tempo<T>>(tempos));
    merge(detail::events_end<TextEvent<T>>(markers));
    return latest.value_or(unit{0});
}

template<TType T>
std::size_t Score<T>::note_count() const {
    std::size_t total = 0;
    for (const Track<T>& track : tracks) { total += track.notes.size(); }
    return total;
}

template<TType T>
std::size_t Score<T>::track_count() const {
    return tracks.size();
}

template<TType T>
bool Score<T>::is_empty() const {
    if (!time_signatures.empty() || !key_signatures.empty() || !tempos.empty()
        || !markers.empty()) {
        return false;
    }
    for (const Track<T>& track : tracks) {
        if (!track.is_empty()) { return false; }
    }
    return true;
}

template<TType T>
vec<typename T::unit> Score<T>::beats(const time_input_t<T> start) const {
    return detail::compute_beats_or_downbeats<T>(
        tpq_, is_empty(), is_empty() ? unit{0} : end(), time_signatures, tempos, start, false
    );
}

template<TType T>
vec<typename T::unit> Score<T>::downbeats(const time_input_t<T> start) const {
    return detail::compute_beats_or_downbeats<T>(
        tpq_, is_empty(), is_empty() ? unit{0} : end(), time_signatures, tempos, start, true
    );
}

template<TType T>
bool Score<T>::operator==(const Score& other) const {
    return tpq_ == other.tpq_ && tracks == other.tracks && time_signatures == other.time_signatures
           && key_signatures == other.key_signatures && tempos == other.tempos
           && markers == other.markers;
}

template<TType T>
void Score<T>::sort(const SortOrder order) {
    for (Track<T>& track : tracks) { track.sort(order); }
    detail::sort_events_in_range<TimeSignature<T>>(time_signatures, order);
    detail::sort_events_in_range<KeySignature<T>>(key_signatures, order);
    detail::sort_events_in_range<Tempo<T>>(tempos, order);
    detail::sort_events_in_range<TextEvent<T>>(markers, order);
}

template<TType T>
void Score<T>::shift_time(const time_input_t<T> offset) {
    const unit                 checked = detail::checked_time_input<T>(offset, "offset");
    detail::FieldUpdates<unit> updates;
    for (Track<T>& track : tracks) {
        detail::plan_shift_time<T>(track.notes, checked, updates);
        detail::plan_shift_time<T>(track.controls, checked, updates);
        detail::plan_shift_time<T>(track.pitch_bends, checked, updates);
        detail::plan_shift_time<T>(track.lyrics, checked, updates);
    }
    detail::plan_shift_time<T>(time_signatures, checked, updates);
    detail::plan_shift_time<T>(key_signatures, checked, updates);
    detail::plan_shift_time<T>(tempos, checked, updates);
    detail::plan_shift_time<T>(markers, checked, updates);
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

template<TType T>
Score<T> Score<T>::clip(
    const time_input_t<T> start, const time_input_t<T> end, const ClipOptions& opts
) const {
    const auto [s, e] = detail::checked_clip_bounds<T>(start, end);
    detail::validate_clip_mode(opts.head, "head");
    detail::validate_clip_mode(opts.tail, "tail");

    Score<T> result(tpq_);
    result.tracks.reserve(tracks.size());

    if (s == e) {
        // Empty window: keep track metadata (indexes aligned) with zero events anywhere.
        for (const Track<T>& track : tracks) {
            result.tracks.emplace_back(track.name, track.program, track.is_drum);
        }
        return result;
    }

    using wide = detail::wide_time_t<unit>;
    unit t0    = s;
    wide t1    = static_cast<wide>(e);

    for (const Track<T>& track : tracks) {
        Track<T> clipped = track.clip(start, end, opts);
        for (const Note<T>& note : clipped.notes) {
            if (note.time < t0) { t0 = note.time; }
            const wide n_end = detail::wide_end(note);
            if (n_end > t1) { t1 = n_end; }
        }
        result.tracks.push_back(std::move(clipped));
    }

    result.time_signatures = detail::clip_state_events<TimeSignature<T>>(time_signatures, t0, t1);
    result.key_signatures  = detail::clip_state_events<KeySignature<T>>(key_signatures, t0, t1);
    result.tempos          = detail::clip_state_events<Tempo<T>>(tempos, t0, t1);
    result.markers         = detail::clip_point_events<TextEvent<T>>(markers, s, e);
    return result;
}

template<TType T>
Score<T> Score<T>::adjust_time(
    const std::span<const unit> original, const std::span<const unit> target
) const {
    detail::validate_adjust_anchors<T>(original, target);
    Score<T> result(tpq_);
    result.tracks.reserve(tracks.size());
    for (const Track<T>& track : tracks) {
        result.tracks.push_back(track.adjust_time(original, target));
    }
    result.time_signatures
        = detail::adjust_time_state_events<TimeSignature<T>>(time_signatures, original, target);
    result.key_signatures
        = detail::adjust_time_state_events<KeySignature<T>>(key_signatures, original, target);
    result.tempos  = detail::adjust_time_state_events<Tempo<T>>(tempos, original, target);
    result.markers = detail::adjust_time_events<TextEvent<T>>(markers, original, target);
    return result;
}

template<TType T>
template<TType To>
Score<To> Score<T>::to(const time_input_t<To> min_duration) const {
    const auto min_dur = detail::checked_duration_input<To>(min_duration);
    const auto mapper  = detail::make_unit_mapper<To, T>(tpq_, tempos);

    Score<To> result(tpq_);
    result.time_signatures
        = detail::convert_point_events<To, T, TimeSignature>(time_signatures, mapper);
    result.key_signatures
        = detail::convert_point_events<To, T, KeySignature>(key_signatures, mapper);
    result.tempos  = detail::convert_point_events<To, T, Tempo>(tempos, mapper);
    result.markers = detail::convert_point_events<To, T, TextEvent>(markers, mapper);

    result.tracks.reserve(tracks.size());
    for (const Track<T>& track : tracks) {
        Track<To> converted(track.name, track.program, track.is_drum);
        converted.notes = detail::convert_note_events<To, T>(track.notes, mapper, min_dur);
        converted.controls
            = detail::convert_point_events<To, T, ControlChange>(track.controls, mapper);
        converted.pitch_bends
            = detail::convert_point_events<To, T, PitchBend>(track.pitch_bends, mapper);
        converted.lyrics = detail::convert_point_events<To, T, TextEvent>(track.lyrics, mapper);
        result.tracks.push_back(std::move(converted));
    }
    return result;
}

template<TType T>
Score<Tick> Score<T>::resample(const i64 tpq, const i64 min_duration) const {
    const i32 target_tpq
        = detail::checked_int_range<i32>(tpq, 1, std::numeric_limits<i32>::max(), "tpq");
    const i32  min_dur = detail::checked_duration_input<Tick>(min_duration);
    const auto mapper  = detail::make_resample_mapper<T>(tpq_, target_tpq, tempos);

    Score<Tick> result(target_tpq);
    result.time_signatures
        = detail::convert_point_events<Tick, T, TimeSignature>(time_signatures, mapper);
    result.key_signatures
        = detail::convert_point_events<Tick, T, KeySignature>(key_signatures, mapper);
    result.tempos  = detail::convert_point_events<Tick, T, Tempo>(tempos, mapper);
    result.markers = detail::convert_point_events<Tick, T, TextEvent>(markers, mapper);

    result.tracks.reserve(tracks.size());
    for (const Track<T>& track : tracks) {
        Track<Tick> converted(track.name, track.program, track.is_drum);
        converted.notes = detail::convert_note_events<Tick, T>(track.notes, mapper, min_dur);
        converted.controls
            = detail::convert_point_events<Tick, T, ControlChange>(track.controls, mapper);
        converted.pitch_bends
            = detail::convert_point_events<Tick, T, PitchBend>(track.pitch_bends, mapper);
        converted.lyrics = detail::convert_point_events<Tick, T, TextEvent>(track.lyrics, mapper);
        result.tracks.push_back(std::move(converted));
    }
    return result;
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
