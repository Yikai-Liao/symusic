#include "symusic/event.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "symusic/detail/event_fields.h"
#include "utils.h"

namespace symusic {

namespace detail {

void throw_non_finite_field(const char* field_name) {
    throw std::invalid_argument(std::string(field_name) + " must be finite");
}

void throw_f32_field_error(const char* field_name, const f64 value) {
    if (!std::isfinite(value)) { throw_non_finite_field(field_name); }
    throw std::overflow_error(
        std::string(field_name) + " exceeds finite float32 range, got " + std::to_string(value)
    );
}

void throw_f32_duration_error(const f64 value) {
    if (value < 0.0) {
        throw std::invalid_argument("duration must be non-negative, got " + std::to_string(value));
    }
    throw_f32_field_error("duration", value);
}

void throw_tick_range_overflow(const char* field_name, const i64 value) {
    throw std::overflow_error(
        std::string(field_name) + " must fit in 32-bit Tick range, got " + std::to_string(value)
    );
}

void throw_negative_duration_i64(const i64 value) {
    throw std::invalid_argument("duration must be non-negative, got " + std::to_string(value));
}

void throw_int_range_oom(const char* field_name, const i64 low, const i64 high) {
    throw std::invalid_argument(
        std::string(field_name) + " must be in [" + std::to_string(low) + ", "
        + std::to_string(high) + "]"
    );
}

void throw_int_range_error(const char* field_name, const i64 low, const i64 high, const i64 value) {
    throw std::invalid_argument(
        std::string(field_name) + " must be in [" + std::to_string(low) + ", "
        + std::to_string(high) + "], got " + std::to_string(value)
    );
}

void throw_denominator_error(const i64 value) {
    throw std::invalid_argument(
        "denominator must be a power of 2 in [1, 128], got " + std::to_string(value)
    );
}

void throw_drum_channel_error(const u8 channel) {
    throw std::invalid_argument(
        "drum track (is_drum=true) requires MIDI channel 9 or unset, got "
        + std::to_string(channel)
    );
}

void throw_denominator_range_error() {
    throw std::invalid_argument("denominator must be a power of 2 in [1, 128]");
}

}   // namespace detail

// Layout invariants relied on by NumPy column copies.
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
typename T::unit Pedal<T>::end() const {
    return detail::add_time(time, duration);
}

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
f64 Tempo<T>::qpm() const {
    return mspq_to_qpm(mspq);
}

template<TType T>
void Tempo<T>::set_qpm(const f64 qpm) {
    mspq = qpm_to_mspq(qpm);
}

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
