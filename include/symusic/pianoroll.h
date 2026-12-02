#pragma once

#include <cstddef>
#include <span>
#include <tuple>

#include "symusic/mtype.h"

namespace symusic {

/** Cell value type for dense pianoroll arrays (binary 0/1 or MIDI velocity 0..127). */
using pianoroll_t = u8;

/**
 * Dense row-major `(mode, pitch, time)` pianoroll owned by a contiguous `vec<pianoroll_t>`.
 *
 * Cell `(mode, pitch, time)` lives at `(mode * pitch_dim + pitch) * time_dim + time`.
 * Moved-from instances have all dimensions reset to `0` and an empty buffer.
 */
class TrackPianoroll {
public:
    /**
     * Allocate a zero-initialized `(mode_dim, pitch_dim, time_dim)` pianoroll.
     *
     * Any zero dimension allocates an empty buffer while preserving the recorded dimensions.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If the total cell count overflows `size_t` or exceeds `vec<pianoroll_t>::max_size()`.
     */
    TrackPianoroll(std::size_t mode_dim, std::size_t pitch_dim, std::size_t time_dim);
    TrackPianoroll(const TrackPianoroll&)            = default;
    TrackPianoroll& operator=(const TrackPianoroll&) = default;
    TrackPianoroll(TrackPianoroll&& other) noexcept;
    TrackPianoroll& operator=(TrackPianoroll&& other) noexcept;
    ~TrackPianoroll() = default;

    /**
     * Return a borrowed pointer to the flat row-major buffer.
     *
     * Follows `std::vector::data()` semantics: when empty, the returned pointer may be null or
     * non-null (e.g. after copy-assigning an empty roll into a non-empty one) and must not be
     * dereferenced.
     */
    [[nodiscard]] pianoroll_t*       data() noexcept;
    [[nodiscard]] const pianoroll_t* data() const noexcept;
    /** Return a borrowed row-major view over all `mode_dim * pitch_dim * time_dim` cells. */
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;

    /**
     * Bounds-checked cell access at `(mode, pitch, time)`.
     *
     * Throws
     * ------
     * std::out_of_range
     *     If any index is `>=` its corresponding dimension.
     */
    [[nodiscard]] pianoroll_t& operator()(std::size_t mode, std::size_t pitch, std::size_t time);
    [[nodiscard]] const pianoroll_t& operator()(
        std::size_t mode, std::size_t pitch, std::size_t time
    ) const;

    /**
     * Fill the half-open time span `[start, start + duration)` at `(mode, pitch)` with `value`.
     *
     * A zero `duration` with `start <= time_dim` is a no-op.
     *
     * Throws
     * ------
     * std::out_of_range
     *     If `mode >= mode_dim`, `pitch >= pitch_dim`, `start > time_dim`, or
     *     `duration > time_dim - start`.
     */
    void set(
        std::size_t mode,
        std::size_t pitch,
        std::size_t start,
        std::size_t duration,
        pianoroll_t value
    );

    /** Zero all cells in place without changing `dims()` or reallocating. */
    void clear() noexcept;
    /** Return `(mode_dim, pitch_dim, time_dim)`. */
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t> dims() const noexcept;
    /** Move out the flat row-major buffer and reset all dimensions to `0`. */
    [[nodiscard]] vec<pianoroll_t> take() && noexcept;

private:
    std::size_t      mode_dim_  = 0;
    std::size_t      pitch_dim_ = 0;
    std::size_t      time_dim_  = 0;
    vec<pianoroll_t> data_;
};

/**
 * Dense row-major `(mode, track, pitch, time)` pianoroll owned by a contiguous `vec<pianoroll_t>`.
 *
 * Cell `(mode, track, pitch, time)` lives at
 * `((mode * track_dim + track) * pitch_dim + pitch) * time_dim + time`.
 * Moved-from instances have all dimensions reset to `0` and an empty buffer.
 */
class ScorePianoroll {
public:
    /**
     * Allocate a zero-initialized `(mode_dim, track_dim, pitch_dim, time_dim)` pianoroll.
     *
     * Any zero dimension allocates an empty buffer while preserving the recorded dimensions.
     *
     * Throws
     * ------
     * std::overflow_error
     *     If the total cell count overflows `size_t` or exceeds `vec<pianoroll_t>::max_size()`.
     */
    ScorePianoroll(
        std::size_t mode_dim, std::size_t track_dim, std::size_t pitch_dim, std::size_t time_dim
    );
    ScorePianoroll(const ScorePianoroll&)            = default;
    ScorePianoroll& operator=(const ScorePianoroll&) = default;
    ScorePianoroll(ScorePianoroll&& other) noexcept;
    ScorePianoroll& operator=(ScorePianoroll&& other) noexcept;
    ~ScorePianoroll() = default;

    /**
     * Return a borrowed pointer to the flat row-major buffer.
     *
     * Follows `std::vector::data()` semantics: when empty, the returned pointer may be null or
     * non-null (e.g. after copy-assigning an empty roll into a non-empty one) and must not be
     * dereferenced.
     */
    [[nodiscard]] pianoroll_t*       data() noexcept;
    [[nodiscard]] const pianoroll_t* data() const noexcept;
    /** Return a borrowed view over all `mode_dim * track_dim * pitch_dim * time_dim` cells. */
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;

    /**
     * Bounds-checked cell access at `(mode, track, pitch, time)`.
     *
     * Throws
     * ------
     * std::out_of_range
     *     If any index is `>=` its corresponding dimension.
     */
    [[nodiscard]] pianoroll_t& operator()(
        std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time
    );
    [[nodiscard]] const pianoroll_t& operator()(
        std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time
    ) const;

    /**
     * Fill the half-open time span `[start, start + duration)` at `(mode, track, pitch)`.
     *
     * A zero `duration` with `start <= time_dim` is a no-op.
     *
     * Throws
     * ------
     * std::out_of_range
     *     If `mode >= mode_dim`, `track >= track_dim`, `pitch >= pitch_dim`,
     *     `start > time_dim`, or `duration > time_dim - start`.
     */
    void set(
        std::size_t mode,
        std::size_t track,
        std::size_t pitch,
        std::size_t start,
        std::size_t duration,
        pianoroll_t value
    );

    /** Zero all cells in place without changing `dims()` or reallocating. */
    void clear() noexcept;
    /** Return `(mode_dim, track_dim, pitch_dim, time_dim)`. */
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t, std::size_t>
    dims() const noexcept;
    /** Move out the flat row-major buffer and reset all dimensions to `0`. */
    [[nodiscard]] vec<pianoroll_t> take() && noexcept;

private:
    std::size_t      mode_dim_  = 0;
    std::size_t      track_dim_ = 0;
    std::size_t      pitch_dim_ = 0;
    std::size_t      time_dim_  = 0;
    vec<pianoroll_t> data_;
};

}   // namespace symusic
