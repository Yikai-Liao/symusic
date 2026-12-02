#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <symusic/score.h>

#include "symusic_fluidsynth/fluid_synth.h"

namespace {

namespace fs = std::filesystem;
using namespace symusic::fluidsynth;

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

symusic::Score<symusic::Tick> make_tick_score(symusic::i32 tpq = 480) {
    return symusic::Score<symusic::Tick>(tpq);
}

symusic::Track<symusic::Tick> make_tick_track(
    std::string name = "", symusic::u8 program = 0, bool is_drum = false
) {
    return symusic::Track<symusic::Tick>(std::move(name), program, is_drum);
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

TEST_CASE("SYMS binary format and score precondition validation", "[fluidsynth]") {
    const TempFile   sf("syms.sf2");
    const FluidSynth synth(sf.path, mock_settings());

    SECTION("format version mismatch is rejected at runtime") {
        auto score = make_tick_score();
        auto wire  = score.to_bytes();
        REQUIRE(wire.size() >= 24);
        const std::uint32_t bad_version = symusic::SYMS_VERSION + 1;
        std::memcpy(wire.data() + 4, &bad_version, sizeof(bad_version));
        CHECK_THROWS_AS(
            (void)synth.render(std::span<const symusic::u8>(wire)), std::invalid_argument
        );
    }
    SECTION("bad magic and truncated SYMS buffers are rejected") {
        auto wire = make_tick_score().to_bytes();
        auto bad  = wire;
        bad[0]    = 'X';
        CHECK_THROWS_AS(
            (void)synth.render(std::span<const symusic::u8>(bad)), std::invalid_argument
        );
        CHECK_THROWS_AS(
            (void)synth.render(std::span<const symusic::u8>(wire.data(), wire.size() - 1)),
            std::invalid_argument
        );
        CHECK_THROWS_AS((void)synth.render(std::span<const symusic::u8>{}), std::invalid_argument);
    }
    SECTION("negative event times in SYMS bytes are rejected") {
        auto s_tempo = make_tick_score();
        s_tempo.tempos.push_back(symusic::Tempo<symusic::Tick>::from_mspq(-1, 500000));
        auto w_tempo = s_tempo.to_bytes();
        CHECK_THROWS_AS(
            (void)synth.render(std::span<const symusic::u8>(w_tempo)), std::invalid_argument
        );

        symusic::Score<symusic::Second> s_note(480);
        symusic::Track<symusic::Second> tr("", 0, false);
        tr.notes.push_back(symusic::Note<symusic::Second>(-0.25f, 0.5f, 60, 100));
        s_note.tracks.push_back(std::move(tr));
        auto w_note = s_note.to_bytes();
        CHECK_THROWS_AS(
            (void)synth.render(std::span<const symusic::u8>(w_note)), std::invalid_argument
        );
    }
    SECTION("invalid tpq and pitch in SYMS bytes are rejected") {
        auto               wire = make_tick_score().to_bytes();
        const std::int32_t zero = 0;
        std::memcpy(wire.data() + 16, &zero, sizeof(zero));
        CHECK_THROWS_AS(
            (void)synth.render(std::span<const symusic::u8>(wire)), std::invalid_argument
        );

        auto score = make_tick_score();
        score.tracks.push_back(make_tick_track());
        score.tracks[0].notes.emplace_back(0, 10, 60, 100);
        wire = score.to_bytes();
        // Header, four empty score lists and the track count, an empty name, program, is_drum,
        // the note count, then the note's time and duration. Holds only for this fixture.
        constexpr std::size_t pitch_offset = 24 + 5 * 8 + 8 + 2 + 8 + 4 + 4;
        REQUIRE(wire.at(pitch_offset) == 60);
        wire[pitch_offset] = 0xFF;
        CHECK_THROWS_AS((void)synth.render(wire), std::invalid_argument);
    }
    SECTION("more than 256 note-bearing tracks") {
        symusic::Score<symusic::Second> too_many(480);
        for (int i = 0; i < 257; ++i) {
            symusic::Track<symusic::Second> tr("", 0, false);
            tr.notes.push_back(symusic::Note<symusic::Second>(0.0f, 0.5f, 60, 100));
            too_many.tracks.push_back(std::move(tr));
        }
        CHECK_THROWS_AS((void)synth.render(too_many.to_bytes()), std::invalid_argument);
    }
}

TEST_CASE("Tick onset stays on its FluidSynth block boundary", "[fluidsynth]") {
    const TempFile   sf("block-boundary.sf2");
    const FluidSynth synth(sf.path, mock_settings(48000));
    auto             score = make_tick_score(125);
    score.tracks.push_back(make_tick_track());
    score.tracks[0].notes.emplace_back(1, 3, 60, 100);
    const auto audio = synth.render(score.to_bytes(), {.tail_seconds = 0.0});
    REQUIRE(audio.sample_frames() > 192);
    CHECK(audio.samples[191 * audio.channels] == 0.0f);
    CHECK(audio.samples[192 * audio.channels] > 0.0f);
}

TEST_CASE("Tempo map conversion, block timing, sample_frames, and CC64 horizon", "[fluidsynth]") {
    const TempFile   sf("timing.sf2");
    const FluidSynth synth(sf.path, mock_settings(22050));

    auto ts = make_tick_score(480);
    ts.tempos.push_back(symusic::Tempo<symusic::Tick>::from_mspq(0, 500000));      // 120 qpm
    ts.tempos.push_back(symusic::Tempo<symusic::Tick>::from_mspq(480, 1000000));   // 60 qpm

    auto tr = make_tick_track();
    tr.notes.push_back(symusic::Note<symusic::Tick>(0, 960, 69, 100));   // 0.5s + 1.0s = 1.5s
    ts.tracks.push_back(std::move(tr));

    const auto wire = ts.to_bytes();

    // Expected: ceil(1.5 * 22050 / 64) * 64 + round(1.0 * 22050)
    const auto expected_end = static_cast<std::size_t>(std::ceil(1.5 * 22050.0 / 64.0) * 64.0);
    const auto audio        = synth.render(std::span<const symusic::u8>(wire));
    CHECK(audio.channels == 2);
    CHECK(audio.sample_rate == 22050);
    CHECK(audio.sample_frames() == expected_end + 22050);

    // Exact sample_frames (including non-multiple of 64) overrides tail_seconds.
    const auto cut = synth.render(
        std::span<const symusic::u8>(wire),
        {.channels = AudioChannels::Mono, .sample_frames = 100, .tail_seconds = 5.0}
    );
    CHECK(cut.channels == 1);
    CHECK(cut.sample_frames() == 100);
    CHECK(cut.samples.size() == 100);
    CHECK(cut.samples[50] > 0.0f);

    // Empty score: 0 frames without sample_frames, N silent frames with sample_frames.
    const symusic::Score<symusic::Second> empty(480);
    const auto                            empty_auto = synth.render(empty.to_bytes());
    CHECK(empty_auto.sample_frames() == 0);
    const auto empty_fixed = synth.render(empty.to_bytes(), {.sample_frames = 128});
    CHECK(empty_fixed.sample_frames() == 128);
    CHECK(empty_fixed.samples[0] == 0.0f);

    // Unclosed CC64 >= 64 is NOT auto-released, so sustained note continues through tail_seconds.
    auto sus    = make_tick_score(480);
    auto sus_tr = make_tick_track();
    sus_tr.notes.push_back(symusic::Note<symusic::Tick>(0, 480, 69, 100));   // 0.5s
    sus_tr.controls.push_back(symusic::ControlChange<symusic::Tick>(120, 64, 127));
    sus.tracks.push_back(std::move(sus_tr));
    const auto sus_wire = sus.to_bytes();
    const auto sus_audio
        = synth.render(std::span<const symusic::u8>(sus_wire), {.tail_seconds = 0.5});
    // Tail frame well past note-off should still be non-zero in mock runtime.
    CHECK(sus_audio.samples.back() > 0.0f);
}

TEST_CASE("GM bank fallback and silent drum fallback rules", "[fluidsynth]") {
    SECTION("Melodic track missing (0,0) throws invalid_argument") {
        const TempFile   sf("no_gm.sf2");
        const FluidSynth synth(sf.path, mock_settings());
        auto             ts = make_tick_score();
        auto             tr = make_tick_track("", 10, false);
        tr.notes.push_back(symusic::Note<symusic::Tick>(0, 480, 60, 100));
        ts.tracks.push_back(std::move(tr));
        const auto wire = ts.to_bytes();
        CHECK_THROWS_AS(
            (void)synth.render(std::span<const symusic::u8>(wire)), std::invalid_argument
        );
    }
    SECTION("Melodic track with exact preset succeeds even without (0,0)") {
        const TempFile   sf("only_bank1.sf2");
        const FluidSynth synth(sf.path, mock_settings());
        auto             ts = make_tick_score();
        auto             tr = make_tick_track("", 5, false);
        tr.controls.push_back(symusic::ControlChange<symusic::Tick>(0, 0, 1));
        tr.notes.push_back(symusic::Note<symusic::Tick>(0, 480, 60, 100));
        ts.tracks.push_back(std::move(tr));
        const auto wire  = ts.to_bytes();
        const auto audio = synth.render(std::span<const symusic::u8>(wire), {.tail_seconds = 0.0});
        CHECK(audio.sample_frames() > 0);
        CHECK(audio.samples[0] > 0.0f);
    }
    SECTION("Drum track missing (128,0) stays silent without throwing") {
        const TempFile   sf("no_drum.sf2");
        const FluidSynth synth(sf.path, mock_settings());
        auto             ts = make_tick_score();
        auto             tr = make_tick_track("", 0, true);
        tr.notes.push_back(symusic::Note<symusic::Tick>(0, 480, 36, 100));
        ts.tracks.push_back(std::move(tr));
        const auto wire  = ts.to_bytes();
        const auto audio = synth.render(std::span<const symusic::u8>(wire), {.tail_seconds = 0.0});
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
        auto ts = make_tick_score(480);
        auto tr = make_tick_track();
        tr.notes.push_back(symusic::Note<symusic::Tick>(0, 480, 60, 100));
        ts.tracks.push_back(std::move(tr));
        const auto wire = ts.to_bytes();
        ready.wait();
        return synth.render(std::span<const symusic::u8>(wire)).sample_frames();
    };
    auto       failing_render = std::async(std::launch::async, [&] {
        symusic::Score<symusic::Second> bad(480);
        symusic::Track<symusic::Second> tr("", 0, false);
        symusic::Note<symusic::Second>  n(0.0f, 0.5f, 60, 100);
        n.pitch = -1;
        tr.notes.push_back(n);
        bad.tracks.push_back(std::move(tr));
        ready.wait();
        try {
            (void)first.render(bad.to_bytes());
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

    auto tick_s  = make_tick_score(480);
    auto tick_tr = make_tick_track();
    tick_tr.notes.push_back(symusic::Note<symusic::Tick>(0, 480, 69, 100));
    tick_s.tracks.push_back(std::move(tick_tr));

    symusic::Score<symusic::Quarter> qtr_s(480);
    symusic::Track<symusic::Quarter> qtr_tr("", 0, false);
    qtr_tr.notes.push_back(symusic::Note<symusic::Quarter>(0.0f, 1.0f, 69, 100));
    qtr_s.tracks.push_back(std::move(qtr_tr));

    symusic::Score<symusic::Second> sec_s(480);
    symusic::Track<symusic::Second> sec_tr("", 0, false);
    sec_tr.notes.push_back(symusic::Note<symusic::Second>(0.0f, 0.5f, 69, 100));
    sec_s.tracks.push_back(std::move(sec_tr));

    const auto tick_wire = tick_s.to_bytes();
    const auto qtr_wire  = qtr_s.to_bytes();
    const auto sec_wire  = sec_s.to_bytes();

    const auto a_tick = synth.render(std::span<const symusic::u8>(tick_wire));
    const auto a_qtr  = synth.render(std::span<const symusic::u8>(qtr_wire));
    const auto a_sec  = synth.render(std::span<const symusic::u8>(sec_wire));
    CHECK(a_tick.sample_frames() == a_qtr.sample_frames());
    CHECK(a_tick.sample_frames() == a_sec.sample_frames());
    CHECK(a_tick.samples == a_sec.samples);
}
