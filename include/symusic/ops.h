#pragma once

#include <concepts>
#include <span>

#include "symusic/score.h"

namespace symusic {

// Vector/span operations with default keys from semantics.md#sort-keys.
template<TType T>
void sort_tracks(vec<Track<T>>& tracks, SortOrder order = SortOrder::Ascending);

template<TimeEvent E>
void sort_events(vec<E>& events, SortOrder order = SortOrder::Ascending);

template<TimeEvent E>
[[nodiscard]] bool is_sorted(std::span<const E> events, SortOrder order = SortOrder::Ascending);

extern template void sort_tracks(vec<Track<Tick>>&, SortOrder);
extern template void sort_tracks(vec<Track<Quarter>>&, SortOrder);
extern template void sort_tracks(vec<Track<Second>>&, SortOrder);

extern template void sort_events(vec<Note<Tick>>&, SortOrder);
extern template void sort_events(vec<Note<Quarter>>&, SortOrder);
extern template void sort_events(vec<Note<Second>>&, SortOrder);
extern template void sort_events(vec<Pedal<Tick>>&, SortOrder);
extern template void sort_events(vec<Pedal<Quarter>>&, SortOrder);
extern template void sort_events(vec<Pedal<Second>>&, SortOrder);
extern template void sort_events(vec<ControlChange<Tick>>&, SortOrder);
extern template void sort_events(vec<ControlChange<Quarter>>&, SortOrder);
extern template void sort_events(vec<ControlChange<Second>>&, SortOrder);
extern template void sort_events(vec<TimeSignature<Tick>>&, SortOrder);
extern template void sort_events(vec<TimeSignature<Quarter>>&, SortOrder);
extern template void sort_events(vec<TimeSignature<Second>>&, SortOrder);
extern template void sort_events(vec<KeySignature<Tick>>&, SortOrder);
extern template void sort_events(vec<KeySignature<Quarter>>&, SortOrder);
extern template void sort_events(vec<KeySignature<Second>>&, SortOrder);
extern template void sort_events(vec<Tempo<Tick>>&, SortOrder);
extern template void sort_events(vec<Tempo<Quarter>>&, SortOrder);
extern template void sort_events(vec<Tempo<Second>>&, SortOrder);
extern template void sort_events(vec<PitchBend<Tick>>&, SortOrder);
extern template void sort_events(vec<PitchBend<Quarter>>&, SortOrder);
extern template void sort_events(vec<PitchBend<Second>>&, SortOrder);
extern template void sort_events(vec<TextEvent<Tick>>&, SortOrder);
extern template void sort_events(vec<TextEvent<Quarter>>&, SortOrder);
extern template void sort_events(vec<TextEvent<Second>>&, SortOrder);

extern template bool is_sorted(std::span<const Note<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const Note<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const Note<Second>>, SortOrder);
extern template bool is_sorted(std::span<const Pedal<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const Pedal<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const Pedal<Second>>, SortOrder);
extern template bool is_sorted(std::span<const ControlChange<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const ControlChange<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const ControlChange<Second>>, SortOrder);
extern template bool is_sorted(std::span<const TimeSignature<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const TimeSignature<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const TimeSignature<Second>>, SortOrder);
extern template bool is_sorted(std::span<const KeySignature<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const KeySignature<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const KeySignature<Second>>, SortOrder);
extern template bool is_sorted(std::span<const Tempo<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const Tempo<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const Tempo<Second>>, SortOrder);
extern template bool is_sorted(std::span<const PitchBend<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const PitchBend<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const PitchBend<Second>>, SortOrder);
extern template bool is_sorted(std::span<const TextEvent<Tick>>, SortOrder);
extern template bool is_sorted(std::span<const TextEvent<Quarter>>, SortOrder);
extern template bool is_sorted(std::span<const TextEvent<Second>>, SortOrder);

}   // namespace symusic
