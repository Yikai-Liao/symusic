#pragma once

#include <algorithm>
#include <filesystem>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>

#ifndef _WIN32
#include <sys/stat.h>
#endif

#include <catch2/catch_test_macros.hpp>

#include "symusic.h"

namespace {

symusic::vec<symusic::u8> make_single_track_smf(
    const symusic::vec<symusic::u8>& track_body,
    const symusic::u16               format   = 1,
    const symusic::u16               division = 480
) {
    using symusic::u8;
    symusic::vec<u8> out{
        'M',
        'T',
        'h',
        'd',
        0,
        0,
        0,
        6,
        static_cast<u8>(format >> 8),
        static_cast<u8>(format & 0xFFu),
        0,
        1,
        static_cast<u8>(division >> 8),
        static_cast<u8>(division & 0xFFu),
        'M',
        'T',
        'r',
        'k',
        static_cast<u8>((track_body.size() >> 24) & 0xFFu),
        static_cast<u8>((track_body.size() >> 16) & 0xFFu),
        static_cast<u8>((track_body.size() >> 8) & 0xFFu),
        static_cast<u8>(track_body.size() & 0xFFu),
    };
    out.insert(out.end(), track_body.begin(), track_body.end());
    return out;
}

}   // namespace

TEST_CASE("MIDI round-trip, streaming semantics, and validation", "[core][midi]") {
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
        piano.controls.emplace_back(0, 0, 1);        // Bank Select MSB at tick 0
        piano.controls.emplace_back(0, 32, 2);       // Bank Select LSB at tick 0
        piano.controls.emplace_back(0, 64, 127);
        piano.controls.emplace_back(480, 0, 3);   // Mid-track Bank Select -> re-emits PC before CC
        piano.controls.emplace_back(480, 64, 0);
        piano.pitch_bends.emplace_back(240, 1024);
        piano.lyrics.emplace_back(0, "La");
        piano.lyrics.emplace_back(240, "");   // empty lyric skipped
        src.tracks.push_back(piano);

        Track<Tick> drums("Kit", 0, true);
        drums.notes.emplace_back(0, 120, 36, 100);
        src.tracks.push_back(drums);

        src.tracks.emplace_back("Empty", 5, false);   // omitted on export

        const vec<u8> bytes   = src.to_midi();
        auto          decoded = Score<Tick>::from_midi(bytes);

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

    SECTION("Empty score exports valid SMF Format 1 with Track 0 and round-trips cleanly") {
        Score<Tick> empty(960);
        const auto  bytes   = empty.to_midi();
        auto        decoded = Score<Tick>::from_midi(bytes);
        REQUIRE(decoded.tpq() == 960);
        REQUIRE(decoded.is_empty());
        REQUIRE(decoded.track_count() == 0);
    }

    SECTION("Channel-wide CC64 sustain follows press owner across ProgramChange") {
        // Channel 0: Prog 1, CC64=127 at t=0, Note(0..200), Prog 2 at t=100, Note(100..200),
        // CC64=0 at t=200 -> release must go to Prog 1 (owner of press), NOT Prog 2!
        const vec<u8> trk{
            0x00, 0xC0, 0x01,         // t=0: PC ch0 prog1
            0x00, 0xB0, 0x40, 0x7F,   // t=0: CC64=127
            0x00, 0x90, 0x3C, 0x50,   // t=0: NoteOn 60
            0x64, 0xC0, 0x02,         // t=100: PC ch0 prog2
            0x00, 0x90, 0x40, 0x50,   // t=100: NoteOn 64
            0x64, 0x80, 0x3C, 0x00,   // t=200: NoteOff 60
            0x00, 0x90, 0x40, 0x00,   // t=200: NoteOn vel=0 (NoteOff 64)
            0x00, 0xB0, 0x40, 0x00,   // t=200: CC64=0 -> belongs to prog1!
            0x00, 0xFF, 0x2F, 0x00,   // EOT
        };
        auto score = Score<Tick>::from_midi(make_single_track_smf(trk));
        REQUIRE(score.track_count() == 2);
        REQUIRE(score.tracks[0].program == 1);
        REQUIRE(score.tracks[0].pedals() == vec<Pedal<Tick>>{Pedal<Tick>(0, 200)});
        REQUIRE(score.tracks[1].program == 2);
        REQUIRE(score.tracks[1].pedals().empty());
    }

    SECTION("Same-tick Bank Select before ProgramChange attaches to target group, not prog 0") {
        const vec<u8> trk{
            0x00, 0xB0, 0x00, 0x05,   // t=0: CC0=5
            0x00, 0xB0, 0x20, 0x02,   // t=0: CC32=2
            0x00, 0xC0, 0x28,         // t=0: PC prog 40
            0x00, 0x90, 0x3C, 0x60,   // t=0: NoteOn 60
            0x60, 0x80, 0x3C, 0x00,   // t=96: NoteOff 60
            0x00, 0xFF, 0x2F, 0x00,
        };
        auto score = Score<Tick>::from_midi(make_single_track_smf(trk));
        REQUIRE(score.track_count() == 1);
        REQUIRE(score.tracks[0].program == 40);
        REQUIRE(score.tracks[0].controls.size() == 2);
        REQUIRE(score.tracks[0].controls[0] == ControlChange<Tick>(0, 0, 5));
        REQUIRE(score.tracks[0].controls[1] == ControlChange<Tick>(0, 32, 2));
    }

    SECTION("Lyrics attach to earliest closed-note group (ignoring hanging NoteOn)") {
        // Prog 1 has an unclosed NoteOn at t=0; Prog 2 has a closed note at t=10.
        // Track lyric at t=5 must attach to Prog 2, not the dropped hanging Prog 1 group.
        const vec<u8> trk{
            0x00, 0xC0, 0x01,                   // t=0: PC prog1
            0x00, 0x90, 0x3C, 0x50,             // t=0: hanging NoteOn (never closed)
            0x05, 0xFF, 0x05, 0x02, 'H', 'i',   // t=5: Lyric "Hi"
            0x05, 0xC0, 0x02,                   // t=10: PC prog2
            0x00, 0x90, 0x40, 0x50,             // t=10: NoteOn 64
            0x14, 0x80, 0x40, 0x00,             // t=30: NoteOff 64
            0x00, 0xFF, 0x2F, 0x00,
        };
        auto score = Score<Tick>::from_midi(make_single_track_smf(trk));
        REQUIRE(score.track_count() == 1);
        REQUIRE(score.tracks[0].program == 2);
        REQUIRE(score.tracks[0].lyrics == vec<TextEvent<Tick>>{TextEvent<Tick>(5, "Hi")});
    }

    SECTION("PitchBend clamps >127 lsb/msb bytes before combining in Clamp mode") {
        // Raw PitchBend with lsb=0x80 (>127), msb=0x80 (>127):
        // Raise -> ParseError; Clamp -> lsb=127, msb=127 -> (127 | (127 << 7)) - 8192 = 8191!
        const vec<u8> trk{
            0x00,
            0xE0,
            0x80,
            0x80,
            0x00,
            0xFF,
            0x2F,
            0x00,
        };
        const auto smf = make_single_track_smf(trk);
        REQUIRE_THROWS_AS(
            Score<Tick>::from_midi(smf, {.overflow = ByteOverflow::Raise}), ParseError
        );
        auto clamped = Score<Tick>::from_midi(smf, {.overflow = ByteOverflow::Clamp});
        REQUIRE(clamped.track_count() == 1);
        REQUIRE(clamped.tracks[0].pitch_bends == vec<PitchBend<Tick>>{PitchBend<Tick>(0, 8191)});
    }

    SECTION("WHATWG maximal-subpart lossy UTF-8 decoding in TrackName / Lyric / Marker") {
        // Invalid byte 0x80 and truncated 2-byte lead 0xC3 followed by ASCII 'A', plus BOM EF BB
        // BF.
        const vec<u8> trk{
            0x00,
            0xFF,
            0x06,
            0x06,
            0xEF,
            0xBB,
            0xBF,
            0x80,
            0xC3,
            'A',
            0x00,
            0xFF,
            0x2F,
            0x00,
        };
        auto score = Score<Tick>::from_midi(make_single_track_smf(trk));
        REQUIRE(score.markers.size() == 1);
        // Preserves leading BOM (EF BB BF), replaces 0x80 and 0xC3 each with U+FFFD (EF BF BD).
        REQUIRE(
            score.markers[0].text
            == std::string(
                "\xEF\xBB\xBF\xEF\xBF\xBD\xEF\xBF\xBD"
                "A"
            )
        );
    }

    SECTION("Format 2, SMPTE division, invalid Meta events, and tick > INT32_MAX rejected") {
        const vec<u8> eot{0x00, 0xFF, 0x2F, 0x00};
        // Format 2 -> ParseError
        REQUIRE_THROWS_AS(Score<Tick>::from_midi(make_single_track_smf(eot, 2, 480)), ParseError);
        // SMPTE division (bit 15 set: -24 fps = 0xE8, 40 tpf = 0x28) -> ParseError
        REQUIRE_THROWS_AS(
            Score<Tick>::from_midi(make_single_track_smf(eot, 1, 0xE828u)), ParseError
        );
        // SetTempo with mspq == 0 -> ParseError even in Clamp mode
        const vec<u8> bad_tempo{0x00, 0xFF, 0x51, 0x03, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x2F, 0x00};
        REQUIRE_THROWS_AS(
            Score<Tick>::from_midi(
                make_single_track_smf(bad_tempo), {.overflow = ByteOverflow::Clamp}
            ),
            ParseError
        );
        // TimeSignature denominator_pow == 8 (> 128) -> ParseError even in Clamp mode
        const vec<u8> bad_ts{
            0x00, 0xFF, 0x58, 0x04, 0x04, 0x08, 0x18, 0x08, 0x00, 0xFF, 0x2F, 0x00
        };
        REQUIRE_THROWS_AS(
            Score<Tick>::from_midi(
                make_single_track_smf(bad_ts), {.overflow = ByteOverflow::Clamp}
            ),
            ParseError
        );
        // KeySignature fifths == 8 -> ParseError even in Clamp mode
        const vec<u8> bad_ks{0x00, 0xFF, 0x59, 0x02, 0x08, 0x00, 0x00, 0xFF, 0x2F, 0x00};
        REQUIRE_THROWS_AS(
            Score<Tick>::from_midi(
                make_single_track_smf(bad_ks), {.overflow = ByteOverflow::Clamp}
            ),
            ParseError
        );
        // Accumulated tick > INT32_MAX -> std::overflow_error
        // 9 consecutive max 4-byte VLQ deltas (0x0FFFFFFF = 268,435,455 each) = 2,415,919,095 >
        // INT32_MAX
        vec<u8> huge_tick;
        for (int i = 0; i < 9; ++i) {
            huge_tick.insert(huge_tick.end(), {0xFF, 0xFF, 0xFF, 0x7F, 0xB0, 0x07, 0x40});
        }
        huge_tick.insert(huge_tick.end(), {0x00, 0xFF, 0x2F, 0x00});
        REQUIRE_THROWS_AS(
            Score<Tick>::from_midi(make_single_track_smf(huge_tick)), std::overflow_error
        );
    }

    SECTION("MIDI export validation rejects invalid tpq, mspq, negative ticks, and VLQ overflow") {
        Score<Tick> bad_tpq(40000);
        REQUIRE_THROWS_AS(bad_tpq.to_midi(), std::invalid_argument);

        Score<Tick> bad_mspq(480);
        bad_mspq.tempos.push_back(Tempo<Tick>::from_mspq(0, 20000000));
        REQUIRE_THROWS_AS(bad_mspq.to_midi(), std::invalid_argument);

        Score<Tick> neg_time(480);
        neg_time.tracks.emplace_back("p", 0, false);
        neg_time.tracks[0].notes.emplace_back(-10, 100, 60, 80);
        REQUIRE_THROWS_AS(neg_time.to_midi(), std::invalid_argument);

        // Delta >= 2^28 raises std::overflow_error
        Score<Tick> huge_delta(480);
        huge_delta.markers.emplace_back(1 << 28, "far");
        REQUIRE_THROWS_AS(huge_delta.to_midi(), std::overflow_error);
    }

    SECTION("Corrupted MIDI corpus and ALL valid testcases round-trip") {
        // Truncated track payload raises ParseError
        const vec<u8> truncated{'M',  'T', 'h', 'd', 0,   0, 0, 6, 0,  1,    0,    1,   0x01,
                                0xE0, 'M', 'T', 'r', 'k', 0, 0, 0, 10, 0x00, 0x90, 0x3C};
        REQUIRE_THROWS_AS(Score<Tick>::from_midi(truncated), ParseError);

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

        std::size_t valid_count = 0;
        for (const char* sub : {
                 "testcases",
                 "testcases/One_track_MIDIs",
                 "testcases/Multitrack_MIDIs",
             }) {
            const std::filesystem::path dir(sub);
            if (!std::filesystem::exists(dir)) { continue; }
            for (const auto& entry : std::filesystem::directory_iterator(dir)) {
                if (!entry.is_regular_file()) { continue; }
                const auto ext = entry.path().extension();
                if (ext != ".mid" && ext != ".midi") { continue; }
                auto score = Score<Tick>::read_midi(entry.path());
                REQUIRE(score.tpq() >= 1);
                const auto encoded = score.to_midi();
                auto       again   = Score<Tick>::from_midi(encoded);
                REQUIRE(again.tpq() == score.tpq());
                ++valid_count;
            }
        }
        REQUIRE(valid_count == 43);
    }

    SECTION("filesystem_error on missing file, directory, and FIFO") {
        REQUIRE_THROWS_AS(
            Score<Tick>::read_midi("testcases/does_not_exist_12345.mid"),
            std::filesystem::filesystem_error
        );
        REQUIRE_THROWS_AS(Score<Tick>::read_midi("testcases"), std::filesystem::filesystem_error);
        Score<Tick> empty(480);
        REQUIRE_THROWS_AS(empty.write_midi("testcases"), std::filesystem::filesystem_error);

#ifndef _WIN32
        const auto fifo_path
            = std::filesystem::temp_directory_path() / "symusic_v07_test_midi.fifo";
        std::filesystem::remove(fifo_path);
        if (::mkfifo(fifo_path.c_str(), 0600) == 0) {
            REQUIRE_THROWS_AS(Score<Tick>::read_midi(fifo_path), std::filesystem::filesystem_error);
            REQUIRE_THROWS_AS(empty.write_midi(fifo_path), std::filesystem::filesystem_error);
            std::filesystem::remove(fifo_path);
        }
#endif
    }
}
