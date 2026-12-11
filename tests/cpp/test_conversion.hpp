#pragma once

#include <array>
#include <span>
#include <stdexcept>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "symusic.h"

TEST_CASE("Unit conversions, tempo maps, and resampling", "[core][conversion]") {
    using namespace symusic;

    SECTION("Each endpoint maps independently across a tempo change") {
        Score<Tick> score(480);
        score.tempos.push_back(Tempo<Tick>::from_qpm(0, 120.0));    // 0.5 s / 480 ticks
        score.tempos.push_back(Tempo<Tick>::from_qpm(480, 60.0));   // 1.0 s / 480 ticks
        score.tracks.emplace_back("piano", 0, false);
        // Note spans [240, 720): 0.25s before tempo change + 0.50s after = 0.75s total.
        score.tracks[0].notes.emplace_back(240, 480, 60, 80);

        auto sec = score.to<Second>();
        REQUIRE(sec.tracks[0].notes[0].time == Catch::Approx(0.25f));
        REQUIRE(sec.tracks[0].notes[0].duration == Catch::Approx(0.75f));

        auto back = sec.to<Tick>();
        REQUIRE(back.tracks[0].notes[0] == Note<Tick>(240, 480, 60, 80));
    }

    SECTION("Touching notes stay touching under Tick -> Quarter -> Tick and resample") {
        // Two touching notes with duration 1/3 quarter at tpq=480 -> resampled to tpq=10:
        // onset 0 -> 0, mid 160 -> round(3.333)=3, end 320 -> round(6.667)=7
        // durations: 3 - 0 = 3 and 7 - 3 = 4 (touching! 0+3 == 3, 3+4 == 7).
        Score<Tick> score(480);
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(0, 160, 60, 80);
        score.tracks[0].notes.emplace_back(160, 160, 62, 80);

        auto res = score.resample(10);
        REQUIRE(res.tpq() == 10);
        REQUIRE(res.tracks[0].notes[0] == Note<Tick>(0, 3, 60, 80));
        REQUIRE(res.tracks[0].notes[1] == Note<Tick>(3, 4, 62, 80));
    }

    SECTION("Single-step resample from Quarter avoids double rounding") {
        // Quarter time 0.33333334 at score tpq=3 vs target tpq=960:
        // Converting Quarter->Tick(3)->Tick(960) would give 320; direct resample to 960 gives 320,
        // while 0.5/3 = 0.16666667 at tpq=3 would round to 1 -> 320 if double-rounded,
        // whereas single-step resample directly at tpq=960 gives 160!
        Score<Quarter> score(3);
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(1.0 / 6.0, 1.0 / 6.0, 60, 80);

        auto direct = score.resample(960);
        REQUIRE(direct.tpq() == 960);
        REQUIRE(direct.tracks[0].notes[0].time == 160);
        REQUIRE(direct.tracks[0].notes[0].duration == 160);
    }

    SECTION("Negative times anchor at zero and carry negative-time tempo across zero") {
        Score<Tick> score(480);
        // 240 qpm starting at -480 (0.25s per 480 ticks); before -480 default is 120 qpm (0.5s).
        score.tempos.push_back(Tempo<Tick>::from_qpm(-480, 240.0));
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(-960, 480, 60, 80);   // [-0.75s, -0.25s)
        score.tracks[0].notes.emplace_back(-480, 960, 62, 80);   // [-0.25s, +0.25s)

        auto sec = score.to<Second>();
        REQUIRE(sec.tracks[0].notes[0].time == Catch::Approx(-0.75f));
        REQUIRE(sec.tracks[0].notes[0].duration == Catch::Approx(0.50f));
        REQUIRE(sec.tracks[0].notes[1].time == Catch::Approx(-0.25f));
        REQUIRE(sec.tracks[0].notes[1].duration == Catch::Approx(0.50f));

        REQUIRE(convert_time<Second>(0, score) == Catch::Approx(0.0f));
        const std::array<i32, 3> pts{-960, 0, 480};
        auto                     mapped = convert_time<Second>(std::span<const i32>(pts), score);
        REQUIRE(mapped.size() == 3);
        REQUIRE(mapped[0] == Catch::Approx(-0.75f));
        REQUIRE(mapped[1] == Catch::Approx(0.0f));
        REQUIRE(mapped[2] == Catch::Approx(0.25f));
    }

    SECTION("Multiple tempos at same timestamp use the last in list order") {
        Score<Tick> score(480);
        score.tempos.push_back(Tempo<Tick>::from_qpm(0, 60.0));
        score.tempos.push_back(Tempo<Tick>::from_qpm(0, 240.0));   // active: 0.25s / quarter
        REQUIRE(convert_time<Second>(480, score) == Catch::Approx(0.25f));
    }

    SECTION("min_duration applies in target unit and rejects negative values") {
        Score<Tick> score(480);
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(0, 10, 60, 80);

        auto same = score.to<Tick>(100);
        REQUIRE(same.tracks[0].notes[0].duration == 100);
        auto res_same = score.resample(480, 50);
        REQUIRE(res_same.tracks[0].notes[0].duration == 50);

        auto q = score.to<Quarter>(0.5);
        REQUIRE(q.tracks[0].notes[0].duration == Catch::Approx(0.5f));

        REQUIRE_THROWS_AS(score.to<Tick>(-1), std::invalid_argument);
        REQUIRE_THROWS_AS(score.to<Quarter>(-0.1), std::invalid_argument);
        REQUIRE_THROWS_AS(score.resample(480, -1), std::invalid_argument);
        REQUIRE_THROWS_AS(score.resample(0), std::invalid_argument);
    }
}

TEST_CASE("Same-unit conversion keeps short floating durations", "[core][same-unit-regression]") {
    symusic::Score<symusic::Quarter> score;
    score.tracks.emplace_back().notes.emplace_back(16777216.0, 1.0, 60, 64);
    REQUIRE(score.to<symusic::Quarter>().tracks[0].notes[0].duration == 1.0f);
    REQUIRE(score.to<symusic::Quarter>(1.5).tracks[0].notes[0].duration == 1.5f);
}
