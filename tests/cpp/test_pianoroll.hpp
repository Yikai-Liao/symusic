#pragma once

#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "symusic.h"

TEST_CASE("TrackPianoroll and ScorePianoroll value semantics and bounds", "[core][pianoroll]") {
    using namespace symusic;

    SECTION("Direct construction, copy, zeroing move, take, clear, and bounds checks") {
        TrackPianoroll roll(2, 4, 8);
        REQUIRE(roll.dims() == std::make_tuple(2UL, 4UL, 8UL));
        REQUIRE(roll.span().size() == 64);

        roll.set(1, 2, 3, 4, 99);
        REQUIRE(roll(1, 2, 3) == 99);
        REQUIRE(roll(1, 2, 6) == 99);
        REQUIRE(roll(1, 2, 7) == 0);

        // Copyable value type
        TrackPianoroll copy = roll;
        REQUIRE(copy(1, 2, 3) == 99);
        copy.clear();
        REQUIRE(copy(1, 2, 3) == 0);
        REQUIRE(roll(1, 2, 3) == 99);

        // Bounds checks throw std::out_of_range
        REQUIRE_THROWS_AS(roll(2, 0, 0), std::out_of_range);
        REQUIRE_THROWS_AS(roll(0, 4, 0), std::out_of_range);
        REQUIRE_THROWS_AS(roll(0, 0, 8), std::out_of_range);
        REQUIRE_THROWS_AS(roll.set(0, 0, 5, 4, 1), std::out_of_range);

        // Move zeroes source dims and empties span
        TrackPianoroll moved = std::move(roll);
        REQUIRE(roll.dims() == std::make_tuple(0UL, 0UL, 0UL));
        REQUIRE(roll.span().empty());
        REQUIRE(moved(1, 2, 3) == 99);

        // Self-move-assign is safe
        auto* self_ptr = &moved;
        moved          = std::move(*self_ptr);
        REQUIRE(moved(1, 2, 3) == 99);

        // take() && noexcept moves vec out in O(1) and zeroes dims
        vec<pianoroll_t> raw = std::move(moved).take();
        REQUIRE(raw.size() == 64);
        REQUIRE(moved.dims() == std::make_tuple(0UL, 0UL, 0UL));
        REQUIRE(moved.span().empty());

        // Volume overflow throws std::overflow_error, while any 0 dimension gives volume 0 cleanly.
        const std::size_t huge = std::numeric_limits<std::size_t>::max() / 2 + 1;
        REQUIRE_THROWS_AS(TrackPianoroll(2, 2, huge), std::overflow_error);
        REQUIRE_THROWS_AS(ScorePianoroll(2, 2, 2, huge), std::overflow_error);
        TrackPianoroll zero_vol(std::numeric_limits<std::size_t>::max(), 2, 0);
        REQUIRE(zero_vol.span().empty());
    }

    SECTION("Track::pianoroll modes, zero-duration, velocity-0, overlap, and horizon") {
        Track<Tick> track("p", 0, false);
        track.notes.emplace_back(2, 3, 60, 80);    // onset=2, frame=[2,5), offset=5
        track.notes.emplace_back(2, 3, 60, 100);   // later note wins on overlap
        track.notes.emplace_back(4, 0, 62, 70);    // zero-duration: onset=4, offset=4, no frame
        track.notes.emplace_back(1, 50, 64, 0);    // velocity-0 skipped, does not extend horizon!
        track.notes.emplace_back(1, 50, 70, 90);   // outside pitch_range [60, 65), does not extend!
        track.lyrics.emplace_back(1000, "late");   // non-note event does not inflate horizon!

        auto roll = track.pianoroll({
            .modes           = {PianorollMode::Onset, PianorollMode::Frame, PianorollMode::Offset},
            .pitch_range     = {60, 65},
            .encode_velocity = true,
        });
        // last_note_end == 5 => time_dim == 6
        REQUIRE(roll.dims() == std::make_tuple(3UL, 5UL, 6UL));
        REQUIRE(roll(0, 0, 2) == 100);   // Onset at t=2 (later note won)
        REQUIRE(roll(1, 0, 2) == 100);   // Frame [2, 5)
        REQUIRE(roll(1, 0, 4) == 100);
        REQUIRE(roll(1, 0, 5) == 0);
        REQUIRE(roll(2, 0, 5) == 100);   // Offset at t=5

        // Zero-duration note at pitch 62 (idx 2), t=4
        REQUIRE(roll(0, 2, 4) == 70);
        REQUIRE(roll(1, 2, 4) == 0);
        REQUIRE(roll(2, 2, 4) == 70);

        // Velocity-0 note at pitch 64 (idx 4) skipped
        for (std::size_t t = 0; t < 6; ++t) { REQUIRE(roll(1, 4, t) == 0); }
    }

    SECTION("Validation runs across ALL notes, empty roll has 1 cell, INT32_MAX throws overflow") {
        Track<Tick> empty("empty", 0, false);
        auto        eroll = empty.pianoroll();
        REQUIRE(eroll.dims() == std::make_tuple(2UL, 128UL, 1UL));
        REQUIRE(eroll(0, 60, 0) == 0);

        // Invalid pitch ranges
        REQUIRE_THROWS_AS(empty.pianoroll({.pitch_range = {60, 60}}), std::invalid_argument);
        REQUIRE_THROWS_AS(empty.pianoroll({.pitch_range = {70, 60}}), std::invalid_argument);
        REQUIRE_THROWS_AS(empty.pianoroll({.pitch_range = {0, 129}}), std::invalid_argument);

        // Negative time even on velocity-0 or out-of-range note raises invalid_argument.
        Track<Tick> neg("neg", 0, false);
        neg.notes.emplace_back(-1, 5, 10, 0);
        REQUIRE_THROWS_AS(neg.pianoroll({.pitch_range = {60, 72}}), std::invalid_argument);

        // last_note_end == INT32_MAX raises overflow_error.
        Track<Tick> max_t("max", 0, false);
        max_t.notes.emplace_back(std::numeric_limits<i32>::max(), 0, 60, 64);
        REQUIRE_THROWS_AS(max_t.pianoroll(), std::overflow_error);

        // ScorePianoroll axes (mode, track, pitch, time)
        Score<Tick> score(480);
        score.tracks.emplace_back("t0", 0, false);
        score.tracks[0].notes.emplace_back(0, 4, 60, 64);
        score.tracks.emplace_back("t1", 1, false);
        score.tracks[1].notes.emplace_back(2, 4, 62, 80);
        score.markers.emplace_back(9999, "late marker");

        auto sroll = score.pianoroll({
            .modes           = {PianorollMode::Frame},
            .pitch_range     = {60, 64},
            .encode_velocity = false,
        });
        REQUIRE(sroll.dims() == std::make_tuple(1UL, 2UL, 4UL, 7UL));
        REQUIRE(sroll(0, 0, 0, 3) == 1);
        REQUIRE(sroll(0, 0, 0, 4) == 0);
        REQUIRE(sroll(0, 1, 2, 5) == 1);
        REQUIRE(sroll(0, 1, 2, 6) == 0);
    }
}

TEST_CASE("Skipped notes cannot overflow the pianoroll horizon", "[core][horizon-regression]") {
    using namespace symusic;
    Track<Tick> track;
    track.notes.emplace_back(std::numeric_limits<i32>::max(), 1, 60, 0);
    track.notes.emplace_back(std::numeric_limits<i32>::max(), 1, 20, 64);
    REQUIRE(std::get<2>(track.pianoroll({.pitch_range = {60, 61}}).dims()) == 1);
}

TEST_CASE("Pianoroll reports vector-capacity overflow", "[core][volume-regression]") {
    using namespace symusic;
    const auto huge = std::numeric_limits<std::size_t>::max();
    REQUIRE_THROWS_AS(TrackPianoroll(1, 1, huge), std::overflow_error);
    REQUIRE_THROWS_AS(ScorePianoroll(1, 1, 1, huge), std::overflow_error);
}
