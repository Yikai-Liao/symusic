#include "symusic/event.h"

#include <cmath>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "symusic/detail/event_fields.h"
#include "utils.h"

namespace symusic {

// Layout invariants relied on by NumPy column copies and C ABI snapshot copies.
static_assert(std::is_standard_layout_v<Note<Tick>> && std::is_trivially_copyable_v<Note<Tick>>);
static_assert(
    std::is_standard_layout_v<Note<Quarter>> && std::is_trivially_copyable_v<Note<Quarter>>
);
static_assert(
    std::is_standard_layout_v<Note<Second>> && std::is_trivially_copyable_v<Note<Second>>
);
static_assert(std::is_standard_layout_v<Pedal<Tick>> && std::is_trivially_copyable_v<Pedal<Tick>>);
static_assert(
    std::is_standard_layout_v<ControlChange<Tick>>
    && std::is_trivially_copyable_v<ControlChange<Tick>>
);
static_assert(
    std::is_standard_layout_v<TimeSignature<Tick>>
    && std::is_trivially_copyable_v<TimeSignature<Tick>>
);
static_assert(
    std::is_standard_layout_v<KeySignature<Tick>>
    && std::is_trivially_copyable_v<KeySignature<Tick>>
);
static_assert(std::is_standard_layout_v<Tempo<Tick>> && std::is_trivially_copyable_v<Tempo<Tick>>);
static_assert(
    std::is_standard_layout_v<PitchBend<Tick>> && std::is_trivially_copyable_v<PitchBend<Tick>>
);
// Forbid aggregate initialization so Tempo construction always validates mspq >= 1.
static_assert(!std::is_aggregate_v<Tempo<Tick>>);

extern template std::string Note<Tick>::to_string() const;
extern template std::string Note<Quarter>::to_string() const;
extern template std::string Note<Second>::to_string() const;

extern template std::string Pedal<Tick>::to_string() const;
extern template std::string Pedal<Quarter>::to_string() const;
extern template std::string Pedal<Second>::to_string() const;

extern template std::string ControlChange<Tick>::to_string() const;
extern template std::string ControlChange<Quarter>::to_string() const;
extern template std::string ControlChange<Second>::to_string() const;

extern template std::string TimeSignature<Tick>::to_string() const;
extern template std::string TimeSignature<Quarter>::to_string() const;
extern template std::string TimeSignature<Second>::to_string() const;

extern template std::string KeySignature<Tick>::to_string() const;
extern template std::string KeySignature<Quarter>::to_string() const;
extern template std::string KeySignature<Second>::to_string() const;

extern template std::string Tempo<Tick>::to_string() const;
extern template std::string Tempo<Quarter>::to_string() const;
extern template std::string Tempo<Second>::to_string() const;

extern template std::string PitchBend<Tick>::to_string() const;
extern template std::string PitchBend<Quarter>::to_string() const;
extern template std::string PitchBend<Second>::to_string() const;

extern template std::string TextEvent<Tick>::to_string() const;
extern template std::string TextEvent<Quarter>::to_string() const;
extern template std::string TextEvent<Second>::to_string() const;

template<TType T>
Note<T>::Note(
    const time_input_t<T> time, const time_input_t<T> duration, const i64 pitch, const i64 velocity
) :
    time{detail::checked_event_field<Note<T>, 0>(time)},
    duration{detail::checked_event_field<Note<T>, 1>(duration)},
    pitch{detail::checked_event_field<Note<T>, 2>(pitch)},
    velocity{detail::checked_event_field<Note<T>, 3>(velocity)} {}

template<TType T>
typename T::unit Note<T>::end() const {
    return detail::add_time(time, duration);
}

template<TType T>
bool Note<T>::is_silent() const {
    return duration == typename T::unit{0} || velocity == 0;
}

template<TType T>
void Note<T>::shift_pitch(const i64 offset) {
    pitch = detail::checked_shift_midi7(pitch, offset, "pitch");
}

template<TType T>
void Note<T>::shift_velocity(const i64 offset) {
    velocity = detail::checked_shift_midi7(velocity, offset, "velocity");
}

template<TType T>
Pedal<T>::Pedal(const time_input_t<T> time, const time_input_t<T> duration) :
    time{detail::checked_event_field<Pedal<T>, 0>(time)},
    duration{detail::checked_event_field<Pedal<T>, 1>(duration)} {}

template<TType T>
typename T::unit Pedal<T>::end() const {
    return detail::add_time(time, duration);
}

template<TType T>
ControlChange<T>::ControlChange(const time_input_t<T> time, const i64 number, const i64 value) :
    time{detail::checked_event_field<ControlChange<T>, 0>(time)},
    number{detail::checked_event_field<ControlChange<T>, 1>(number)},
    value{detail::checked_event_field<ControlChange<T>, 2>(value)} {}

template<TType T>
TimeSignature<T>::TimeSignature(
    const time_input_t<T> time, const i64 numerator, const i64 denominator
) :
    time{detail::checked_event_field<TimeSignature<T>, 0>(time)},
    numerator{detail::checked_event_field<TimeSignature<T>, 1>(numerator)},
    denominator{detail::checked_event_field<TimeSignature<T>, 2>(denominator)} {}

template<TType T>
KeySignature<T>::KeySignature(const time_input_t<T> time, const i64 fifths, const bool minor) :
    time{detail::checked_event_field<KeySignature<T>, 0>(time)},
    fifths{detail::checked_event_field<KeySignature<T>, 1>(fifths)}, minor{minor} {}

template<TType T>
u8 KeySignature<T>::tonic() const {
    // Circle of fifths (+7 semitones per sharp); relative minor is -3 == +9 (mod 12).
    const int rem = (7 * static_cast<int>(fifths) + 9 * (minor ? 1 : 0)) % 12;
    return static_cast<u8>(rem < 0 ? rem + 12 : rem);
}

template<TType T>
i32 Tempo<T>::qpm_to_mspq(const f64 qpm) {
    // Negated `>` catches NaN alongside <= 0.
    if (!(qpm > 0.0) || !std::isfinite(qpm)) {
        throw std::invalid_argument("qpm must be positive and finite");
    }
    const i32 rounded = detail::round_to_i32(60000000.0 / qpm);
    if (rounded < 1) { throw std::invalid_argument("qpm is too large: mspq would be zero"); }
    return rounded;
}

template<TType T>
Tempo<T> Tempo<T>::from_qpm(const time_input_t<T> time, const f64 qpm) {
    Tempo<T> result;
    result.time = detail::checked_event_field<Tempo<T>, 0>(time);
    result.mspq = qpm_to_mspq(qpm);
    return result;
}

template<TType T>
Tempo<T> Tempo<T>::from_mspq(const time_input_t<T> time, const i64 mspq) {
    Tempo<T> result;
    result.time = detail::checked_event_field<Tempo<T>, 0>(time);
    result.mspq = detail::checked_event_field<Tempo<T>, 1>(mspq);
    return result;
}

template<TType T>
f64 Tempo<T>::qpm() const {
    return mspq_to_qpm(mspq);
}

template<TType T>
void Tempo<T>::set_qpm(const f64 qpm) {
    mspq = qpm_to_mspq(qpm);
}

template<TType T>
PitchBend<T>::PitchBend(const time_input_t<T> time, const i64 value) :
    time{detail::checked_event_field<PitchBend<T>, 0>(time)},
    value{detail::checked_event_field<PitchBend<T>, 1>(value)} {}

template<TType T>
TextEvent<T>::TextEvent(const time_input_t<T> time, std::string text) :
    time{detail::checked_event_field<TextEvent<T>, 0>(time)}, text{std::move(text)} {}

template<TimeEvent E>
void shift_time(E& event, const time_input_t<typename E::ttype> offset) {
    using T            = typename E::ttype;
    const auto checked = detail::checked_time_input<T>(offset, "offset");
    event.time         = detail::shifted_time<T>(event.time, checked);
}

template struct Note<Tick>;
template struct Note<Quarter>;
template struct Note<Second>;

template struct Pedal<Tick>;
template struct Pedal<Quarter>;
template struct Pedal<Second>;

template struct ControlChange<Tick>;
template struct ControlChange<Quarter>;
template struct ControlChange<Second>;

template struct TimeSignature<Tick>;
template struct TimeSignature<Quarter>;
template struct TimeSignature<Second>;

template struct KeySignature<Tick>;
template struct KeySignature<Quarter>;
template struct KeySignature<Second>;

template struct Tempo<Tick>;
template struct Tempo<Quarter>;
template struct Tempo<Second>;

template struct PitchBend<Tick>;
template struct PitchBend<Quarter>;
template struct PitchBend<Second>;

template struct TextEvent<Tick>;
template struct TextEvent<Quarter>;
template struct TextEvent<Second>;

template void shift_time(Note<Tick>&, time_input_t<Tick>);
template void shift_time(Note<Quarter>&, time_input_t<Quarter>);
template void shift_time(Note<Second>&, time_input_t<Second>);
template void shift_time(Pedal<Tick>&, time_input_t<Tick>);
template void shift_time(Pedal<Quarter>&, time_input_t<Quarter>);
template void shift_time(Pedal<Second>&, time_input_t<Second>);
template void shift_time(ControlChange<Tick>&, time_input_t<Tick>);
template void shift_time(ControlChange<Quarter>&, time_input_t<Quarter>);
template void shift_time(ControlChange<Second>&, time_input_t<Second>);
template void shift_time(TimeSignature<Tick>&, time_input_t<Tick>);
template void shift_time(TimeSignature<Quarter>&, time_input_t<Quarter>);
template void shift_time(TimeSignature<Second>&, time_input_t<Second>);
template void shift_time(KeySignature<Tick>&, time_input_t<Tick>);
template void shift_time(KeySignature<Quarter>&, time_input_t<Quarter>);
template void shift_time(KeySignature<Second>&, time_input_t<Second>);
template void shift_time(Tempo<Tick>&, time_input_t<Tick>);
template void shift_time(Tempo<Quarter>&, time_input_t<Quarter>);
template void shift_time(Tempo<Second>&, time_input_t<Second>);
template void shift_time(PitchBend<Tick>&, time_input_t<Tick>);
template void shift_time(PitchBend<Quarter>&, time_input_t<Quarter>);
template void shift_time(PitchBend<Second>&, time_input_t<Second>);
template void shift_time(TextEvent<Tick>&, time_input_t<Tick>);
template void shift_time(TextEvent<Quarter>&, time_input_t<Quarter>);
template void shift_time(TextEvent<Second>&, time_input_t<Second>);

}   // namespace symusic
