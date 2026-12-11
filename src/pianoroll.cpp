#include "symusic/pianoroll.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace symusic {

namespace {

std::size_t checked_volume(const std::initializer_list<std::size_t> dims) {
    // Detect any zero dimension first so shapes like (0, SIZE_MAX, 1) do not spuriously overflow.
    for (const std::size_t dim : dims) {
        if (dim == 0) { return 0; }
    }
    std::size_t volume = 1;
    for (const std::size_t dim : dims) {
        if (volume > std::numeric_limits<std::size_t>::max() / dim) {
            throw std::overflow_error("pianoroll total cell count overflows size_t");
        }
        volume *= dim;
    }
    if (volume > vec<pianoroll_t>{}.max_size()) {
        throw std::overflow_error("pianoroll total cell count exceeds vector capacity");
    }
    return volume;
}

void check_index(const char* const name, const std::size_t index, const std::size_t dim) {
    if (index >= dim) {
        throw std::out_of_range(
            std::string("pianoroll ") + name + " index " + std::to_string(index)
            + " is out of range for size " + std::to_string(dim)
        );
    }
}

void check_time_span(const std::size_t start, const std::size_t duration, const std::size_t dim) {
    // Check `duration > dim - start` rather than `start + duration > dim` to avoid unsigned wrap.
    if (start > dim || duration > dim - start) {
        throw std::out_of_range(
            "pianoroll time span [" + std::to_string(start) + ", +" + std::to_string(duration)
            + ") is out of range for size " + std::to_string(dim)
        );
    }
}

}   // namespace

TrackPianoroll::TrackPianoroll(
    const std::size_t mode_dim, const std::size_t pitch_dim, const std::size_t time_dim
) :
    mode_dim_{mode_dim}, pitch_dim_{pitch_dim}, time_dim_{time_dim},
    data_(checked_volume({mode_dim, pitch_dim, time_dim}), pianoroll_t{0}) {}

// Zero moved-from dims so bounds checks stay consistent with the emptied backing vector.
TrackPianoroll::TrackPianoroll(TrackPianoroll&& other) noexcept :
    mode_dim_{std::exchange(other.mode_dim_, 0)}, pitch_dim_{std::exchange(other.pitch_dim_, 0)},
    time_dim_{std::exchange(other.time_dim_, 0)}, data_{std::move(other.data_)} {}

TrackPianoroll& TrackPianoroll::operator=(TrackPianoroll&& other) noexcept {
    if (this != &other) {
        mode_dim_  = std::exchange(other.mode_dim_, 0);
        pitch_dim_ = std::exchange(other.pitch_dim_, 0);
        time_dim_  = std::exchange(other.time_dim_, 0);
        data_      = std::move(other.data_);
    }
    return *this;
}

pianoroll_t* TrackPianoroll::data() noexcept { return data_.data(); }

const pianoroll_t* TrackPianoroll::data() const noexcept { return data_.data(); }

std::span<pianoroll_t> TrackPianoroll::span() noexcept { return data_; }

std::span<const pianoroll_t> TrackPianoroll::span() const noexcept { return data_; }

pianoroll_t& TrackPianoroll::operator()(
    const std::size_t mode, const std::size_t pitch, const std::size_t time
) {
    check_index("mode", mode, mode_dim_);
    check_index("pitch", pitch, pitch_dim_);
    check_index("time", time, time_dim_);
    return data_[(mode * pitch_dim_ + pitch) * time_dim_ + time];
}

const pianoroll_t& TrackPianoroll::operator()(
    const std::size_t mode, const std::size_t pitch, const std::size_t time
) const {
    check_index("mode", mode, mode_dim_);
    check_index("pitch", pitch, pitch_dim_);
    check_index("time", time, time_dim_);
    return data_[(mode * pitch_dim_ + pitch) * time_dim_ + time];
}

void TrackPianoroll::set(
    const std::size_t mode,
    const std::size_t pitch,
    const std::size_t start,
    const std::size_t duration,
    const pianoroll_t value
) {
    check_index("mode", mode, mode_dim_);
    check_index("pitch", pitch, pitch_dim_);
    check_time_span(start, duration, time_dim_);
    if (duration == 0) { return; }
    std::fill_n(data_.data() + (mode * pitch_dim_ + pitch) * time_dim_ + start, duration, value);
}

void TrackPianoroll::clear() noexcept { std::fill(data_.begin(), data_.end(), pianoroll_t{0}); }

std::tuple<std::size_t, std::size_t, std::size_t> TrackPianoroll::dims() const noexcept {
    return {mode_dim_, pitch_dim_, time_dim_};
}

vec<pianoroll_t> TrackPianoroll::take() && noexcept {
    mode_dim_  = 0;
    pitch_dim_ = 0;
    time_dim_  = 0;
    return std::move(data_);
}

ScorePianoroll::ScorePianoroll(
    const std::size_t mode_dim,
    const std::size_t track_dim,
    const std::size_t pitch_dim,
    const std::size_t time_dim
) :
    mode_dim_{mode_dim}, track_dim_{track_dim}, pitch_dim_{pitch_dim}, time_dim_{time_dim},
    data_(checked_volume({mode_dim, track_dim, pitch_dim, time_dim}), pianoroll_t{0}) {}

ScorePianoroll::ScorePianoroll(ScorePianoroll&& other) noexcept :
    mode_dim_{std::exchange(other.mode_dim_, 0)}, track_dim_{std::exchange(other.track_dim_, 0)},
    pitch_dim_{std::exchange(other.pitch_dim_, 0)}, time_dim_{std::exchange(other.time_dim_, 0)},
    data_{std::move(other.data_)} {}

ScorePianoroll& ScorePianoroll::operator=(ScorePianoroll&& other) noexcept {
    if (this != &other) {
        mode_dim_  = std::exchange(other.mode_dim_, 0);
        track_dim_ = std::exchange(other.track_dim_, 0);
        pitch_dim_ = std::exchange(other.pitch_dim_, 0);
        time_dim_  = std::exchange(other.time_dim_, 0);
        data_      = std::move(other.data_);
    }
    return *this;
}

pianoroll_t* ScorePianoroll::data() noexcept { return data_.data(); }

const pianoroll_t* ScorePianoroll::data() const noexcept { return data_.data(); }

std::span<pianoroll_t> ScorePianoroll::span() noexcept { return data_; }

std::span<const pianoroll_t> ScorePianoroll::span() const noexcept { return data_; }

pianoroll_t& ScorePianoroll::operator()(
    const std::size_t mode, const std::size_t track, const std::size_t pitch, const std::size_t time
) {
    check_index("mode", mode, mode_dim_);
    check_index("track", track, track_dim_);
    check_index("pitch", pitch, pitch_dim_);
    check_index("time", time, time_dim_);
    return data_[((mode * track_dim_ + track) * pitch_dim_ + pitch) * time_dim_ + time];
}

const pianoroll_t& ScorePianoroll::operator()(
    const std::size_t mode, const std::size_t track, const std::size_t pitch, const std::size_t time
) const {
    check_index("mode", mode, mode_dim_);
    check_index("track", track, track_dim_);
    check_index("pitch", pitch, pitch_dim_);
    check_index("time", time, time_dim_);
    return data_[((mode * track_dim_ + track) * pitch_dim_ + pitch) * time_dim_ + time];
}

void ScorePianoroll::set(
    const std::size_t mode,
    const std::size_t track,
    const std::size_t pitch,
    const std::size_t start,
    const std::size_t duration,
    const pianoroll_t value
) {
    check_index("mode", mode, mode_dim_);
    check_index("track", track, track_dim_);
    check_index("pitch", pitch, pitch_dim_);
    check_time_span(start, duration, time_dim_);
    if (duration == 0) { return; }
    std::fill_n(
        data_.data() + ((mode * track_dim_ + track) * pitch_dim_ + pitch) * time_dim_ + start,
        duration,
        value
    );
}

void ScorePianoroll::clear() noexcept { std::fill(data_.begin(), data_.end(), pianoroll_t{0}); }

std::tuple<std::size_t, std::size_t, std::size_t, std::size_t>
ScorePianoroll::dims() const noexcept {
    return {mode_dim_, track_dim_, pitch_dim_, time_dim_};
}

vec<pianoroll_t> ScorePianoroll::take() && noexcept {
    mode_dim_  = 0;
    track_dim_ = 0;
    pitch_dim_ = 0;
    time_dim_  = 0;
    return std::move(data_);
}

}   // namespace symusic
