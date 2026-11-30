#pragma once

#include <cstddef>
#include <span>
#include <tuple>

#include "symusic/mtype.h"

namespace symusic {

using pianoroll_t = u8;

// Dense row-major (mode, pitch, time) array backed by vec<pianoroll_t>.
class TrackPianoroll {
public:
    TrackPianoroll(std::size_t mode_dim, std::size_t pitch_dim, std::size_t time_dim);
    TrackPianoroll(const TrackPianoroll&)            = default;
    TrackPianoroll& operator=(const TrackPianoroll&) = default;
    TrackPianoroll(TrackPianoroll&& other) noexcept;
    TrackPianoroll& operator=(TrackPianoroll&& other) noexcept;
    ~TrackPianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t& operator()(std::size_t mode, std::size_t pitch, std::size_t time);
    [[nodiscard]] const pianoroll_t& operator()(
        std::size_t mode, std::size_t pitch, std::size_t time
    ) const;
    void set(
        std::size_t mode,
        std::size_t pitch,
        std::size_t start,
        std::size_t duration,
        pianoroll_t value
    );
    void                                                            clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t>                                  take() && noexcept;

private:
    std::size_t      mode_dim_  = 0;
    std::size_t      pitch_dim_ = 0;
    std::size_t      time_dim_  = 0;
    vec<pianoroll_t> data_;
};

// Dense row-major (mode, track, pitch, time) array backed by vec<pianoroll_t>.
class ScorePianoroll {
public:
    ScorePianoroll(
        std::size_t mode_dim, std::size_t track_dim, std::size_t pitch_dim, std::size_t time_dim
    );
    ScorePianoroll(const ScorePianoroll&)            = default;
    ScorePianoroll& operator=(const ScorePianoroll&) = default;
    ScorePianoroll(ScorePianoroll&& other) noexcept;
    ScorePianoroll& operator=(ScorePianoroll&& other) noexcept;
    ~ScorePianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t&                 operator()(
        std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time
    );
    [[nodiscard]] const pianoroll_t& operator()(
        std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time
    ) const;
    void set(
        std::size_t mode,
        std::size_t track,
        std::size_t pitch,
        std::size_t start,
        std::size_t duration,
        pianoroll_t value
    );
    void clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t, std::size_t>
                                   dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t> take() && noexcept;

private:
    std::size_t      mode_dim_  = 0;
    std::size_t      track_dim_ = 0;
    std::size_t      pitch_dim_ = 0;
    std::size_t      time_dim_  = 0;
    vec<pianoroll_t> data_;
};

}   // namespace symusic
