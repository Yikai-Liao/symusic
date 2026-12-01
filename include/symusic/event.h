#pragma once

#include <concepts>
#include <iosfwd>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "symusic/detail/field_checks.h"
#include "symusic/mtype.h"

namespace symusic {

// Numeric events inherit empty TimeStamp<T> with `time` as the first data member, preserving
// std::is_standard_layout_v and std::is_trivially_copyable_v for SoA/C-ABI copies.

/** Timed musical note event. */
template<TType T = Tick>
struct Note : TimeStamp<T> {
    typename T::unit time{0};
    typename T::unit duration{0};
    i8               pitch{0};
    i8               velocity{64};   // MIDI 1.0 default 0x40

    Note() = default;

    /**
     * Construct a validated note (`duration >= 0`, `pitch` and `velocity` in `[0, 127]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `duration < 0`, `pitch`/`velocity` leaves `[0, 127]`, or a float input is non-finite.
     * std::overflow_error
     *     If `time` or `duration` leaves `T::unit` range.
     */
    SYMUSIC_DETAIL_ALWAYS_INLINE Note(
        time_input_t<T> time, time_input_t<T> duration, i64 pitch, i64 velocity = 64
    ) :
        time{detail::checked_time_input<T>(time, "time")},
        duration{detail::checked_duration_input<T>(duration)},
        pitch{detail::checked_int_range<i8>(pitch, 0, 127, "pitch")},
        velocity{detail::checked_int_range<i8>(velocity, 0, 127, "velocity")} {}

    /**
     * Return `time + duration` using checked arithmetic.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If `time + duration` leaves `T::unit` range.
     * std::invalid_argument
     *     If `time` or `duration` is non-finite.
     */
    [[nodiscard]] typename T::unit end() const;

    /** Return true if `duration == 0` or `velocity == 0`. */
    [[nodiscard]] bool is_silent() const;

    /**
     * Add `offset` to `pitch` in place.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `pitch + offset` leaves `[0, 127]`. `pitch` is unchanged.
     */
    void shift_pitch(i64 offset);

    /**
     * Add `offset` to `velocity` in place.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `velocity + offset` leaves `[0, 127]`. `velocity` is unchanged.
     */
    void shift_velocity(i64 offset);

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const Note&) const = default;
};

/**
 * Sustain-pedal interval derived on demand by `Track::pedals()`.
 *
 * Notes
 * -----
 * Never stored directly; sustain state is stored as CC64 `ControlChange` events.
 */
template<TType T = Tick>
struct Pedal : TimeStamp<T> {
    typename T::unit time{0};
    typename T::unit duration{0};

    Pedal() = default;

    /**
     * Construct a validated pedal interval.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `duration < 0` or a float input is non-finite.
     * std::overflow_error
     *     If `time` or `duration` leaves `T::unit` range.
     */
    SYMUSIC_DETAIL_ALWAYS_INLINE Pedal(time_input_t<T> time, time_input_t<T> duration) :
        time{detail::checked_time_input<T>(time, "time")},
        duration{detail::checked_duration_input<T>(duration)} {}

    /**
     * Return `time + duration` using checked arithmetic.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If `time + duration` leaves `T::unit` range.
     * std::invalid_argument
     *     If `time` or `duration` is non-finite.
     */
    [[nodiscard]] typename T::unit end() const;

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const Pedal&) const = default;
};

/** MIDI control change (CC) event. */
template<TType T = Tick>
struct ControlChange : TimeStamp<T> {
    typename T::unit time{0};
    u8               number{0};
    u8               value{0};

    ControlChange() = default;

    /**
     * Construct a validated control change event (`number`, `value` in `[0, 127]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `number` or `value` leaves `[0, 127]`, or `time` is non-finite.
     * std::overflow_error
     *     If `time` leaves `T::unit` range.
     */
    SYMUSIC_DETAIL_ALWAYS_INLINE ControlChange(time_input_t<T> time, i64 number, i64 value) :
        time{detail::checked_time_input<T>(time, "time")},
        number{detail::checked_int_range<u8>(number, 0, 127, "number")},
        value{detail::checked_int_range<u8>(value, 0, 127, "value")} {}

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const ControlChange&) const = default;
};

/** Time signature change event (defaults to 4/4). */
template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};

    TimeSignature() = default;

    /**
     * Construct a validated time signature (`numerator` in `[1, 255]`, `denominator` a power of 2
     * in `[1, 128]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `numerator` or `denominator` is invalid, or `time` is non-finite.
     * std::overflow_error
     *     If `time` leaves `T::unit` range.
     */
    SYMUSIC_DETAIL_ALWAYS_INLINE TimeSignature(
        time_input_t<T> time, i64 numerator, i64 denominator
    ) :
        time{detail::checked_time_input<T>(time, "time")},
        numerator{detail::checked_int_range<u8>(numerator, 1, 255, "numerator")},
        denominator{detail::checked_time_signature_denominator(denominator)} {}

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TimeSignature&) const = default;
};

/** Key signature event encoded by circle-of-fifths `fifths` (`-7..7`) and mode (`minor`). */
template<TType T = Tick>
struct KeySignature : TimeStamp<T> {
    typename T::unit time{0};
    i8               fifths{0};   // -7..7 (flats..sharps)
    bool             minor{false};

    KeySignature() = default;

    /**
     * Construct a validated key signature (`fifths` in `[-7, 7]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `fifths` leaves `[-7, 7]` or `time` is non-finite.
     * std::overflow_error
     *     If `time` leaves `T::unit` range.
     */
    SYMUSIC_DETAIL_ALWAYS_INLINE KeySignature(
        time_input_t<T> time, i64 fifths, bool minor = false
    ) :
        time{detail::checked_time_input<T>(time, "time")},
        fifths{detail::checked_int_range<i8>(fifths, -7, 7, "fifths")}, minor{minor} {}

    /** Return the tonic pitch class in `[0, 11]` (`0` = C): `(7 * fifths + 9 * minor) mod 12`. */
    [[nodiscard]] u8 tonic() const;

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const KeySignature&) const = default;
};

/**
 * Tempo change event stored as microseconds per quarter note (`mspq > 0`, default `500000` = 120
 * QPM).
 *
 * Notes
 * -----
 * Intentionally omits a two-argument constructor so callers choose `from_qpm` or `from_mspq`
 * explicitly.
 */
template<TType T = Tick>
struct Tempo : TimeStamp<T> {
    typename T::unit time{0};
    i32              mspq{500000};   // microseconds per quarter (> 0)

    Tempo() = default;

    /**
     * Construct a tempo event from quarter notes per minute (`qpm`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `qpm <= 0`, non-finite, or rounds to `mspq < 1`, or if `time` is non-finite.
     * std::overflow_error
     *     If `time` leaves `T::unit` range or rounded `mspq` exceeds `i32`.
     */
    [[nodiscard]] static Tempo from_qpm(time_input_t<T> time, f64 qpm);

    /**
     * Construct a tempo event from microseconds per quarter note (`mspq` in `[1, INT32_MAX]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `mspq` leaves `[1, INT32_MAX]` or `time` is non-finite.
     * std::overflow_error
     *     If `time` leaves `T::unit` range.
     */
    [[nodiscard]] static SYMUSIC_DETAIL_ALWAYS_INLINE Tempo
    from_mspq(time_input_t<T> time, i64 mspq) {
        Tempo result;
        result.time = detail::checked_time_input<T>(time, "time");
        result.mspq
            = detail::checked_int_range<i32>(mspq, 1, std::numeric_limits<i32>::max(), "mspq");
        return result;
    }

    /**
     * Convert quarter notes per minute to rounded `mspq` (`>= 1`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `qpm <= 0`, non-finite, or rounds to `< 1`.
     * std::overflow_error
     *     If `60000000.0 / qpm`, rounded half away from zero, exceeds `i32`.
     */
    [[nodiscard]] static i32 qpm_to_mspq(f64 qpm);

    /**
     * Convert microseconds per quarter note (`mspq > 0`) to quarter notes per minute.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `mspq <= 0`.
     */
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq) {
        if (mspq <= 0) { throw std::invalid_argument("mspq must be positive"); }
        return 60000000.0 / static_cast<f64>(mspq);
    }

    /**
     * Return tempo in quarter notes per minute (`60000000.0 / mspq`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `mspq <= 0`.
     */
    [[nodiscard]] f64 qpm() const;

    /**
     * Set `mspq` from quarter notes per minute.
     *
     * Throws
     * ------
     * std::invalid_argument, std::overflow_error
     *     Under the same conditions as `qpm_to_mspq`. `mspq` is unchanged on failure.
     */
    void set_qpm(f64 qpm);

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const Tempo&) const = default;
};

/** 14-bit signed MIDI pitch bend event (`value` in `[-8192, 8191]`, `0` = center). */
template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};

    PitchBend() = default;

    /**
     * Construct a validated pitch bend (`value` in `[-8192, 8191]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `value` leaves `[-8192, 8191]` or `time` is non-finite.
     * std::overflow_error
     *     If `time` leaves `T::unit` range.
     */
    SYMUSIC_DETAIL_ALWAYS_INLINE PitchBend(time_input_t<T> time, i64 value) :
        time{detail::checked_time_input<T>(time, "time")},
        value{detail::checked_int_range<i32>(value, -8192, 8191, "value")} {}

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const PitchBend&) const = default;
};

/** Timed UTF-8 text event used for lyrics and score markers. */
template<TType T = Tick>
struct TextEvent : TimeStamp<T> {
    typename T::unit time{0};
    std::string      text{};   // UTF-8

    TextEvent() = default;

    /**
     * Construct a text event with validated `time` (`text` is stored verbatim; UTF-8 is checked on
     * MIDI export).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `time` is non-finite.
     * std::overflow_error
     *     If `time` leaves `T::unit` range.
     */
    TextEvent(time_input_t<T> time, std::string text) :
        time{detail::checked_time_input<T>(time, "time")}, text{std::move(text)} {}

    /** Format as a human-readable string. */
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TextEvent&) const = default;
};

/** Closed set of the 8 concrete event templates parameterized by a `TType`. */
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

/** Matches timed events carrying a `duration` field (`Note`, `Pedal`). */
template<typename T>
concept HasDuration = TimeEvent<T> && requires(T t) {
    { t.duration } -> std::convertible_to<typename T::unit>;
};

/**
 * Shift `event.time` by `offset` in place.
 *
 * Throws
 * ------
 * std::overflow_error
 *     If `offset` or `event.time + offset` leaves `E::unit` range. `event` is unchanged.
 * std::invalid_argument
 *     If `offset` or `event.time` is non-finite. `event` is unchanged.
 */
template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset);

/** Stream `event.to_string()` into `os`. */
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
