#pragma once

#include <cmath>
#include <limits>
#include <span>
#include <stdexcept>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "symusic.h"

TEST_CASE("Tick and float boundary / overflow handling", "[core][checked_time]") {
    using namespace symusic;
    constexpr i32 kMax  = std::numeric_limits<i32>::max();
    constexpr i32 kMin  = std::numeric_limits<i32>::min();
    constexpr f64 kNan  = std::numeric_limits<f64>::quiet_NaN();
    constexpr f64 kInf  = std::numeric_limits<f64>::infinity();
    constexpr f32 kInff = std::numeric_limits<f32>::infinity();

    SECTION("end() of events with duration checks tick and float overflow") {
        REQUIRE(Note<Tick>(kMax - 5, 5, 60, 80).end() == kMax);
        REQUIRE_THROWS_AS(Note<Tick>(kMax - 5, 6, 60, 80).end(), std::overflow_error);
        REQUIRE_THROWS_AS(Pedal<Tick>(kMax, 1).end(), std::overflow_error);

        // Float end() checks finiteness and finite f32 overflow.
        REQUIRE_THROWS_AS(Note<Quarter>(3.0e38, 3.0e38, 60, 80).end(), std::overflow_error);
        REQUIRE_THROWS_AS(Pedal<Second>(3.0e38, 3.0e38).end(), std::overflow_error);
        Note<Quarter> nan_note(0.0, 1.0, 60, 80);
        nan_note.time = std::numeric_limits<f32>::quiet_NaN();
        REQUIRE_THROWS_AS(nan_note.end(), std::invalid_argument);

        // Track and Score end() propagate overflow.
        Track<Tick> track("t", 0, false);
        track.notes.emplace_back(kMax, 1, 60, 80);
        REQUIRE_THROWS_AS(track.end(), std::overflow_error);

        Score<Tick> score(480);
        score.tracks.push_back(track);
        REQUIRE_THROWS_AS(score.end(), std::overflow_error);
    }

    SECTION("Transactional shift_time, shift_pitch, shift_velocity rollback on failure") {
        Track<Tick> track("t", 0, false);
        track.notes.emplace_back(10, 20, 60, 80);
        track.notes.emplace_back(kMax, 10, 64, 90);
        track.controls.emplace_back(15, 64, 127);

        REQUIRE_THROWS_AS(track.shift_time(1), std::overflow_error);
        // First note and control must remain completely unchanged.
        REQUIRE(track.notes[0].time == 10);
        REQUIRE(track.notes[1].time == kMax);
        REQUIRE(track.controls[0].time == 15);

        REQUIRE_THROWS_AS(track.shift_pitch(70), std::invalid_argument);
        REQUIRE(track.notes[0].pitch == 60);
        REQUIRE(track.notes[1].pitch == 64);

        REQUIRE_THROWS_AS(track.shift_velocity(50), std::invalid_argument);
        REQUIRE(track.notes[0].velocity == 80);
        REQUIRE(track.notes[1].velocity == 90);

        Score<Tick> score(480);
        score.tracks.push_back(track);
        score.tempos.push_back(Tempo<Tick>::from_mspq(0, 500000));
        REQUIRE_THROWS_AS(score.shift_time(1), std::overflow_error);
        REQUIRE(score.tracks[0].notes[0].time == 10);
        REQUIRE(score.tempos[0].time == 0);
    }

    SECTION("Non-finite float time shifts are rejected even on empty tracks/scores") {
        Track<Quarter> empty_track("t", 0, false);
        Score<Second>  empty_score(480);
        REQUIRE_THROWS_AS(empty_track.shift_time(kNan), std::invalid_argument);
        REQUIRE_THROWS_AS(empty_track.shift_time(kInf), std::invalid_argument);
        REQUIRE_THROWS_AS(empty_score.shift_time(-kInf), std::invalid_argument);
        REQUIRE_THROWS_AS(empty_score.shift_time(1e40), std::overflow_error);

        Track<Quarter> near_max("t", 0, false);
        near_max.notes.emplace_back(3.0e38, 1.0, 60, 80);
        REQUIRE_THROWS_AS(near_max.shift_time(3.0e38), std::overflow_error);
        REQUIRE(near_max.notes[0].time == Catch::Approx(3.0e38f));
    }

    SECTION("qpm_to_mspq range and error classes") {
        REQUIRE(Tempo<Tick>::qpm_to_mspq(120.0) == 500000);
        REQUIRE(Tempo<Tick>::qpm_to_mspq(60000000.0) == 1);
        for (const f64 qpm : {0.0, -1.0, -kInf, kInf, kNan, 1.0e300, 1.0e9}) {
            REQUIRE_THROWS_AS(Tempo<Tick>::qpm_to_mspq(qpm), std::invalid_argument);
        }
        for (const f64 qpm : {1.0e-3, 1.0e-300, 5.0e-324}) {
            REQUIRE_THROWS_AS(Tempo<Tick>::qpm_to_mspq(qpm), std::overflow_error);
        }
        auto tempo = Tempo<Second>::from_mspq(0.0, 500000);
        REQUIRE_THROWS_AS(tempo.set_qpm(kNan), std::invalid_argument);
        REQUIRE(tempo.mspq == 500000);
    }

    SECTION("clip with extreme tick values compares in i64 without overflow") {
        Track<Tick> track("t", 0, false);
        track.notes.emplace_back(kMax - 5, 100, 60, 80);
        track.notes.emplace_back(kMax - 5, 5, 62, 80);
        track.notes.emplace_back(0, 10, 64, 80);

        auto dropped = track.clip(0, kMax, {.tail = ClipMode::Drop});
        REQUIRE(dropped.notes.size() == 2);
        REQUIRE(dropped.notes[0].time == kMax - 5);
        REQUIRE(dropped.notes[0].duration == 5);

        auto cut = track.clip(0, kMax, {.tail = ClipMode::Cut});
        REQUIRE(cut.notes.size() == 3);
        REQUIRE(cut.notes[0].duration == 5);

        Track<Tick> neg("t", 0, false);
        neg.notes.emplace_back(kMin + 10, 100, 60, 80);
        auto cut_head = neg.clip(kMin + 20, kMax, {.head = ClipMode::Cut, .tail = ClipMode::Drop});
        REQUIRE(cut_head.notes.size() == 1);
        REQUIRE(cut_head.notes[0].time == kMin + 20);
        REQUIRE(cut_head.notes[0].duration == 90);
    }

    SECTION("Conversion and resample reject overflowing float/tick endpoints") {
        Score<Tick> tick_score(480);
        tick_score.tracks.emplace_back("t", 0, false);
        tick_score.tracks[0].notes.emplace_back(kMax, 1, 60, 80);
        REQUIRE_THROWS_AS(tick_score.to<Second>(), std::overflow_error);

        Score<Quarter> q_score(480);
        q_score.tracks.emplace_back("t", 0, false);
        q_score.tracks[0].notes.emplace_back(1.0, 1.0, 60, 80);
        for (const f32 overflow_val : {1.0e10f, -1.0e10f}) {
            q_score.tracks[0].notes[0].time = overflow_val;
            REQUIRE_THROWS_AS(q_score.to<Tick>(), std::overflow_error);
        }
        for (const f32 non_finite : {kInff, -kInff, std::numeric_limits<f32>::quiet_NaN()}) {
            q_score.tracks[0].notes[0].time = non_finite;
            REQUIRE_THROWS_AS(q_score.to<Tick>(), std::invalid_argument);
        }

        Score<Tick> big_resample(480);
        big_resample.tracks.emplace_back("t", 0, false);
        big_resample.tracks[0].notes.emplace_back(1000000, 480, 60, 80);
        REQUIRE_THROWS_AS(big_resample.resample(kMax), std::overflow_error);
        big_resample.tracks[0].notes[0].time = -1000000;
        REQUIRE_THROWS_AS(big_resample.resample(kMax), std::overflow_error);
    }
}

TEST_CASE(
    "Wide floating duration checks its sign before narrowing", "[core][duration-regression]"
) {
    REQUIRE_THROWS_AS(symusic::Note<symusic::Second>(0, -1e-50, 60, 64), std::invalid_argument);
}
