#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <symusic/c_score_abi.h>

#include "symusic_fluidsynth/fluid_synth.h"

namespace {

namespace fs = std::filesystem;
using namespace symusic::fluidsynth;

struct TestTrack {
    std::string                    name;
    std::uint8_t                   program = 0;
    std::uint8_t                   is_drum = 0;
    std::vector<SymusicCNote>      notes;
    std::vector<SymusicCControl>   controls;
    std::vector<SymusicCPitchBend> pitch_bends;
};

struct TestScore {
    std::int32_t                       tpq   = 480;
    std::uint8_t                       ttype = SYMUSIC_TTYPE_TICK;
    std::vector<TestTrack>             tracks;
    std::vector<SymusicCTempo>         tempos;
    std::vector<SymusicCTimeSignature> time_signatures;
    std::vector<SymusicCKeySignature>  key_signatures;
    std::vector<SymusicCTrack>         c_tracks;

    SymusicCScore view() {
        c_tracks.clear();
        c_tracks.reserve(tracks.size());
        for (const auto& t : tracks) {
            SymusicCTrack ct{};
            ct.name             = t.name.empty() ? nullptr : t.name.data();
            ct.name_len         = t.name.size();
            ct.program          = t.program;
            ct.is_drum          = t.is_drum;
            ct.notes            = t.notes.empty() ? nullptr : t.notes.data();
            ct.note_count       = t.notes.size();
            ct.controls         = t.controls.empty() ? nullptr : t.controls.data();
            ct.control_count    = t.controls.size();
            ct.pitch_bends      = t.pitch_bends.empty() ? nullptr : t.pitch_bends.data();
            ct.pitch_bend_count = t.pitch_bends.size();
            c_tracks.push_back(ct);
        }
        SymusicCScore s{};
        s.struct_size          = sizeof(SymusicCScore);
        s.abi_version          = SYMUSIC_C_ABI_VERSION;
        s.flags                = 0;
        s.tpq                  = tpq;
        s.ttype                = ttype;
        s.tracks               = c_tracks.empty() ? nullptr : c_tracks.data();
        s.track_count          = c_tracks.size();
        s.tempos               = tempos.empty() ? nullptr : tempos.data();
        s.tempo_count          = tempos.size();
        s.time_signatures      = time_signatures.empty() ? nullptr : time_signatures.data();
        s.time_signature_count = time_signatures.size();
        s.key_signatures       = key_signatures.empty() ? nullptr : key_signatures.data();
        s.key_signature_count  = key_signatures.size();
        return s;
    }
};

SymusicCNote tick_note(std::int32_t time, std::int32_t dur, std::int8_t pitch, std::int8_t vel) {
    SymusicCNote n{};
    n.time_bits     = symusic_c_time_from_tick(time);
    n.duration_bits = symusic_c_time_from_tick(dur);
    n.pitch         = pitch;
    n.velocity      = vel;
    return n;
}

SymusicCNote f32_note(float time, float dur, std::int8_t pitch, std::int8_t vel) {
    SymusicCNote n{};
    n.time_bits     = symusic_c_time_from_f32(time);
    n.duration_bits = symusic_c_time_from_f32(dur);
    n.pitch         = pitch;
    n.velocity      = vel;
    return n;
}

SymusicCControl tick_cc(std::int32_t time, std::uint8_t num, std::uint8_t val) {
    SymusicCControl c{};
    c.time_bits = symusic_c_time_from_tick(time);
    c.number    = num;
    c.value     = val;
    return c;
}

struct TempFile {
    fs::path path;
    explicit TempFile(const std::string& filename) :
        path(fs::temp_directory_path() / ("symusic_fs_test_" + filename)) {
        std::ofstream out(path, std::ios::binary);
        out << "dummy";
    }
    ~TempFile() {
        std::error_code ec;
        fs::remove(path, ec);
    }
};

FluidSynthSettings mock_settings(int sr = 44100) {
    FluidSynthSettings cfg{};
    cfg.sample_rate  = sr;
    cfg.library_path = fs::path(SYMUSIC_TEST_FLUID_RUNTIME);
    return cfg;
}

}   // namespace

TEST_CASE("Empty AudioBuffer reports zero frames", "[fluidsynth]") {
    const AudioBuffer buf{};
    CHECK(buf.sample_frames() == 0);
}

TEST_CASE("FluidSynth validates settings before opening runtime", "[fluidsynth]") {
    const TempFile sf("settings.sf2");

    CHECK_THROWS_AS(FluidSynth(sf.path, {.sample_rate = 0}), std::invalid_argument);
    CHECK_THROWS_AS(FluidSynth(sf.path, {.sample_rate = 100000}), std::invalid_argument);
    CHECK_THROWS_AS(FluidSynth(sf.path, {.gain = -0.1}), std::invalid_argument);
    CHECK_THROWS_AS(FluidSynth(sf.path, {.gain = 10.1}), std::invalid_argument);
    CHECK_THROWS_AS(
        FluidSynth(sf.path, {.gain = std::numeric_limits<double>::quiet_NaN()}),
        std::invalid_argument
    );
    CHECK_THROWS_AS(FluidSynth(sf.path, {.polyphony = 0}), std::invalid_argument);
    CHECK_THROWS_AS(FluidSynth(sf.path, {.polyphony = 70000}), std::invalid_argument);
    CHECK_THROWS_AS(
        FluidSynth(sf.path, {.interpolation = static_cast<Interpolation>(99)}),
        std::invalid_argument
    );
    CHECK_THROWS_AS(FluidSynth(sf.path, {.cpu_cores = 0}), std::invalid_argument);
    CHECK_THROWS_AS(FluidSynth(sf.path, {.cpu_cores = 257}), std::invalid_argument);
    CHECK_THROWS_AS(
        FluidSynth(sf.path, {.library_path = fs::path("relative/libfluidsynth.so")}),
        std::invalid_argument
    );
    CHECK_THROWS_AS(
        FluidSynth(fs::temp_directory_path() / "definitely_missing_sf2_file.sf2", mock_settings()),
        fs::filesystem_error
    );
}

TEST_CASE("Defensive SymusicCScore ABI validation catches malformed structs", "[fluidsynth]") {
    const TempFile   sf("abi.sf2");
    const FluidSynth synth(sf.path, mock_settings());

    SECTION("struct_size mismatch") {
        TestScore ts;
        auto      s = ts.view();
        s.struct_size -= 1;
        CHECK_THROWS_AS((void)synth.render(s), std::invalid_argument);
    }
    SECTION("abi_version mismatch") {
        TestScore ts;
        auto      s   = ts.view();
        s.abi_version = 2;
        CHECK_THROWS_AS((void)synth.render(s), std::invalid_argument);
    }
    SECTION("non-zero flags") {
        TestScore ts;
        auto      s = ts.view();
        s.flags     = 1;
        CHECK_THROWS_AS((void)synth.render(s), std::invalid_argument);
    }
    SECTION("invalid tpq and ttype") {
        TestScore ts;
        ts.tpq = 0;
        CHECK_THROWS_AS((void)synth.render(ts.view()), std::invalid_argument);
        ts.tpq   = 480;
        ts.ttype = 3;
        CHECK_THROWS_AS((void)synth.render(ts.view()), std::invalid_argument);
    }
    SECTION("half-populated ownership state") {
        TestScore ts;
        auto      s     = ts.view();
        int       dummy = 0;
        s.release       = nullptr;
        s.private_data  = &dummy;
        CHECK_THROWS_AS((void)synth.render(s), std::invalid_argument);
    }
    SECTION("null pointer with nonzero count") {
        TestScore ts;
        auto      s   = ts.view();
        s.track_count = 1;
        s.tracks      = nullptr;
        CHECK_THROWS_AS((void)synth.render(s), std::invalid_argument);
    }
    SECTION("misaligned pointer") {
        alignas(SymusicCNote) unsigned char raw[sizeof(SymusicCNote) + 4]{};
        TestScore                           ts;
        auto                                s = ts.view();
        SymusicCTrack                       tr{};
        tr.notes      = reinterpret_cast<const SymusicCNote*>(raw + 1);
        tr.note_count = 1;
        s.tracks      = &tr;
        s.track_count = 1;
        CHECK_THROWS_AS((void)synth.render(s), std::invalid_argument);
    }
    SECTION("invalid UTF-8 in track name") {
        TestScore ts;
        TestTrack tr;
        tr.name = std::string("\xFF\xFE", 2);
        ts.tracks.push_back(std::move(tr));
        CHECK_THROWS_AS((void)synth.render(ts.view()), std::invalid_argument);
    }
    SECTION("negative event times in tracks or score lists") {
        TestScore     ts;
        SymusicCTempo t{};
        t.time_bits = symusic_c_time_from_tick(-1);
        t.mspq      = 500000;
        ts.tempos.push_back(t);
        CHECK_THROWS_AS((void)synth.render(ts.view()), std::invalid_argument);

        TestScore ts2;
        TestTrack tr;
        tr.notes.push_back(tick_note(-10, 480, 60, 100));
        ts2.tracks.push_back(std::move(tr));
        CHECK_THROWS_AS((void)synth.render(ts2.view()), std::invalid_argument);
    }
    SECTION("more than 256 note-bearing tracks") {
        TestScore ts;
        for (int i = 0; i < 257; ++i) {
            TestTrack tr;
            tr.notes.push_back(tick_note(0, 480, 60, 100));
            ts.tracks.push_back(std::move(tr));
        }
        CHECK_THROWS_AS((void)synth.render(ts.view()), std::invalid_argument);
    }
}

TEST_CASE("Direct f64 tempo map, block timing, sample_frames, and CC64 horizon", "[fluidsynth]") {
    const TempFile   sf("timing.sf2");
    const FluidSynth synth(sf.path, mock_settings(22050));

    TestScore ts;
    ts.tpq = 480;
    SymusicCTempo t0{symusic_c_time_from_tick(0), 500000};      // 120 qpm
    SymusicCTempo t1{symusic_c_time_from_tick(480), 1000000};   // 60 qpm
    ts.tempos = {t0, t1};

    TestTrack tr;
    tr.notes.push_back(tick_note(0, 960, 69, 100));   // 0.5s + 1.0s = 1.5s
    ts.tracks.push_back(std::move(tr));

    // Expected: ceil(1.5 * 22050 / 64) * 64 + round(1.0 * 22050)
    const auto expected_end = static_cast<std::size_t>(std::ceil(1.5 * 22050.0 / 64.0) * 64.0);
    const auto audio        = synth.render(ts.view());
    CHECK(audio.channels == 2);
    CHECK(audio.sample_rate == 22050);
    CHECK(audio.sample_frames() == expected_end + 22050);

    // Exact sample_frames (including non-multiple of 64) overrides tail_seconds.
    const auto cut = synth.render(
        ts.view(), {.channels = AudioChannels::Mono, .sample_frames = 100, .tail_seconds = 5.0}
    );
    CHECK(cut.channels == 1);
    CHECK(cut.sample_frames() == 100);
    CHECK(cut.samples.size() == 100);
    CHECK(cut.samples[50] > 0.0f);

    // Empty score: 0 frames without sample_frames, N silent frames with sample_frames.
    TestScore  empty;
    const auto empty_auto = synth.render(empty.view());
    CHECK(empty_auto.sample_frames() == 0);
    const auto empty_fixed = synth.render(empty.view(), {.sample_frames = 128});
    CHECK(empty_fixed.sample_frames() == 128);
    CHECK(empty_fixed.samples[0] == 0.0f);

    // Unclosed CC64 >= 64 is NOT auto-released, so sustained note continues through tail_seconds.
    TestScore sus;
    TestTrack sus_tr;
    sus_tr.notes.push_back(tick_note(0, 480, 69, 100));   // 0.5s
    sus_tr.controls.push_back(tick_cc(120, 64, 127));     // unclosed sustain
    sus.tracks.push_back(std::move(sus_tr));
    const auto sus_audio = synth.render(sus.view(), {.tail_seconds = 0.5});
    // Tail frame well past note-off should still be non-zero in mock runtime!
    CHECK(sus_audio.samples.back() > 0.0f);
}

TEST_CASE("GM bank fallback and silent drum fallback rules", "[fluidsynth]") {
    SECTION("Melodic track missing (0,0) throws invalid_argument") {
        const TempFile   sf("no_gm.sf2");
        const FluidSynth synth(sf.path, mock_settings());
        TestScore        ts;
        TestTrack        tr;
        tr.program = 10;
        tr.notes.push_back(tick_note(0, 480, 60, 100));
        ts.tracks.push_back(std::move(tr));
        CHECK_THROWS_AS((void)synth.render(ts.view()), std::invalid_argument);
    }
    SECTION("Melodic track with exact preset succeeds even without (0,0)") {
        const TempFile   sf("only_bank1.sf2");
        const FluidSynth synth(sf.path, mock_settings());
        TestScore        ts;
        TestTrack        tr;
        tr.program = 5;
        tr.controls.push_back(tick_cc(0, 0, 1));
        tr.notes.push_back(tick_note(0, 480, 60, 100));
        ts.tracks.push_back(std::move(tr));
        const auto audio = synth.render(ts.view(), {.tail_seconds = 0.0});
        CHECK(audio.sample_frames() > 0);
        CHECK(audio.samples[0] > 0.0f);
    }
    SECTION("Drum track missing (128,0) stays silent without throwing") {
        const TempFile   sf("no_drum.sf2");
        const FluidSynth synth(sf.path, mock_settings());
        TestScore        ts;
        TestTrack        tr;
        tr.is_drum = 1;
        tr.program = 0;
        tr.notes.push_back(tick_note(0, 480, 36, 100));
        ts.tracks.push_back(std::move(tr));
        const auto audio = synth.render(ts.view(), {.tail_seconds = 0.0});
        CHECK(audio.sample_frames() > 0);
        for (float s : audio.samples) { CHECK(s == 0.0f); }
    }
}

TEST_CASE("Concurrent renders serialize FluidSynth sample-cache access", "[fluidsynth]") {
    const TempFile   sf("concurrent.sf2");
    const FluidSynth first(sf.path, mock_settings(44100));
    const FluidSynth second(sf.path, mock_settings(44100));

    std::promise<void> start;
    const auto         ready  = start.get_future().share();
    const auto         render = [&](const FluidSynth& synth) {
        TestScore ts;
        ts.tpq = 480;
        TestTrack tr;
        tr.notes.push_back(tick_note(0, 480, 60, 100));
        ts.tracks.push_back(std::move(tr));
        ready.wait();
        return synth.render(ts.view()).sample_frames();
    };
    auto       failing_render = std::async(std::launch::async, [&] {
        TestScore ts;
        TestTrack tr;
        tr.notes.push_back(tick_note(0, 480, -1, 100));
        ts.tracks.push_back(std::move(tr));
        ready.wait();
        try {
            (void)first.render(ts.view());
        } catch (const std::invalid_argument&) { return true; }
        return false;
    });
    std::array workers{
        std::async(std::launch::async, render, std::cref(first)),
        std::async(std::launch::async, render, std::cref(second)),
        std::async(std::launch::async, render, std::cref(first)),
        std::async(std::launch::async, render, std::cref(second)),
    };
    start.set_value();
    const auto expected = static_cast<std::size_t>(std::ceil(0.5 * 44100.0 / 64.0) * 64.0) + 44100;
    for (auto& w : workers) { CHECK(w.get() == expected); }
    CHECK(failing_render.get());
}

TEST_CASE("Quarter and Second scores render identically to equivalent Tick score", "[fluidsynth]") {
    const TempFile   sf("units.sf2");
    const FluidSynth synth(sf.path, mock_settings(22050));

    TestScore tick_s;
    tick_s.ttype = SYMUSIC_TTYPE_TICK;
    tick_s.tracks.push_back({"", 0, 0, {tick_note(0, 480, 69, 100)}, {}, {}});

    TestScore qtr_s;
    qtr_s.ttype = SYMUSIC_TTYPE_QUARTER;
    qtr_s.tracks.push_back({"", 0, 0, {f32_note(0.0f, 1.0f, 69, 100)}, {}, {}});

    TestScore sec_s;
    sec_s.ttype = SYMUSIC_TTYPE_SECOND;
    sec_s.tracks.push_back({"", 0, 0, {f32_note(0.0f, 0.5f, 69, 100)}, {}, {}});

    const auto a_tick = synth.render(tick_s.view());
    const auto a_qtr  = synth.render(qtr_s.view());
    const auto a_sec  = synth.render(sec_s.view());
    CHECK(a_tick.sample_frames() == a_qtr.sample_frames());
    CHECK(a_tick.sample_frames() == a_sec.sample_frames());
}
