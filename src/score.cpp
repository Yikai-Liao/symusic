#include "score_impl.h"

#include <algorithm>
#include <span>

#include "symusic/ops.h"

namespace symusic {

extern template std::string Score<Tick>::to_string() const;
extern template std::string Score<Quarter>::to_string() const;
extern template std::string Score<Second>::to_string() const;
extern template std::string Score<Tick>::summary() const;
extern template std::string Score<Quarter>::summary() const;
extern template std::string Score<Second>::summary() const;

extern template Score<Tick>    Score<Tick>::from_midi(std::span<const u8>, const MidiReadOptions&);
extern template Score<Quarter> Score<Quarter>::from_midi(
    std::span<const u8>, const MidiReadOptions&
);
extern template Score<Second> Score<Second>::from_midi(std::span<const u8>, const MidiReadOptions&);

extern template Score<Tick> Score<Tick>::read_midi(
    const std::filesystem::path&, const MidiReadOptions&
);
extern template Score<Quarter> Score<Quarter>::read_midi(
    const std::filesystem::path&, const MidiReadOptions&
);
extern template Score<Second> Score<Second>::read_midi(
    const std::filesystem::path&, const MidiReadOptions&
);

extern template vec<u8> Score<Tick>::to_midi() const;
extern template vec<u8> Score<Quarter>::to_midi() const;
extern template vec<u8> Score<Second>::to_midi() const;

extern template void Score<Tick>::write_midi(const std::filesystem::path&) const;
extern template void Score<Quarter>::write_midi(const std::filesystem::path&) const;
extern template void Score<Second>::write_midi(const std::filesystem::path&) const;

extern template vec<u8>        Score<Tick>::to_bytes() const;
extern template vec<u8>        Score<Quarter>::to_bytes() const;
extern template vec<u8>        Score<Second>::to_bytes() const;
extern template Score<Tick>    Score<Tick>::from_bytes(std::span<const u8>);
extern template Score<Quarter> Score<Quarter>::from_bytes(std::span<const u8>);
extern template Score<Second>  Score<Second>::from_bytes(std::span<const u8>);

template<TType T>
void sort_tracks(vec<Track<T>>& tracks, const SortOrder order) {
    auto key = [](const Track<T>& t) noexcept {
        return detail::track_sort_key(t.is_drum, t.program, t.name, t.notes.size());
    };
    std::stable_sort(
        tracks.begin(),
        tracks.end(),
        [order, &key](const Track<T>& lhs, const Track<T>& rhs) noexcept {
            if (order == SortOrder::Descending) { return key(rhs) < key(lhs); }
            return key(lhs) < key(rhs);
        }
    );
}

template<TimeEvent E>
void sort_events(vec<E>& events, const SortOrder order) {
    detail::sort_events_in_range<E>(events, order);
}

template<TimeEvent E>
bool is_sorted(const std::span<const E> events, const SortOrder order) {
    return detail::is_sorted_by(events, detail::event_less<E>(order));
}

template class Score<Tick>;
template class Score<Quarter>;
template class Score<Second>;

template Score<Tick>    Score<Tick>::to<Tick>(time_input_t<Tick>) const;
template Score<Quarter> Score<Tick>::to<Quarter>(time_input_t<Quarter>) const;
template Score<Second>  Score<Tick>::to<Second>(time_input_t<Second>) const;
template Score<Tick>    Score<Quarter>::to<Tick>(time_input_t<Tick>) const;
template Score<Quarter> Score<Quarter>::to<Quarter>(time_input_t<Quarter>) const;
template Score<Second>  Score<Quarter>::to<Second>(time_input_t<Second>) const;
template Score<Tick>    Score<Second>::to<Tick>(time_input_t<Tick>) const;
template Score<Quarter> Score<Second>::to<Quarter>(time_input_t<Quarter>) const;
template Score<Second>  Score<Second>::to<Second>(time_input_t<Second>) const;

template void sort_tracks(vec<Track<Tick>>&, SortOrder);
template void sort_tracks(vec<Track<Quarter>>&, SortOrder);
template void sort_tracks(vec<Track<Second>>&, SortOrder);

template void sort_events(vec<Note<Tick>>&, SortOrder);
template void sort_events(vec<Note<Quarter>>&, SortOrder);
template void sort_events(vec<Note<Second>>&, SortOrder);
template void sort_events(vec<Pedal<Tick>>&, SortOrder);
template void sort_events(vec<Pedal<Quarter>>&, SortOrder);
template void sort_events(vec<Pedal<Second>>&, SortOrder);
template void sort_events(vec<ControlChange<Tick>>&, SortOrder);
template void sort_events(vec<ControlChange<Quarter>>&, SortOrder);
template void sort_events(vec<ControlChange<Second>>&, SortOrder);
template void sort_events(vec<TimeSignature<Tick>>&, SortOrder);
template void sort_events(vec<TimeSignature<Quarter>>&, SortOrder);
template void sort_events(vec<TimeSignature<Second>>&, SortOrder);
template void sort_events(vec<KeySignature<Tick>>&, SortOrder);
template void sort_events(vec<KeySignature<Quarter>>&, SortOrder);
template void sort_events(vec<KeySignature<Second>>&, SortOrder);
template void sort_events(vec<Tempo<Tick>>&, SortOrder);
template void sort_events(vec<Tempo<Quarter>>&, SortOrder);
template void sort_events(vec<Tempo<Second>>&, SortOrder);
template void sort_events(vec<PitchBend<Tick>>&, SortOrder);
template void sort_events(vec<PitchBend<Quarter>>&, SortOrder);
template void sort_events(vec<PitchBend<Second>>&, SortOrder);
template void sort_events(vec<TextEvent<Tick>>&, SortOrder);
template void sort_events(vec<TextEvent<Quarter>>&, SortOrder);
template void sort_events(vec<TextEvent<Second>>&, SortOrder);

template bool is_sorted(std::span<const Note<Tick>>, SortOrder);
template bool is_sorted(std::span<const Note<Quarter>>, SortOrder);
template bool is_sorted(std::span<const Note<Second>>, SortOrder);
template bool is_sorted(std::span<const Pedal<Tick>>, SortOrder);
template bool is_sorted(std::span<const Pedal<Quarter>>, SortOrder);
template bool is_sorted(std::span<const Pedal<Second>>, SortOrder);
template bool is_sorted(std::span<const ControlChange<Tick>>, SortOrder);
template bool is_sorted(std::span<const ControlChange<Quarter>>, SortOrder);
template bool is_sorted(std::span<const ControlChange<Second>>, SortOrder);
template bool is_sorted(std::span<const TimeSignature<Tick>>, SortOrder);
template bool is_sorted(std::span<const TimeSignature<Quarter>>, SortOrder);
template bool is_sorted(std::span<const TimeSignature<Second>>, SortOrder);
template bool is_sorted(std::span<const KeySignature<Tick>>, SortOrder);
template bool is_sorted(std::span<const KeySignature<Quarter>>, SortOrder);
template bool is_sorted(std::span<const KeySignature<Second>>, SortOrder);
template bool is_sorted(std::span<const Tempo<Tick>>, SortOrder);
template bool is_sorted(std::span<const Tempo<Quarter>>, SortOrder);
template bool is_sorted(std::span<const Tempo<Second>>, SortOrder);
template bool is_sorted(std::span<const PitchBend<Tick>>, SortOrder);
template bool is_sorted(std::span<const PitchBend<Quarter>>, SortOrder);
template bool is_sorted(std::span<const PitchBend<Second>>, SortOrder);
template bool is_sorted(std::span<const TextEvent<Tick>>, SortOrder);
template bool is_sorted(std::span<const TextEvent<Quarter>>, SortOrder);
template bool is_sorted(std::span<const TextEvent<Second>>, SortOrder);

}   // namespace symusic
