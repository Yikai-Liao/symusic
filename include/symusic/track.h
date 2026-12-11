#pragma once

#include <concepts>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>

#include "symusic/event.h"
#include "symusic/pianoroll.h"

namespace symusic {

/**
 * Single instrument or drum track holding timed musical events.
 *
 * Notes
 * -----
 * Sustain pedals are not stored separately; derive them from CC64 `controls` via `pedals()`.
 */
template<TType T = Tick>
struct Track {
    using ttype = T;
    using unit  = typename T::unit;

    std::string           name;
    u8                    program = 0;   // General MIDI program in [0, 127]
    bool                  is_drum = false;
    std::optional<u8>     channel = std::nullopt;   // Explicit MIDI channel in [0, 15], or nullopt
    vec<Note<T>>          notes;
    vec<ControlChange<T>> controls;
    vec<PitchBend<T>>     pitch_bends;
    vec<TextEvent<T>>     lyrics;

    Track() = default;

    /**
     * Construct an empty track with validated General MIDI `program` (`[0, 127]`).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `program` leaves `[0, 127]`.
     */
    explicit Track(
        std::string        name,
        i64                program = 0,
        bool               is_drum = false,
        std::optional<i64> channel = std::nullopt
    );

    /**
     * Construct a track with validated `program` (`[0, 127]`) and moved event vectors.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `program` leaves `[0, 127]`.
     */
    Track(
        std::string           name,
        i64                   program,
        bool                  is_drum,
        vec<Note<T>>          notes,
        vec<ControlChange<T>> controls,
        vec<PitchBend<T>>     pitch_bends,
        vec<TextEvent<T>>     lyrics,
        std::optional<i64>    channel = std::nullopt
    );

    /** Return the earliest event `time` across all event lists, or `0` if empty. */
    [[nodiscard]] unit start() const;

    /**
     * Return the latest event end (`note.end()` for notes, `time` for point events), or `0` if
     * empty.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If any note's `time + duration` leaves `T::unit` range.
     * std::invalid_argument
     *     If any note's `time` or `duration` is non-finite.
     */
    [[nodiscard]] unit end() const;

    /** Return true if all event lists (`notes`, `controls`, `pitch_bends`, `lyrics`) are empty. */
    [[nodiscard]] bool is_empty() const;

    /**
     * Derive closed sustain-pedal intervals from CC64 events in `controls`.
     *
     * Presses start on `value >= 64` and close on `value < 64`; unclosed presses are ignored, and
     * same-time CC64 events preserve list order.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If any CC64 event has a non-finite `time`.
     * std::overflow_error
     *     If a derived pedal duration leaves `T::unit` range.
     */
    [[nodiscard]] vec<Pedal<T>> pedals() const;

    /** Format a one-line summary of this track (same as `summary()`). */
    [[nodiscard]] std::string to_string() const;

    /** Format a one-line summary of this track's metadata and event counts. */
    [[nodiscard]] std::string summary() const;
    bool                      operator==(const Track& other) const;

    /**
     * Stably sort every event list in place.
     *
     * Notes sort by `(time, duration, pitch, velocity)`; all other events sort by `time`.
     */
    void sort(SortOrder order = SortOrder::Ascending);

    /**
     * Shift every event's `time` by `offset` in place, preserving event order.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If `offset` or any shifted time leaves `T::unit` range. The track is unchanged.
     * std::invalid_argument
     *     If `offset` or any event time is non-finite. The track is unchanged.
     */
    void shift_time(time_input_t<T> offset);

    /**
     * Add `offset` to every note's `pitch` in place.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If any shifted pitch leaves `[0, 127]`. The track is unchanged.
     */
    void shift_pitch(i64 offset);

    /**
     * Add `offset` to every note's `velocity` in place.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If any shifted velocity leaves `[0, 127]`. The track is unchanged.
     */
    void shift_velocity(i64 offset);

    /**
     * Return a new track clipped to half-open `[start, end)`; leaves this track unchanged.
     *
     * Point events (`controls`, `pitch_bends`, `lyrics`) and zero-duration notes are kept iff
     * `time` lies in `[start, end)`. Positive-duration notes straddling the boundaries follow
     * `opts.head` and `opts.tail`. Track metadata and stored event invariants are validated even
     * when `start == end` (which returns an empty track with copied metadata).
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `start > end`, `start` or `end` is non-finite, `opts` contains an invalid `ClipMode`,
     *     a stored field violates its invariant (for example, `program` outside `[0, 127]`), or
     *     any event has negative duration or non-finite `time`/`duration`.
     * std::overflow_error
     *     If `start`, `end`, or a cut note's time/duration leaves `T::unit` range.
     */
    [[nodiscard]] Track clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;

    /**
     * Return a new track with event times piecewise-linearly warped from `original` to `target`
     * anchors; leaves this track unchanged.
     *
     * Events outside `[original.front(), original.back()]` (including notes whose end exceeds
     * `original.back()`) are dropped.
     *
     * Parameters
     * ----------
     * original, target : std::span<const unit>
     *     Equal-length (`>= 2`), finite, strictly increasing anchor sequences.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If anchors are invalid, any note has negative duration, a float value is non-finite, or
     *     a stored field violates its invariant (for example, `program` outside `[0, 127]`, such as
     *     `255`).
     * std::overflow_error
     *     If a warped time or duration leaves `T::unit` range.
     */
    [[nodiscard]] Track adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;

    /**
     * Rasterize `notes` into a dense `(mode, pitch, time)` `TrackPianoroll`.
     *
     * `time_dim` is `last_note_end + 1` across audible (`velocity > 0`) notes in
     * `opts.pitch_range`, or `1` when none exist.
     *
     * Throws
     * ------
     * std::invalid_argument
     *     If `opts` is invalid, or any note (even silent or out of pitch range) has negative
     *     `time`, `duration`, or `velocity`.
     * std::overflow_error
     *     If an audible note's `end()` overflows `i32` or equals `INT32_MAX`.
     */
    [[nodiscard]] TrackPianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;
};

/** Stream `track.to_string()` into `os`. */
template<TType T>
std::ostream& operator<<(std::ostream& os, const Track<T>& track);

extern template struct Track<Tick>;
extern template struct Track<Quarter>;
extern template struct Track<Second>;

extern template std::ostream& operator<<(std::ostream&, const Track<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const Track<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const Track<Second>&);

}   // namespace symusic
