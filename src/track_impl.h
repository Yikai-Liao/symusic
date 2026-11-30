#pragma once

#include <algorithm>
#include <optional>
#include <span>
#include <utility>

#include "ops_impl.h"
#include "pianoroll_impl.h"
#include "symusic/detail/event_fields.h"
#include "symusic/track.h"

namespace symusic {

template<TType T>
Track<T>::Track(std::string name, const i64 program, const bool is_drum) :
    name{std::move(name)}, program{detail::checked_int_range<u8>(program, 0, 127, "program")},
    is_drum{is_drum} {}

template<TType T>
Track<T>::Track(
    std::string           name,
    const i64             program,
    const bool            is_drum,
    vec<Note<T>>          notes,
    vec<ControlChange<T>> controls,
    vec<PitchBend<T>>     pitch_bends,
    vec<TextEvent<T>>     lyrics
) :
    name{std::move(name)}, program{detail::checked_int_range<u8>(program, 0, 127, "program")},
    is_drum{is_drum}, notes{std::move(notes)}, controls{std::move(controls)},
    pitch_bends{std::move(pitch_bends)}, lyrics{std::move(lyrics)} {}

template<TType T>
typename T::unit Track<T>::start() const {
    std::optional<unit> earliest;
    const auto          merge = [&](const std::optional<unit> candidate) {
        if (candidate.has_value() && (!earliest.has_value() || *candidate < *earliest)) {
            earliest = *candidate;
        }
    };
    merge(detail::events_start<Note<T>>(notes));
    merge(detail::events_start<ControlChange<T>>(controls));
    merge(detail::events_start<PitchBend<T>>(pitch_bends));
    merge(detail::events_start<TextEvent<T>>(lyrics));
    return earliest.value_or(unit{0});
}

template<TType T>
typename T::unit Track<T>::end() const {
    std::optional<unit> latest;
    const auto          merge = [&](const std::optional<unit> candidate) {
        if (candidate.has_value() && (!latest.has_value() || *candidate > *latest)) {
            latest = *candidate;
        }
    };
    merge(detail::events_end<Note<T>>(notes));
    merge(detail::events_end<ControlChange<T>>(controls));
    merge(detail::events_end<PitchBend<T>>(pitch_bends));
    merge(detail::events_end<TextEvent<T>>(lyrics));
    return latest.value_or(unit{0});
}

template<TType T>
bool Track<T>::is_empty() const {
    return notes.empty() && controls.empty() && pitch_bends.empty() && lyrics.empty();
}

template<TType T>
vec<Pedal<T>> Track<T>::pedals() const {
    return detail::derive_pedals<T>(controls);
}

template<TType T>
bool Track<T>::operator==(const Track& other) const {
    return name == other.name && program == other.program && is_drum == other.is_drum
           && notes == other.notes && controls == other.controls && pitch_bends == other.pitch_bends
           && lyrics == other.lyrics;
}

template<TType T>
void Track<T>::sort(const SortOrder order) {
    detail::sort_events_in_range<Note<T>>(notes, order);
    detail::sort_events_in_range<ControlChange<T>>(controls, order);
    detail::sort_events_in_range<PitchBend<T>>(pitch_bends, order);
    detail::sort_events_in_range<TextEvent<T>>(lyrics, order);
}

template<TType T>
void Track<T>::shift_time(const time_input_t<T> offset) {
    const unit                 checked = detail::checked_time_input<T>(offset, "offset");
    detail::FieldUpdates<unit> updates;
    detail::plan_shift_time<T>(notes, checked, updates);
    detail::plan_shift_time<T>(controls, checked, updates);
    detail::plan_shift_time<T>(pitch_bends, checked, updates);
    detail::plan_shift_time<T>(lyrics, checked, updates);
    updates.apply();
}

template<TType T>
void Track<T>::shift_pitch(const i64 offset) {
    detail::FieldUpdates<i8> updates;
    detail::plan_shift_pitch(notes, offset, updates);
    updates.apply();
}

template<TType T>
void Track<T>::shift_velocity(const i64 offset) {
    detail::FieldUpdates<i8> updates;
    detail::plan_shift_velocity(notes, offset, updates);
    updates.apply();
}

template<TType T>
Track<T> Track<T>::clip(
    const time_input_t<T> start, const time_input_t<T> end, const ClipOptions& opts
) const {
    const auto [s, e] = detail::checked_clip_bounds<T>(start, end);
    Track<T> result(name, program, is_drum);
    result.notes       = detail::clip_notes<T>(notes, s, e, opts);
    result.controls    = detail::clip_point_events<ControlChange<T>>(controls, s, e);
    result.pitch_bends = detail::clip_point_events<PitchBend<T>>(pitch_bends, s, e);
    result.lyrics      = detail::clip_point_events<TextEvent<T>>(lyrics, s, e);
    return result;
}

template<TType T>
Track<T> Track<T>::adjust_time(
    const std::span<const unit> original, const std::span<const unit> target
) const {
    detail::validate_adjust_anchors<T>(original, target);
    Track<T> result(name, program, is_drum);
    result.notes       = detail::adjust_time_events<Note<T>>(notes, original, target);
    result.controls    = detail::adjust_time_events<ControlChange<T>>(controls, original, target);
    result.pitch_bends = detail::adjust_time_events<PitchBend<T>>(pitch_bends, original, target);
    result.lyrics      = detail::adjust_time_events<TextEvent<T>>(lyrics, original, target);
    return result;
}

template<TType T>
TrackPianoroll Track<T>::pianoroll(const PianorollOptions& opts) const
    requires std::same_as<T, Tick>
{
    return detail::build_track_pianoroll(notes, opts);
}

}   // namespace symusic
