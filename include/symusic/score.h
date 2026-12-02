#pragma once

#include <concepts>
#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <span>
#include <string>

#include "symusic/track.h"

namespace symusic {

/** Version of the pointer-free binary score exchange format. */
inline constexpr u32 SYMS_VERSION = 1;

/**
 * Multi-track symbolic music score parameterized by time unit `T`.
 *
 * Holds instrument/drum `tracks`, score-wide timeline metadata (`time_signatures`,
 * `key_signatures`, `tempos`, `markers`), and positive tick resolution `tpq()`.
 */
template<TType T = Tick>
class Score {
public:
    using ttype      = T;
    using unit       = typename T::unit;
    using track_type = Track<T>;

    vec<Track<T>>         tracks;
    vec<TimeSignature<T>> time_signatures;
    vec<KeySignature<T>>  key_signatures;
    vec<Tempo<T>>         tempos;
    vec<TextEvent<T>>     markers;

    Score() = default;   // tpq() == 960

    /**
     * Construct an empty score with `tpq` ticks per quarter note (`[1, INT32_MAX]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `tpq` leaves `[1, INT32_MAX]`.
     */
    explicit Score(i64 tpq);

    /**
     * Construct a score with validated `tpq` (`[1, INT32_MAX]`) and moved track/metadata vectors.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `tpq` leaves `[1, INT32_MAX]`.
     */
    Score(
        i64                   tpq,
        vec<Track<T>>         tracks,
        vec<TimeSignature<T>> time_signatures,
        vec<KeySignature<T>>  key_signatures,
        vec<Tempo<T>>         tempos,
        vec<TextEvent<T>>     markers
    );

    /**
     * Decode Standard MIDI File (SMF 0 or 1, TPQ division) bytes into a `Score<T>`.
     *
     * Throws
     * ------
     * ParseError
     *     If bytes are malformed, SMF Format 2 or SMPTE division is used, TPQ is outside
     *     `[1, 32767]`, or a channel data byte exceeds 127 under `ByteOverflow::Raise`.
     * std::invalid_argument
     *     If `opts.overflow` is invalid.
     * std::overflow_error
     *     If an event tick exceeds `i32` or converted times leave `T::unit` range.
     */
    [[nodiscard]] static Score from_midi(
        std::span<const u8> bytes, const MidiReadOptions& opts = {}
    );

    /**
     * Read a MIDI file from `path` and decode it via `from_midi`.
     *
     * `path` must name an existing regular file.
     *
     * Throws
     * ------
     * std::filesystem::filesystem_error
     *     If `path` names a directory (`EISDIR`) or any other non-regular file such as a FIFO,
     *     socket, or character/block device (`ESPIPE`), or if opening or reading `path` fails.
     * ParseError, std::invalid_argument, std::overflow_error
     *     Under the same conditions as `from_midi`.
     */
    [[nodiscard]] static Score read_midi(
        const std::filesystem::path& path, const MidiReadOptions& opts = {}
    );

    /**
     * Encode this score as SMF Format 1 bytes (converting to `Tick` first when `T` is not `Tick`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `tpq()` leaves `[1, 32767]`, a float timestamp/duration is non-finite (when `T` is
     *     not `Tick`), any event tick is negative, any stored field violates SMF bounds (track
     *     `program` outside `[0, 127]`, note `duration < 0` or `pitch`/`velocity` outside
     *     `[0, 127]`, `ControlChange` `number`/`value` outside `[0, 127]`, `PitchBend` `value`
     *     outside `[-8192, 8191]`, `TimeSignature` `numerator == 0` or `denominator` not a power
     *     of 2 in `[1, 128]`, `KeySignature` `fifths` outside `[-7, 7]`, or `Tempo` `mspq`
     *     outside `[1, 16777215]`), or exported text is not valid UTF-8.
     * std::overflow_error
     *     If unit conversion or a note's `end()` exceeds `i32`, any inter-event tick delta or
     *     exported text payload length is `>= 2^28` (28-bit SMF VLQ limit), the emitted track
     *     count exceeds `65535`, or an `MTrk` chunk exceeds `UINT32_MAX` bytes.
     */
    [[nodiscard]] vec<u8> to_midi() const;

    /**
     * Encode this score via `to_midi()` and write the resulting bytes to `path`.
     *
     * Validates and encodes completely before opening `path`. `path` must name a regular file
     * (or a non-existent path to create).
     *
     * Throws
     * ------
     * std::invalid_argument, std::overflow_error
     *     Under the same conditions as `to_midi()`.
     * std::filesystem::filesystem_error
     *     If `path` names a directory (`EISDIR`) or any other non-regular file such as a FIFO,
     *     socket, or character/block device (`ESPIPE`), or if opening, writing, or closing `path`
     *     fails.
     */
    void write_midi(const std::filesystem::path& path) const;

    /**
     * Encode this score as SYMS bytes (format version `SYMS_VERSION`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If any field violates domain invariants or any text is not valid UTF-8.
     * std::overflow_error
     *     If the encoded buffer size overflows `size_t`.
     */
    [[nodiscard]] vec<u8> to_bytes() const;

    /**
     * Decode SYMS bytes into a `Score<T>`.
     *
     * Converts through `Score<WireT>::to<T>()` when the buffer's time unit differs from `T`.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If the buffer fails format-version, structure, UTF-8, or field validation.
     * std::overflow_error
     *     If unit conversion overflows `T::unit`.
     */
    [[nodiscard]] static Score from_bytes(std::span<const u8> bytes);

    /** Return ticks per quarter note (always `>= 1`). */
    [[nodiscard]] i32 tpq() const;

    /** Return the earliest event `time` across all tracks and metadata, or `0` if empty. */
    [[nodiscard]] unit start() const;

    /**
     * Return the latest event end across all tracks and metadata, or `0` if empty.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If any note's `time + duration` leaves `T::unit` range.
     * std::invalid_argument
     *     If any note's `time` or `duration` is non-finite.
     */
    [[nodiscard]] unit end() const;

    /** Return the total number of notes across all tracks. */
    [[nodiscard]] std::size_t note_count() const;

    /** Return `tracks.size()`. */
    [[nodiscard]] std::size_t track_count() const;

    /** Return true if all score metadata lists and every track are empty. */
    [[nodiscard]] bool is_empty() const;

    /**
     * Return beat timestamps starting at `start` and stepping in `f64` quarters below `end()`,
     * derived from `time_signatures` (defaulting to 4/4) and, for `Second`, `tempos`.
     *
     * Compound meters (`numerator % 3 == 0 && numerator != 3`) step by dotted beats. Each beat is
     * converted back to `T::unit` (`Tick` rounds half away from zero; `Quarter` and `Second`
     * narrow `f64` to `f32`), so a converted timestamp can equal `end()`, either from `Tick`
     * rounding (e.g. `tpq == 1` with a `1/8` meter rounds `0.5` quarters up to `1`) or from
     * `f64`-to-`f32` narrowing in `Quarter` and `Second` (e.g. a `1/128` meter at
     * `start = 1048576.0f`). Returns empty when the score is empty or `start >= end()`.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `start` is non-finite, a time signature has a non-finite time or a zero numerator or
     *     denominator, or, when `T` is `Second`, a tempo has a non-finite time or `mspq <= 0`.
     * std::overflow_error
     *     If `start` or a computed beat time leaves `T::unit` range.
     */
    [[nodiscard]] vec<unit> beats(time_input_t<T> start = 0) const;

    /**
     * Return measure-downbeat timestamps starting at `start` and stepping below `end()`.
     *
     * Follows the same meter, tempo, rounding/narrowing (including a converted timestamp possibly
     * equaling `end()` in `Tick`, `Quarter`, or `Second`), and error rules as `beats()`.
     */
    [[nodiscard]] vec<unit> downbeats(time_input_t<T> start = 0) const;

    /** Format a one-line summary of this score (same as `summary()`). */
    [[nodiscard]] std::string to_string() const;

    /** Format a one-line summary of this score's metadata, span, and event counts. */
    [[nodiscard]] std::string summary() const;
    bool                      operator==(const Score& other) const;

    /**
     * Stably sort every track's event lists and every score metadata list in place.
     *
     * Does not reorder `tracks`; use `sort_tracks()` for track ordering.
     */
    void sort(SortOrder order = SortOrder::Ascending);

    /**
     * Shift every event's `time` across all tracks and metadata by `offset` in place, preserving
     * event order.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If `offset` or any shifted time leaves `T::unit` range. The score is unchanged.
     * std::invalid_argument
     *     If `offset` or any event time is non-finite. The score is unchanged.
     */
    void shift_time(time_input_t<T> offset);

    /**
     * Add `offset` to every note's `pitch` across all tracks in place.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If any shifted pitch leaves `[0, 127]`. The score is unchanged.
     */
    void shift_pitch(i64 offset);

    /**
     * Add `offset` to every note's `velocity` across all tracks in place.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If any shifted velocity leaves `[0, 127]`. The score is unchanged.
     */
    void shift_velocity(i64 offset);

    /**
     * Return a new score clipped to half-open `[start, end)`; leaves this score unchanged.
     *
     * Track metadata is preserved (and validated) even when `start == end`. Timeline state events
     * (`time_signatures`, `key_signatures`, `tempos`) carry the last active event at or before the
     * effective clipped span start; `markers` follow point-event `[start, end)` selection.
     *
     * Throws
     * ------
     * std::invalid_argument, std::overflow_error
     *     Under the same bounds, options, stored-field, and note rules as `Track::clip`.
     */
    [[nodiscard]] Score clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;

    /**
     * Return a new score with event times piecewise-linearly warped from `original` to `target`
     * anchors; leaves this score unchanged.
     *
     * Tracks and `markers` drop events outside `[original.front(), original.back()]`; timeline
     * state events (`time_signatures`, `key_signatures`, `tempos`) carry the active event at
     * `original.front()` to `target.front()`.
     *
     * Throws
     * ------
     * std::invalid_argument, std::overflow_error
     *     Under the same anchor, stored-field, and event rules as `Track::adjust_time`.
     */
    [[nodiscard]] Score adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;

    /**
     * Return a copy converted to time unit `To`, preserving `tpq()`; leaves this score unchanged.
     *
     * Note onset and end are mapped independently, clamping converted durations up to
     * `min_duration`. Conversions between `Second` and `Tick`/`Quarter` integrate `tempos`
     * (defaulting to 120 QPM before the first tempo); same-unit `Second`-to-`Second` skips the
     * tempo map.
     *
     * Parameters
     * ----------
     * min_duration : time_input_t<To>
     *     Minimum note duration in target unit `To` (`>= 0`, default `0`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `min_duration < 0`, any note has negative duration, a float value is non-finite, a
     *     tempo has `mspq <= 0` when converting between `Second` and `Tick`/`Quarter`, or a stored
     *     field violates its invariant (for example, a track `program` outside `[0, 127]`, such as
     *     `255`).
     * std::overflow_error
     *     If `min_duration` or any converted time/duration leaves `To::unit` range, or (when `T`
     *     is `Tick`) any note's `end()` (`time + duration`) overflows `i32` (for example, onset
     *     `INT32_MAX` with duration `1`).
     */
    template<TType To>
    [[nodiscard]] Score<To> to(time_input_t<To> min_duration = 0) const;

    /**
     * Return a `Score<Tick>` resampled to `tpq` ticks per quarter note; leaves this score
     * unchanged.
     *
     * Parameters
     * ----------
     * tpq : i64
     *     Target ticks per quarter note in `[1, INT32_MAX]`.
     * min_duration : i64
     *     Minimum note duration in target ticks (`>= 0`, default `0`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `tpq` leaves `[1, INT32_MAX]`, `min_duration < 0`, any note has negative duration, a
     *     float value is non-finite, `tempos` has `mspq <= 0` when `T` is `Second`, or a stored
     *     field violates its invariant (for example, a track `program` outside `[0, 127]`, such as
     *     `255`).
     * std::overflow_error
     *     If `min_duration` or any resampled tick/duration exceeds `i32`, or (when `T` is `Tick`)
     *     any note's `end()` (`time + duration`) overflows `i32` (for example, onset `INT32_MAX`
     *     with duration `1`).
     */
    [[nodiscard]] Score<Tick> resample(i64 tpq, i64 min_duration = 0) const;

    /**
     * Rasterize all tracks into a dense `(mode, track, pitch, time)` `ScorePianoroll`.
     *
     * All tracks share `time_dim = last_note_end + 1` across audible notes in `opts.pitch_range`,
     * or `1` when none exist.
     *
     * Throws
     * ------
     * std::invalid_argument, std::overflow_error
     *     Under the same option and note rules as `Track::pianoroll`.
     */
    [[nodiscard]] ScorePianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;

private:
    i32 tpq_ = 960;
};

/** Stream `score.to_string()` into `os`. */
template<TType T>
std::ostream& operator<<(std::ostream& os, const Score<T>& score);

extern template class Score<Tick>;
extern template class Score<Quarter>;
extern template class Score<Second>;

extern template Score<Tick>    Score<Tick>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Tick>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second>  Score<Tick>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick>    Score<Quarter>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Quarter>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second>  Score<Quarter>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick>    Score<Second>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Second>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second>  Score<Second>::to<Second>(time_input_t<Second>) const;

extern template std::ostream& operator<<(std::ostream&, const Score<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const Score<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const Score<Second>&);

}   // namespace symusic
