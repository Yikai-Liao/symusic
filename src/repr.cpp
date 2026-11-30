#include <ostream>
#include <string>
#include <string_view>

#include <fmt/core.h>

#include "symusic/event.h"

namespace symusic {

namespace {

template <TType T> constexpr std::string_view ttype_name() noexcept {
  if constexpr (std::same_as<T, Tick>) {
    return "Tick";
  } else if constexpr (std::same_as<T, Quarter>) {
    return "Quarter";
  } else {
    return "Second";
  }
}

template <typename U> std::string format_time(const U value) {
  if constexpr (std::floating_point<U>) {
    return fmt::format("{:.2f}", value);
  } else {
    return fmt::format("{}", value);
  }
}

} // namespace

template <TType T> std::string Note<T>::to_string() const {
  return fmt::format(
      "Note(time={}, duration={}, pitch={}, velocity={}, ttype='{}')",
      format_time(time), format_time(duration), pitch, velocity,
      ttype_name<T>());
}

template <TType T> std::string Pedal<T>::to_string() const {
  return fmt::format("Pedal(time={}, duration={}, ttype='{}')",
                     format_time(time), format_time(duration), ttype_name<T>());
}

template <TType T> std::string ControlChange<T>::to_string() const {
  return fmt::format("ControlChange(time={}, number={}, value={}, ttype='{}')",
                     format_time(time), number, value, ttype_name<T>());
}

template <TType T> std::string TimeSignature<T>::to_string() const {
  return fmt::format(
      "TimeSignature(time={}, numerator={}, denominator={}, ttype='{}')",
      format_time(time), numerator, denominator, ttype_name<T>());
}

template <TType T> std::string KeySignature<T>::to_string() const {
  return fmt::format("KeySignature(time={}, fifths={}, minor={}, ttype='{}')",
                     format_time(time), fifths, minor, ttype_name<T>());
}

template <TType T> std::string Tempo<T>::to_string() const {
  return fmt::format("Tempo(time={}, qpm={}, mspq={}, ttype='{}')",
                     format_time(time), qpm(), mspq, ttype_name<T>());
}

template <TType T> std::string PitchBend<T>::to_string() const {
  return fmt::format("PitchBend(time={}, value={}, ttype='{}')",
                     format_time(time), value, ttype_name<T>());
}

template <TType T> std::string TextEvent<T>::to_string() const {
  return fmt::format("TextEvent(time={}, text='{}', ttype='{}')",
                     format_time(time), text, ttype_name<T>());
}

template <TimeEvent E>
std::ostream &operator<<(std::ostream &os, const E &event) {
  return os << event.to_string();
}

template std::string Note<Tick>::to_string() const;
template std::string Note<Quarter>::to_string() const;
template std::string Note<Second>::to_string() const;

template std::string Pedal<Tick>::to_string() const;
template std::string Pedal<Quarter>::to_string() const;
template std::string Pedal<Second>::to_string() const;

template std::string ControlChange<Tick>::to_string() const;
template std::string ControlChange<Quarter>::to_string() const;
template std::string ControlChange<Second>::to_string() const;

template std::string TimeSignature<Tick>::to_string() const;
template std::string TimeSignature<Quarter>::to_string() const;
template std::string TimeSignature<Second>::to_string() const;

template std::string KeySignature<Tick>::to_string() const;
template std::string KeySignature<Quarter>::to_string() const;
template std::string KeySignature<Second>::to_string() const;

template std::string Tempo<Tick>::to_string() const;
template std::string Tempo<Quarter>::to_string() const;
template std::string Tempo<Second>::to_string() const;

template std::string PitchBend<Tick>::to_string() const;
template std::string PitchBend<Quarter>::to_string() const;
template std::string PitchBend<Second>::to_string() const;

template std::string TextEvent<Tick>::to_string() const;
template std::string TextEvent<Quarter>::to_string() const;
template std::string TextEvent<Second>::to_string() const;

template std::ostream &operator<<(std::ostream &, const Note<Tick> &);
template std::ostream &operator<<(std::ostream &, const Note<Quarter> &);
template std::ostream &operator<<(std::ostream &, const Note<Second> &);
template std::ostream &operator<<(std::ostream &, const Pedal<Tick> &);
template std::ostream &operator<<(std::ostream &, const Pedal<Quarter> &);
template std::ostream &operator<<(std::ostream &, const Pedal<Second> &);
template std::ostream &operator<<(std::ostream &, const ControlChange<Tick> &);
template std::ostream &operator<<(std::ostream &,
                                  const ControlChange<Quarter> &);
template std::ostream &operator<<(std::ostream &,
                                  const ControlChange<Second> &);
template std::ostream &operator<<(std::ostream &, const TimeSignature<Tick> &);
template std::ostream &operator<<(std::ostream &,
                                  const TimeSignature<Quarter> &);
template std::ostream &operator<<(std::ostream &,
                                  const TimeSignature<Second> &);
template std::ostream &operator<<(std::ostream &, const KeySignature<Tick> &);
template std::ostream &operator<<(std::ostream &,
                                  const KeySignature<Quarter> &);
template std::ostream &operator<<(std::ostream &, const KeySignature<Second> &);
template std::ostream &operator<<(std::ostream &, const Tempo<Tick> &);
template std::ostream &operator<<(std::ostream &, const Tempo<Quarter> &);
template std::ostream &operator<<(std::ostream &, const Tempo<Second> &);
template std::ostream &operator<<(std::ostream &, const PitchBend<Tick> &);
template std::ostream &operator<<(std::ostream &, const PitchBend<Quarter> &);
template std::ostream &operator<<(std::ostream &, const PitchBend<Second> &);
template std::ostream &operator<<(std::ostream &, const TextEvent<Tick> &);
template std::ostream &operator<<(std::ostream &, const TextEvent<Quarter> &);
template std::ostream &operator<<(std::ostream &, const TextEvent<Second> &);

} // namespace symusic
