#pragma once

#include <array>
#include <limits>
#include <span>
#include <stdexcept>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "symusic.h"

TEST_CASE("Track and Score bounds, emptiness, and derived pedals", "[core][track][score]") {
    using namespace symusic;

    SECTION("Score defaults to tpq 960 and validates tpq >= 1") {
        Score<> def;
        REQUIRE(def.tpq() == 960);
        REQUIRE(def.is_empty());
        REQUIRE(def.start() == 0);
        REQUIRE(def.end() == 0);
        REQUIRE(def.note_count() == 0);
        REQUIRE(def.track_count() == 0);

        REQUIRE_THROWS_AS(Score<Tick>(0), std::invalid_argument);
        REQUIRE_THROWS_AS(Score<Tick>(-480), std::invalid_argument);
        REQUIRE_THROWS_AS(Score<Tick>(3000000000LL), std::invalid_argument);
        REQUIRE_THROWS_AS(Track<Tick>("bad", 128, false), std::invalid_argument);
        REQUIRE_THROWS_AS(Track<Tick>("bad", -1, false), std::invalid_argument);
    }

    SECTION("Empty tracks do not affect is_empty, start, or end") {
        Score<Tick> score(480);
        score.tracks.emplace_back("empty", 0, false);
        REQUIRE(score.track_count() == 1);
        REQUIRE(score.is_empty());
        REQUIRE(score.start() == 0);
        REQUIRE(score.end() == 0);

        score.tracks.emplace_back("melody", 1, false);
        score.tracks[1].notes.emplace_back(500, 100, 60, 80);
        REQUIRE_FALSE(score.is_empty());
        REQUIRE(score.start() == 500);
        REQUIRE(score.end() == 600);
        REQUIRE(score.note_count() == 1);
    }

    SECTION("Negative float timestamps compute true end() instead of f32::min()") {
        Track<Second> track("neg", 0, false);
        track.notes.emplace_back(-2.5, 0.5, 60, 80);
        REQUIRE(track.start() == Catch::Approx(-2.5f));
        REQUIRE(track.end() == Catch::Approx(-2.0f));

        Score<Quarter> score(480);
        score.markers.emplace_back(-3.25, "intro");
        REQUIRE(score.start() == Catch::Approx(-3.25f));
        REQUIRE(score.end() == Catch::Approx(-3.25f));
    }

    SECTION("Derived pedals() from CC64 preserves same-time release/press order") {
        Track<Tick> track("piano", 0, false);
        // Unsorted controls + same-time release (0) followed by press (127) at tick 100.
        track.controls.emplace_back(200, 64, 0);
        track.controls.emplace_back(0, 64, 127);
        track.controls.emplace_back(50, 7, 100);     // non-CC64 ignored
        track.controls.emplace_back(100, 64, 0);     // close first pedal [0, 100)
        track.controls.emplace_back(100, 64, 127);   // open second pedal [100, 200)
        track.controls.emplace_back(300, 64, 127);   // unclosed pedal ignored

        auto pedals = track.pedals();
        REQUIRE(pedals.size() == 2);
        REQUIRE(pedals[0] == Pedal<Tick>(0, 100));
        REQUIRE(pedals[1] == Pedal<Tick>(100, 100));

        // Track::sort keeps same-time CC64 order (ControlChange sorts stably by time alone).
        track.sort();
        REQUIRE(track.pedals() == pedals);
        REQUIRE(is_sorted(std::span<const ControlChange<Tick>>(track.controls)));

        // Non-finite CC64 timestamp in float tracks throws instead of UB in stable_sort.
        Track<Quarter> bad_cc("bad", 0, false);
        bad_cc.controls.emplace_back(0.0, 64, 127);
        bad_cc.controls[0].time = std::numeric_limits<f32>::quiet_NaN();
        REQUIRE_THROWS_AS(bad_cc.pedals(), std::invalid_argument);
    }
}

TEST_CASE("Stable sorting and free sort helpers", "[core][ops]") {
    using namespace symusic;

    SECTION("ControlChange sorts stably by time alone") {
        vec<ControlChange<Tick>> ccs = {
            ControlChange<Tick>(100, 101, 0),
            ControlChange<Tick>(100, 100, 0),
            ControlChange<Tick>(100, 6, 12),
            ControlChange<Tick>(0, 64, 127),
            ControlChange<Tick>(0, 64, 0),
        };
        REQUIRE_FALSE(is_sorted(std::span<const ControlChange<Tick>>(ccs)));

        sort_events(ccs, SortOrder::Ascending);
        REQUIRE(is_sorted(std::span<const ControlChange<Tick>>(ccs), SortOrder::Ascending));
        REQUIRE(ccs[0] == ControlChange<Tick>(0, 64, 127));
        REQUIRE(ccs[1] == ControlChange<Tick>(0, 64, 0));
        REQUIRE(ccs[2] == ControlChange<Tick>(100, 101, 0));
        REQUIRE(ccs[3] == ControlChange<Tick>(100, 100, 0));
        REQUIRE(ccs[4] == ControlChange<Tick>(100, 6, 12));

        // Descending reverses time comparison and preserves original order of equal keys.
        sort_events(ccs, SortOrder::Descending);
        REQUIRE(is_sorted(std::span<const ControlChange<Tick>>(ccs), SortOrder::Descending));
        REQUIRE(ccs[0] == ControlChange<Tick>(100, 101, 0));
        REQUIRE(ccs[1] == ControlChange<Tick>(100, 100, 0));
        REQUIRE(ccs[2] == ControlChange<Tick>(100, 6, 12));
        REQUIRE(ccs[3] == ControlChange<Tick>(0, 64, 127));
        REQUIRE(ccs[4] == ControlChange<Tick>(0, 64, 0));
    }

    SECTION("Note sorts by (time, duration, pitch, velocity)") {
        vec<Note<Tick>> notes = {
            Note<Tick>(100, 50, 60, 90),
            Note<Tick>(100, 50, 60, 70),
            Note<Tick>(100, 40, 64, 80),
            Note<Tick>(50, 100, 70, 80),
        };
        sort_events(notes);
        REQUIRE(notes[0] == Note<Tick>(50, 100, 70, 80));
        REQUIRE(notes[1] == Note<Tick>(100, 40, 64, 80));
        REQUIRE(notes[2] == Note<Tick>(100, 50, 60, 70));
        REQUIRE(notes[3] == Note<Tick>(100, 50, 60, 90));
    }

    SECTION("sort_tracks sorts by (is_drum, program, name, note_count)") {
        vec<Track<Tick>> tracks;
        tracks.emplace_back("Drums", 0, true);
        tracks.emplace_back("PianoB", 0, false);
        tracks.emplace_back("PianoA", 0, false);
        tracks.emplace_back("Strings", 48, false);

        sort_tracks(tracks);
        REQUIRE(tracks[0].name == "PianoA");
        REQUIRE(tracks[1].name == "PianoB");
        REQUIRE(tracks[2].name == "Strings");
        REQUIRE(tracks[3].name == "Drums");
    }
}

TEST_CASE("ClipOptions half-open window and state preservation", "[core][clip]") {
    using namespace symusic;

    SECTION("All head/tail ClipMode combinations and boundary touching notes") {
        Track<Tick> track("piano", 0, false);
        track.notes.emplace_back(0, 100, 50, 80);     // touches start (ends at 100) -> dropped
        track.notes.emplace_back(50, 100, 52, 80);    // head only [50, 150)
        track.notes.emplace_back(120, 30, 54, 80);    // wholly inside [120, 150)
        track.notes.emplace_back(150, 100, 56, 80);   // tail only [150, 250)
        track.notes.emplace_back(50, 250, 58, 80);    // both head and tail [50, 300)
        track.notes.emplace_back(200, 50, 60, 80);    // touches end (starts at 200) -> dropped
        track.notes.emplace_back(100, 0, 62, 80);     // zero-dur at start -> kept
        track.notes.emplace_back(200, 0, 64, 80);     // zero-dur at end -> dropped

        // Default: head=Drop, tail=Keep
        auto def = track.clip(100, 200);
        REQUIRE(def.notes.size() == 3);
        REQUIRE(def.notes[0] == Note<Tick>(120, 30, 54, 80));
        REQUIRE(def.notes[1] == Note<Tick>(150, 100, 56, 80));
        REQUIRE(def.notes[2] == Note<Tick>(100, 0, 62, 80));

        // head=Drop, tail=Drop -> wholly inside + zero-dur in [start, end)
        auto dd = track.clip(100, 200, {.head = ClipMode::Drop, .tail = ClipMode::Drop});
        REQUIRE(dd.notes.size() == 2);
        REQUIRE(dd.notes[0] == Note<Tick>(120, 30, 54, 80));
        REQUIRE(dd.notes[1] == Note<Tick>(100, 0, 62, 80));

        // head=Cut, tail=Cut
        auto cc = track.clip(100, 200, {.head = ClipMode::Cut, .tail = ClipMode::Cut});
        REQUIRE(cc.notes.size() == 5);
        REQUIRE(cc.notes[0] == Note<Tick>(100, 50, 52, 80));
        REQUIRE(cc.notes[1] == Note<Tick>(120, 30, 54, 80));
        REQUIRE(cc.notes[2] == Note<Tick>(150, 50, 56, 80));
        REQUIRE(cc.notes[3] == Note<Tick>(100, 100, 58, 80));
        REQUIRE(cc.notes[4] == Note<Tick>(100, 0, 62, 80));

        // head=Keep, tail=Keep
        auto kk = track.clip(100, 200, {.head = ClipMode::Keep, .tail = ClipMode::Keep});
        REQUIRE(kk.notes.size() == 5);
        REQUIRE(kk.notes[0] == Note<Tick>(50, 100, 52, 80));
        REQUIRE(kk.notes[3] == Note<Tick>(50, 250, 58, 80));

        // head=Keep, tail=Drop drops the spanning note
        auto kd = track.clip(100, 200, {.head = ClipMode::Keep, .tail = ClipMode::Drop});
        REQUIRE(kd.notes.size() == 3);
        REQUIRE(kd.notes[0] == Note<Tick>(50, 100, 52, 80));
        REQUIRE(kd.notes[1] == Note<Tick>(120, 30, 54, 80));
        REQUIRE(kd.notes[2] == Note<Tick>(100, 0, 62, 80));
    }

    SECTION("Score::clip carries last active state at t0 and keeps state up to t1") {
        Score<Tick> score(480);
        score.tracks.emplace_back("lead", 0, false);
        score.tracks[0].notes.emplace_back(50, 100, 60, 80);    // head before 100
        score.tracks[0].notes.emplace_back(150, 200, 64, 80);   // tail to 350

        // Two tempos at time 20: second (mspq=300000) is active.
        score.tempos.push_back(Tempo<Tick>::from_mspq(20, 600000));
        score.tempos.push_back(Tempo<Tick>::from_mspq(20, 300000));
        score.tempos.push_back(Tempo<Tick>::from_mspq(80, 400000));    // inside (50, 350)
        score.tempos.push_back(Tempo<Tick>::from_mspq(250, 450000));   // inside (200, 350)
        score.tempos.push_back(Tempo<Tick>::from_mspq(350, 500000));   // at t1 -> excluded

        score.markers.emplace_back(50, "before");
        score.markers.emplace_back(150, "inside");
        score.markers.emplace_back(250, "after");

        // head=Keep, tail=Keep => t0=50, t1=350
        auto clipped = score.clip(100, 200, {.head = ClipMode::Keep, .tail = ClipMode::Keep});
        REQUIRE(clipped.tempos.size() == 3);
        REQUIRE(clipped.tempos[0] == Tempo<Tick>::from_mspq(50, 300000));
        REQUIRE(clipped.tempos[1] == Tempo<Tick>::from_mspq(80, 400000));
        REQUIRE(clipped.tempos[2] == Tempo<Tick>::from_mspq(250, 450000));
        // Markers strictly use [start, end) = [100, 200).
        REQUIRE(clipped.markers.size() == 1);
        REQUIRE(clipped.markers[0] == TextEvent<Tick>(150, "inside"));

        // start == end gives empty window with no state events, preserving track count.
        auto empty = score.clip(100, 100);
        REQUIRE(empty.track_count() == 1);
        REQUIRE(empty.is_empty());
        REQUIRE(empty.tempos.empty());

        // start > end and NaN raise invalid_argument.
        REQUIRE_THROWS_AS(score.clip(200, 100), std::invalid_argument);
        Score<Quarter> qs(480);
        REQUIRE_THROWS_AS(
            qs.clip(std::numeric_limits<f64>::quiet_NaN(), 1.0), std::invalid_argument
        );

        // Non-finite point/state event times and invalid notes are rejected even on empty windows.
        const f32 nan_f32 = std::numeric_limits<f32>::quiet_NaN();
        {
            Track<Quarter> bad_ctrl("c", 0, false);
            bad_ctrl.controls.emplace_back(0.5, 64, 127);
            bad_ctrl.controls[0].time = nan_f32;
            REQUIRE_THROWS_AS(bad_ctrl.clip(0.0, 1.0), std::invalid_argument);
            REQUIRE_THROWS_AS(bad_ctrl.clip(0.5, 0.5), std::invalid_argument);
        }
        {
            Score<Quarter> bad_state(480);
            bad_state.tempos.push_back(Tempo<Quarter>::from_mspq(0.0, 500000));
            bad_state.tempos[0].time = nan_f32;
            REQUIRE_THROWS_AS(bad_state.clip(0.0, 1.0), std::invalid_argument);
            REQUIRE_THROWS_AS(bad_state.clip(0.0, 0.0), std::invalid_argument);
        }
        {
            Score<Tick> bad_empty_win(480);
            bad_empty_win.tracks.emplace_back("n", 0, false);
            bad_empty_win.tracks[0].notes.emplace_back(0, 10, 60, 80);
            bad_empty_win.tracks[0].notes[0].duration = -1;
            REQUIRE_THROWS_AS(bad_empty_win.clip(0, 0), std::invalid_argument);
            REQUIRE_THROWS_AS(bad_empty_win.tracks[0].clip(0, 0), std::invalid_argument);
        }
    }
}

TEST_CASE("adjust_time warping semantics", "[core][adjust_time]") {
    using namespace symusic;

    SECTION("Validation rejects invalid anchor spans") {
        Score<Tick>              score(480);
        const std::array<i32, 1> single{0};
        const std::array<i32, 2> good{0, 100};
        const std::array<i32, 2> dup{0, 0};
        const std::array<i32, 2> desc{100, 0};

        REQUIRE_THROWS_AS(score.adjust_time(single, single), std::invalid_argument);
        REQUIRE_THROWS_AS(score.adjust_time(single, good), std::invalid_argument);
        REQUIRE_THROWS_AS(score.adjust_time(dup, good), std::invalid_argument);
        REQUIRE_THROWS_AS(score.adjust_time(good, dup), std::invalid_argument);
        REQUIRE_THROWS_AS(score.adjust_time(desc, good), std::invalid_argument);
        REQUIRE_THROWS_AS(score.adjust_time(good, desc), std::invalid_argument);

        Score<Quarter>           qscore(480);
        const std::array<f32, 2> bad_nan{0.0f, std::numeric_limits<f32>::quiet_NaN()};
        const std::array<f32, 2> qgood{0.0f, 1.0f};
        REQUIRE_THROWS_AS(qscore.adjust_time(bad_nan, qgood), std::invalid_argument);
        REQUIRE_THROWS_AS(qscore.adjust_time(qgood, bad_nan), std::invalid_argument);
    }

    SECTION("Rounding half away from zero, boundary filtering, and state at original[0]") {
        Score<Tick> score(480);
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(
            1, 2, 60, 80
        );   // onset 1 -> 1.5 -> 2; end 3 -> 4.5 -> 5
        score.tracks[0].notes.emplace_back(0, 5, 62, 80);   // end 5 > original[-1]=4 -> dropped
        score.tempos.push_back(Tempo<Tick>::from_mspq(-10, 600000));
        score.tempos.push_back(Tempo<Tick>::from_mspq(-10, 400000));   // last wins at original[0]
        score.tempos.push_back(Tempo<Tick>::from_mspq(2, 300000));

        const std::array<i32, 2> orig{0, 4};
        const std::array<i32, 2> targ{0, 6};   // scale 1.5
        auto                     warped = score.adjust_time(orig, targ);

        REQUIRE(warped.tracks[0].notes.size() == 1);
        REQUIRE(warped.tracks[0].notes[0] == Note<Tick>(2, 3, 60, 80));
        REQUIRE(warped.tempos.size() == 2);
        REQUIRE(warped.tempos[0] == Tempo<Tick>::from_mspq(0, 400000));
        REQUIRE(warped.tempos[1] == Tempo<Tick>::from_mspq(3, 300000));
    }
}

TEST_CASE("beats() and downbeats() across meters and units", "[core][beats]") {
    using namespace symusic;

    SECTION("Tick score with default 4/4, compound 6/8, and meter change snapping") {
        Score<Tick> score(480);
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(0, 480 * 7, 60, 80);   // ends at 7 quarters (3360)
        // Duplicate at 0: last (4/4) wins; change to 6/8 at 4 quarters (1920).
        score.time_signatures.emplace_back(0, 3, 4);
        score.time_signatures.emplace_back(0, 4, 4);
        score.time_signatures.emplace_back(
            1920, 6, 8
        );   // beat step = 1.5q = 720 ticks, 2 beats/bar

        auto b  = score.beats();
        auto db = score.downbeats();
        // Beats: 0, 480, 960, 1440, 1920, 2640 (next is 3360 == end -> excluded)
        REQUIRE(b == vec<i32>{0, 480, 960, 1440, 1920, 2640});
        REQUIRE(db == vec<i32>{0, 1920});
    }

    SECTION("Quarter score tolerance and non-chaining equal-time grouping") {
        Score<Quarter> score(480);
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(0.0, 4.0, 60, 80);
        // Three TS events spaced by 8e-5 each: [0, 8e-5] group together, while 1.6e-4 > 1e-4
        // starts a new group (proving tolerance does not chain!).
        score.time_signatures.emplace_back(0.0, 4, 4);
        score.time_signatures.emplace_back(0.00008, 3, 4);
        score.time_signatures.emplace_back(0.00016, 2, 4);

        auto db = score.downbeats();
        REQUIRE(db.size() >= 2);
        // Second downbeat lands at 2.0 (2/4) after snapping to 0.00016? Actually at beat 1 (1.0)
        // next_beat = 1.0 >= 0.00016 -> snaps to 0.00016 with 2/4!
        REQUIRE(db[0] == Catch::Approx(0.0f));
        REQUIRE(db[1] == Catch::Approx(0.00016f).margin(1e-5f));
    }

    SECTION("Second score beats respect tempo map and empty/invalid bounds") {
        Score<Second> score(480);
        score.tempos.push_back(Tempo<Second>::from_qpm(0.0, 120.0));   // 0.5 s / quarter
        score.tracks.emplace_back("p", 0, false);
        score.tracks[0].notes.emplace_back(0.0, 2.0, 60, 80);   // 4 quarters

        auto b  = score.beats();
        auto db = score.downbeats();
        REQUIRE(b.size() == 4);
        REQUIRE(b[0] == Catch::Approx(0.0f));
        REQUIRE(b[1] == Catch::Approx(0.5f));
        REQUIRE(b[2] == Catch::Approx(1.0f));
        REQUIRE(b[3] == Catch::Approx(1.5f));
        REQUIRE(db.size() == 1);
        REQUIRE(db[0] == Catch::Approx(0.0f));

        REQUIRE(score.beats(2.0).empty());
        REQUIRE(score.downbeats(5.0).empty());
        REQUIRE_THROWS_AS(
            score.beats(std::numeric_limits<f64>::quiet_NaN()), std::invalid_argument
        );

        // Mutated NaN TimeSignature timestamp on Quarter score throws instead of UB.
        Score<Quarter> nan_ts(480);
        nan_ts.tracks.emplace_back("p", 0, false);
        nan_ts.tracks[0].notes.emplace_back(0.0, 4.0, 60, 80);
        nan_ts.time_signatures.emplace_back(0.0, 4, 4);
        nan_ts.time_signatures[0].time = std::numeric_limits<f32>::quiet_NaN();
        REQUIRE_THROWS_AS(nan_ts.beats(), std::invalid_argument);
    }
}

TEST_CASE("Float time warp interpolates the wide note end", "[core][warp-regression]") {
    symusic::Track<symusic::Quarter> track;
    track.notes.emplace_back(16777216.0, 1.0, 60, 64);
    const float original[]{16777216.0f, 16777218.0f};
    const float target[]{0.0f, 2.0f};
    const auto  warped = track.adjust_time(original, target);
    REQUIRE(warped.notes == symusic::vec{symusic::Note<symusic::Quarter>(0.0, 1.0, 60, 64)});
}

TEST_CASE(
    "Clip rejects reversed wide bounds that narrow to the same value", "[core][clip-regression]"
) {
    REQUIRE_THROWS_AS(
        symusic::Track<symusic::Quarter>{}.clip(16777217.0, 16777216.0), std::invalid_argument
    );
}

TEST_CASE("Near-tied meters select the last input entry", "[core][meter-regression]") {
    symusic::Score<symusic::Quarter> score;
    score.tracks.emplace_back().notes.emplace_back(0, 4, 60, 64);
    score.time_signatures.emplace_back(0.00005, 6, 8);
    score.time_signatures.emplace_back(0.0, 3, 4);
    REQUIRE(score.beats() == symusic::vec{0.0f, 1.0f, 2.0f, 3.0f});
    REQUIRE(score.downbeats() == symusic::vec{0.0f, 3.0f});
}
