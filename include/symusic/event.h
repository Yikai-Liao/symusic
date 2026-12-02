#pragma once

#include <concepts>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "symusic/mtype.h"

namespace symusic {

// Every numeric event inherits empty TimeStamp<T> and declares `time` as its first member,
// keeping std::is_standard_layout_v and std::is_trivially_copyable_v true.
template<TType T = Tick>
struct Note : TimeStamp<T> {
    typename T::unit time{0};
    typename T::unit duration{0};
    i8               pitch{0};
    i8               velocity{64};   // MIDI 1.0 default 0x40

    Note() = default;
    Note(time_input_t<T> time, time_input_t<T> duration, i64 pitch, i64 velocity = 64);

    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] bool             is_silent() const;   // duration == 0 || velocity == 0
    void                           shift_pitch(i64 offset);
    void                           shift_velocity(i64 offset);
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Note&) const = default;
};

template<TType T = Tick>
struct Pedal : TimeStamp<T> {   // derived on demand by Track::pedals(); never stored
    typename T::unit time{0};
    typename T::unit duration{0};

    Pedal() = default;
    Pedal(time_input_t<T> time, time_input_t<T> duration);

    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Pedal&) const = default;
};

template<TType T = Tick>
struct ControlChange : TimeStamp<T> {
    typename T::unit time{0};
    u8               number{0};
    u8               value{0};

    ControlChange() = default;
    ControlChange(time_input_t<T> time, i64 number, i64 value);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};

    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct KeySignature : TimeStamp<T> {
    typename T::unit time{0};
    i8               fifths{0};   // -7..7 sharps/flats
    bool             minor{false};

    KeySignature() = default;
    KeySignature(time_input_t<T> time, i64 fifths, bool minor = false);

    [[nodiscard]] u8          tonic() const;   // (7 * fifths + 9 * minor) mod 12 floored, 0..11
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const KeySignature&) const = default;
};

template<TType T = Tick>
struct Tempo : TimeStamp<T> {
    typename T::unit time{0};
    i32              mspq{500000};   // microseconds per quarter (> 0)

    Tempo() = default;   // no two-number constructor: Tempo<Tick>{0, 120} does not compile
    [[nodiscard]] static Tempo         from_qpm(time_input_t<T> time, f64 qpm);
    [[nodiscard]] static Tempo         from_mspq(time_input_t<T> time, i64 mspq);
    [[nodiscard]] static i32           qpm_to_mspq(f64 qpm);
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq) {
        if (mspq <= 0) { throw std::invalid_argument("mspq must be positive"); }
        return 60000000.0 / static_cast<f64>(mspq);
    }

    [[nodiscard]] f64         qpm() const;
    void                      set_qpm(f64 qpm);
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const Tempo&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};

    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value);   // -8192..8191

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const PitchBend&) const = default;
};

template<TType T = Tick>
struct TextEvent : TimeStamp<T> {
    typename T::unit time{0};
    std::string      text{};   // UTF-8

    TextEvent() = default;
    TextEvent(time_input_t<T> time, std::string text);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TextEvent&) const = default;
};

// Closed event concept: only the 8 concrete event templates over TType.
template<typename E>
concept TimeEvent
    = requires { typename E::ttype; } && TType<typename E::ttype>
      && (std::same_as<E, Note<typename E::ttype>> || std::same_as<E, Pedal<typename E::ttype>>
          || std::same_as<E, ControlChange<typename E::ttype>>
          || std::same_as<E, TimeSignature<typename E::ttype>>
          || std::same_as<E, KeySignature<typename E::ttype>>
          || std::same_as<E, Tempo<typename E::ttype>>
          || std::same_as<E, PitchBend<typename E::ttype>>
          || std::same_as<E, TextEvent<typename E::ttype>>);

template<typename T>
concept HasDuration = TimeEvent<T> && requires(T t) {
    { t.duration } -> std::convertible_to<typename T::unit>;
};

template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset);

template<TimeEvent E>
std::ostream& operator<<(std::ostream& os, const E& event);

extern template struct Note<Tick>;
extern template struct Note<Quarter>;
extern template struct Note<Second>;

extern template struct Pedal<Tick>;
extern template struct Pedal<Quarter>;
extern template struct Pedal<Second>;

extern template struct ControlChange<Tick>;
extern template struct ControlChange<Quarter>;
extern template struct ControlChange<Second>;

extern template struct TimeSignature<Tick>;
extern template struct TimeSignature<Quarter>;
extern template struct TimeSignature<Second>;

extern template struct KeySignature<Tick>;
extern template struct KeySignature<Quarter>;
extern template struct KeySignature<Second>;

extern template struct Tempo<Tick>;
extern template struct Tempo<Quarter>;
extern template struct Tempo<Second>;

extern template struct PitchBend<Tick>;
extern template struct PitchBend<Quarter>;
extern template struct PitchBend<Second>;

extern template struct TextEvent<Tick>;
extern template struct TextEvent<Quarter>;
extern template struct TextEvent<Second>;

extern template void shift_time(Note<Tick>&, time_input_t<Tick>);
extern template void shift_time(Note<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(Note<Second>&, time_input_t<Second>);
extern template void shift_time(Pedal<Tick>&, time_input_t<Tick>);
extern template void shift_time(Pedal<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(Pedal<Second>&, time_input_t<Second>);
extern template void shift_time(ControlChange<Tick>&, time_input_t<Tick>);
extern template void shift_time(ControlChange<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(ControlChange<Second>&, time_input_t<Second>);
extern template void shift_time(TimeSignature<Tick>&, time_input_t<Tick>);
extern template void shift_time(TimeSignature<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(TimeSignature<Second>&, time_input_t<Second>);
extern template void shift_time(KeySignature<Tick>&, time_input_t<Tick>);
extern template void shift_time(KeySignature<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(KeySignature<Second>&, time_input_t<Second>);
extern template void shift_time(Tempo<Tick>&, time_input_t<Tick>);
extern template void shift_time(Tempo<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(Tempo<Second>&, time_input_t<Second>);
extern template void shift_time(PitchBend<Tick>&, time_input_t<Tick>);
extern template void shift_time(PitchBend<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(PitchBend<Second>&, time_input_t<Second>);
extern template void shift_time(TextEvent<Tick>&, time_input_t<Tick>);
extern template void shift_time(TextEvent<Quarter>&, time_input_t<Quarter>);
extern template void shift_time(TextEvent<Second>&, time_input_t<Second>);

extern template std::ostream& operator<<(std::ostream&, const Note<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const Note<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const Note<Second>&);
extern template std::ostream& operator<<(std::ostream&, const Pedal<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const Pedal<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const Pedal<Second>&);
extern template std::ostream& operator<<(std::ostream&, const ControlChange<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const ControlChange<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const ControlChange<Second>&);
extern template std::ostream& operator<<(std::ostream&, const TimeSignature<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const TimeSignature<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const TimeSignature<Second>&);
extern template std::ostream& operator<<(std::ostream&, const KeySignature<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const KeySignature<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const KeySignature<Second>&);
extern template std::ostream& operator<<(std::ostream&, const Tempo<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const Tempo<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const Tempo<Second>&);
extern template std::ostream& operator<<(std::ostream&, const PitchBend<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const PitchBend<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const PitchBend<Second>&);
extern template std::ostream& operator<<(std::ostream&, const TextEvent<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const TextEvent<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const TextEvent<Second>&);

}   // namespace symusic
