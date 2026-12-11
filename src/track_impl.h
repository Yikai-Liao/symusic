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

namespace detail {

// Unifies value-owning vec<E> fields (core) and shared<PyVec<E>> fields (Python binding) so
// src/*_impl.h algorithms run over both storages without duplication.
template<class R>
constexpr decltype(auto) stored_range(R& value) {
    if constexpr (std::ranges::range<R>) {
        return (value);
    } else {
        return (*value);
    }
}

template<class Track>
auto track_event_lists(Track& track) {
    return std::tie(track.notes, track.controls, track.pitch_bends, track.lyrics);
}

template<class Track>
void visit_track_lists(Track& track, auto&& visit) {
    std::apply([&](auto&... lists) { (visit(lists), ...); }, track_event_lists(track));
}

template<bool End, class Unit>
void merge_bound(std::optional<Unit>& result, std::optional<Unit> value) {
    if (value && (!result || (End ? *value > *result : *value < *result))) { result = value; }
}

template<bool End, class R>
auto event_bound(const R& events) {
    using E = std::ranges::range_value_t<R>;
    if constexpr (End) {
        return events_end<E>(events);
    } else {
        return events_start<E>(events);
    }
}

template<bool End, class Track>
auto track_bound(const Track& track) {
    std::optional<typename Track::unit> result;
    visit_track_lists(track, [&](const auto& list) {
        merge_bound<End>(result, event_bound<End>(stored_range(list)));
    });
    return result;
}

template<class Track>
bool track_is_empty(const Track& track) {
    return std::apply(
        [](const auto&... lists) { return (stored_range(lists).empty() && ...); },
        track_event_lists(track)
    );
}

template<class Track>
bool track_equal(const Track& a, const Track& b) {
    if (std::tie(a.name, a.program, a.is_drum, a.channel)
        != std::tie(b.name, b.program, b.is_drum, b.channel)) {
        return false;
    }
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
        return (
            (stored_range(std::get<I>(track_event_lists(a)))
             == stored_range(std::get<I>(track_event_lists(b))))
            && ...
        );
    }(std::make_index_sequence<std::tuple_size_v<decltype(track_event_lists(a))>>{});
}

}   // namespace detail

template<TType T>
Track<T>::Track(
    std::string name, const i64 program, const bool is_drum, const std::optional<i64> channel
) :
    name{std::move(name)}, program{detail::checked_program(program)}, is_drum{is_drum},
    channel{detail::checked_track_channel(channel, is_drum)} {}

template<TType T>
Track<T>::Track(
    std::string              name,
    const i64                program,
    const bool               is_drum,
    vec<Note<T>>             notes,
    vec<ControlChange<T>>    controls,
    vec<PitchBend<T>>        pitch_bends,
    vec<TextEvent<T>>        lyrics,
    const std::optional<i64> channel
) :
    name{std::move(name)}, program{detail::checked_program(program)}, is_drum{is_drum},
    channel{detail::checked_track_channel(channel, is_drum)}, notes{std::move(notes)},
    controls{std::move(controls)}, pitch_bends{std::move(pitch_bends)},
    lyrics{std::move(lyrics)} {}

template<TType T>
typename T::unit Track<T>::start() const {
    return detail::track_bound<false>(*this).value_or(unit{0});
}

template<TType T>
typename T::unit Track<T>::end() const {
    return detail::track_bound<true>(*this).value_or(unit{0});
}

template<TType T>
bool Track<T>::is_empty() const {
    return detail::track_is_empty(*this);
}

template<TType T>
vec<Pedal<T>> Track<T>::pedals() const {
    return detail::derive_pedals<T>(controls);
}

template<TType T>
bool Track<T>::operator==(const Track& other) const {
    return detail::track_equal(*this, other);
}

template<TType T>
void Track<T>::sort(const SortOrder order) {
    detail::visit_track_lists(*this, [&](auto& list) {
        detail::sort_events_in_range<std::ranges::range_value_t<decltype(list)>>(list, order);
    });
}

template<TType T>
void Track<T>::shift_time(const time_input_t<T> offset) {
    const unit                 checked = detail::checked_time_input<T>(offset, "offset");
    detail::FieldUpdates<unit> updates;
    detail::visit_track_lists(*this, [&](auto& list) {
        detail::plan_shift_time<T>(list, checked, updates);
    });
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

namespace detail {

template<TType T>
[[nodiscard]] Track<T> clip_track(
    const auto&            track,
    const typename T::unit start,
    const typename T::unit end,
    const ClipOptions&     opts
) {
    Track<T> result(track.name, track.program, track.is_drum);
    result.channel  = checked_stored_track_channel(track.channel, track.is_drum);
    result.notes    = clip_notes<T>(stored_range(track.notes), start, end, opts);
    result.controls = clip_point_events<ControlChange<T>>(stored_range(track.controls), start, end);
    result.pitch_bends
        = clip_point_events<PitchBend<T>>(stored_range(track.pitch_bends), start, end);
    result.lyrics = clip_point_events<TextEvent<T>>(stored_range(track.lyrics), start, end);
    return result;
}

template<TType T>
[[nodiscard]] Track<T> adjust_track_time(
    const auto&                       track,
    std::span<const typename T::unit> original,
    std::span<const typename T::unit> target
) {
    Track<T> result(track.name, track.program, track.is_drum);
    result.channel = checked_stored_track_channel(track.channel, track.is_drum);
    result.notes = adjust_time_events<Note<T>>(stored_range(track.notes), original, target);
    result.controls
        = adjust_time_events<ControlChange<T>>(stored_range(track.controls), original, target);
    result.pitch_bends
        = adjust_time_events<PitchBend<T>>(stored_range(track.pitch_bends), original, target);
    result.lyrics = adjust_time_events<TextEvent<T>>(stored_range(track.lyrics), original, target);
    return result;
}

}   // namespace detail

template<TType T>
Track<T> Track<T>::clip(
    const time_input_t<T> start, const time_input_t<T> end, const ClipOptions& opts
) const {
    const auto [s, e] = detail::checked_clip_bounds<T>(start, end);
    detail::validate_clip_options(opts);
    return detail::clip_track<T>(*this, s, e, opts);
}

template<TType T>
Track<T> Track<T>::adjust_time(
    const std::span<const unit> original, const std::span<const unit> target
) const {
    detail::validate_adjust_anchors<T>(original, target);
    return detail::adjust_track_time<T>(*this, original, target);
}

template<TType T>
TrackPianoroll Track<T>::pianoroll(const PianorollOptions& opts) const
    requires std::same_as<T, Tick>
{
    return detail::build_track_pianoroll(notes, opts);
}

}   // namespace symusic
