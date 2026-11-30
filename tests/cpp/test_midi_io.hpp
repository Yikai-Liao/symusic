#pragma once

#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "symusic.h"

TEST_CASE("MIDI round-trip, validation, and file I/O errors", "[core][midi]") {
    using namespace symusic;

    SECTION("Score round-trip preserves notes, controls, lyrics, tempos, signatures, markers") {
        Score<Tick> src(480);
        src.time_signatures.emplace_back(0, 3, 4);
        src.key_signatures.emplace_back(0, -2, true);
        src.tempos.push_back(Tempo<Tick>::from_qpm(0, 100.0));
        src.markers.emplace_back(0, "Start");
        src.markers.emplace_back(480, "");   // empty marker skipped on export

        Track<Tick> piano("Piano", 0, false);
        piano.notes.emplace_back(0, 480, 60, 80);
        piano.notes.emplace_back(480, 480, 64, 90);
        piano.notes.emplace_back(960, 0, 67, 80);    // silent (dur=0) -> skipped
        piano.notes.emplace_back(960, 240, 67, 0);   // silent (vel=0) -> skipped
        piano.controls.emplace_back(0, 64, 127);
        piano.controls.emplace_back(480, 64, 0);
        piano.pitch_bends.emplace_back(240, 1024);
        piano.lyrics.emplace_back(0, "La");
        piano.lyrics.emplace_back(240, "");   // empty lyric skipped
        src.tracks.push_back(piano);

        Track<Tick> drums("Kit", 0, true);
        drums.notes.emplace_back(0, 120, 36, 100);
        src.tracks.push_back(drums);

        src.tracks.emplace_back("Empty", 5, false);   // omitted on export

        vec<u8> bytes   = src.to_midi();
        auto    decoded = Score<Tick>::from_midi(bytes);

        REQUIRE(decoded.tpq() == 480);
        REQUIRE(decoded.time_signatures == src.time_signatures);
        REQUIRE(decoded.key_signatures == src.key_signatures);
        REQUIRE(decoded.tempos == src.tempos);
        REQUIRE(decoded.markers.size() == 1);
        REQUIRE(decoded.markers[0] == TextEvent<Tick>(0, "Start"));

        REQUIRE(decoded.track_count() == 2);
        REQUIRE(decoded.tracks[0].name == "Piano");
        REQUIRE(decoded.tracks[0].notes.size() == 2);
        REQUIRE(decoded.tracks[0].notes[0] == Note<Tick>(0, 480, 60, 80));
        REQUIRE(decoded.tracks[0].notes[1] == Note<Tick>(480, 480, 64, 90));
        REQUIRE(decoded.tracks[0].controls == piano.controls);
        REQUIRE(decoded.tracks[0].pedals() == vec<Pedal<Tick>>{Pedal<Tick>(0, 480)});
        REQUIRE(decoded.tracks[0].pitch_bends == piano.pitch_bends);
        REQUIRE(decoded.tracks[0].lyrics == vec<TextEvent<Tick>>{TextEvent<Tick>(0, "La")});

        REQUIRE(decoded.tracks[1].is_drum);
        REQUIRE(decoded.tracks[1].notes == drums.notes);
    }

    SECTION("MIDI export validation rejects invalid tpq, mspq, and negative ticks") {
        Score<Tick> bad_tpq(40000);
        REQUIRE_THROWS_AS(bad_tpq.to_midi(), std::invalid_argument);

        Score<Tick> bad_mspq(480);
        bad_mspq.tempos.push_back(Tempo<Tick>::from_mspq(0, 20000000));
        REQUIRE_THROWS_AS(bad_mspq.to_midi(), std::invalid_argument);

        Score<Tick> neg_time(480);
        neg_time.tracks.emplace_back("p", 0, false);
        neg_time.tracks[0].notes.emplace_back(-10, 100, 60, 80);
        REQUIRE_THROWS_AS(neg_time.to_midi(), std::invalid_argument);
    }

    SECTION("Corrupted MIDI, Format 2 rejection, and ByteOverflow::Raise vs Clamp") {
        // Invalid header raises ParseError
        const vec<u8> garbage{'N', 'O', 'P', 'E'};
        REQUIRE_THROWS_AS(Score<Tick>::from_midi(garbage), ParseError);

        // SMF Format 2 raises ParseError
        const vec<u8> format2{'M',  'T', 'h', 'd', 0,   0, 0, 6, 0, 2, 0,    1,    0x01,
                              0xE0, 'M', 'T', 'r', 'k', 0, 0, 0, 4, 0, 0xFF, 0x2F, 0};
        REQUIRE_THROWS_AS(Score<Tick>::from_midi(format2), ParseError);

        const auto corrupted_dir = std::filesystem::path("testcases/MIDIs_corrupted");
        if (std::filesystem::exists(corrupted_dir)) {
            const auto issue104 = corrupted_dir / "Issue104_Bizarre_Love_Triangle2.mid";
            REQUIRE_THROWS_AS(
                Score<Tick>::read_midi(issue104, {.overflow = ByteOverflow::Raise}), ParseError
            );
            REQUIRE_THROWS_AS(
                Score<Tick>::read_midi(issue104, {.overflow = ByteOverflow::Clamp}), ParseError
            );
            const auto cc168 = corrupted_dir / "ValueError_Control168.mid";
            REQUIRE_THROWS_AS(
                Score<Tick>::read_midi(cc168, {.overflow = ByteOverflow::Raise}), ParseError
            );
            auto clamped = Score<Tick>::read_midi(cc168, {.overflow = ByteOverflow::Clamp});
            REQUIRE(clamped.tpq() >= 1);
        }
    }

    SECTION("read_midi and write_midi on real fixture and filesystem_error on bad paths") {
        REQUIRE_THROWS_AS(
            Score<Tick>::read_midi("testcases/does_not_exist_12345.mid"),
            std::filesystem::filesystem_error
        );
        REQUIRE_THROWS_AS(Score<Tick>::read_midi("testcases"), std::filesystem::filesystem_error);

        const auto sample = std::filesystem::path("testcases/One_track_MIDIs/Maestro_1.mid");
        if (std::filesystem::exists(sample)) {
            auto score = Score<Tick>::read_midi(sample);
            REQUIRE(score.note_count() > 0);
            REQUIRE(score.tpq() > 0);

            const auto tmp = std::filesystem::temp_directory_path() / "symusic_v07_roundtrip.mid";
            score.write_midi(tmp);
            auto again = Score<Tick>::read_midi(tmp);
            std::filesystem::remove(tmp);
            REQUIRE(again.note_count() == score.note_count());
        }
    }
}
