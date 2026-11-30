#pragma once

#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "symusic.h"

TEST_CASE("Event to_string and operator<< formatting", "[core][repr]") {
    using namespace symusic;

    SECTION("Tick events") {
        Note<Tick> n(100, 200, 60, 90);
        REQUIRE(
            n.to_string() == "Note(time=100, duration=200, pitch=60, velocity=90, ttype='Tick')"
        );
        std::ostringstream oss;
        oss << n;
        REQUIRE(oss.str() == n.to_string());

        Pedal<Tick> p(50, 150);
        REQUIRE(p.to_string() == "Pedal(time=50, duration=150, ttype='Tick')");

        ControlChange<Tick> cc(75, 64, 127);
        REQUIRE(cc.to_string() == "ControlChange(time=75, number=64, value=127, ttype='Tick')");

        TimeSignature<Tick> ts(200, 3, 4);
        REQUIRE(
            ts.to_string() == "TimeSignature(time=200, numerator=3, denominator=4, ttype='Tick')"
        );

        KeySignature<Tick> ks(300, -1, true);
        REQUIRE(ks.to_string() == "KeySignature(time=300, fifths=-1, minor=true, ttype='Tick')");

        auto tempo = Tempo<Tick>::from_mspq(150, 500000);
        REQUIRE(tempo.to_string() == "Tempo(time=150, qpm=120, mspq=500000, ttype='Tick')");

        PitchBend<Tick> pb(400, -2000);
        REQUIRE(pb.to_string() == "PitchBend(time=400, value=-2000, ttype='Tick')");

        TextEvent<Tick> txt(500, "Chorus");
        REQUIRE(txt.to_string() == "TextEvent(time=500, text='Chorus', ttype='Tick')");
    }

    SECTION("Quarter and Second float formatting") {
        Note<Quarter> nq(0.5, 1.25, 62, 80);
        REQUIRE(
            nq.to_string()
            == "Note(time=0.50, duration=1.25, pitch=62, velocity=80, ttype='Quarter')"
        );

        Pedal<Second> ps(1.5, 0.75);
        REQUIRE(ps.to_string() == "Pedal(time=1.50, duration=0.75, ttype='Second')");

        auto ts = Tempo<Second>::from_mspq(2.25, 500000);
        REQUIRE(ts.to_string() == "Tempo(time=2.25, qpm=120, mspq=500000, ttype='Second')");
    }

    SECTION("Track and Score summary, to_string, and operator<<") {
        Track<Tick> track("Piano", 0, false);
        track.notes.emplace_back(0, 480, 60, 100);
        track.notes.emplace_back(480, 480, 62, 90);

        const std::string expected_track
            = "Track(ttype=Tick, program=0, is_drum=false, name=Piano, notes=2, lyrics=0)";
        REQUIRE(track.summary() == expected_track);
        REQUIRE(track.to_string() == expected_track);
        std::ostringstream oss_t;
        oss_t << track;
        REQUIRE(oss_t.str() == expected_track);

        Score<Tick> score(480);
        score.tracks.push_back(track);
        score.time_signatures.emplace_back(0, 4, 4);
        score.key_signatures.emplace_back(0, 0, false);

        const std::string expected_score
            = "Score(ttype=Tick, tpq=480, begin=0, end=960, tracks=1, notes=2, time_sig=1, "
              "key_sig=1, markers=0)";
        REQUIRE(score.summary() == expected_score);
        REQUIRE(score.to_string() == expected_score);
        std::ostringstream oss_s;
        oss_s << score;
        REQUIRE(oss_s.str() == expected_score);
    }
}
