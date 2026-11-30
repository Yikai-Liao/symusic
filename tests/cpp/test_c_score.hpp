#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <catch2/catch_all.hpp>

#include "symusic/c_score.h"

namespace symusic_test_c_score {

template<typename T>
symusic::Score<T> make_rich_score() {
    symusic::Score<T> score(480);
    score.tempos.push_back(symusic::Tempo<T>::from_mspq(0, 500000));
    score.tempos.push_back(symusic::Tempo<T>::from_mspq(960, 400000));
    score.time_signatures.emplace_back(0, 4, 4);
    score.time_signatures.emplace_back(960, 6, 8);
    score.key_signatures.emplace_back(0, -3, true);
    score.key_signatures.emplace_back(960, 5, false);
    score.markers.emplace_back(0, "Intro");
    score.markers.emplace_back(480, "");
    score.markers.emplace_back(960, "Café 音楽 🎹");

    symusic::Track<T> piano("Grand Piano 🎹", 0, false);
    piano.notes.emplace_back(-10, 120, 60, 100);
    piano.notes.emplace_back(0, 0, 64, 0);
    piano.notes.emplace_back(480, 240, 127, 127);
    piano.controls.emplace_back(0, 64, 127);
    piano.controls.emplace_back(480, 64, 0);
    piano.pitch_bends.emplace_back(120, -8192);
    piano.pitch_bends.emplace_back(240, 8191);
    piano.lyrics.emplace_back(0, "la");
    piano.lyrics.emplace_back(240, "");
    piano.lyrics.emplace_back(480, "ら");
    score.tracks.push_back(std::move(piano));

    symusic::Track<T> drums("", 127, true);
    drums.notes.emplace_back(0, 60, 36, 90);
    score.tracks.push_back(std::move(drums));

    return score;
}

inline SymusicCScore make_valid_borrowed_tick_score() {
    SymusicCScore c{};
    c.struct_size = sizeof(SymusicCScore);
    c.abi_version = SYMUSIC_C_ABI_VERSION;
    c.flags       = 0;
    c.tpq         = 960;
    c.ttype       = SYMUSIC_TTYPE_TICK;
    return c;
}

struct ReleaseCounter {
    int calls = 0;
};

inline void counting_release(SymusicCScore* self) {
    auto* counter = static_cast<ReleaseCounter*>(self->private_data);
    if (counter != nullptr) { counter->calls += 1; }
    *self = SymusicCScore{};
}

template<typename T>
concept CanRvalueGet = requires(T&& x) { std::move(x).get(); };

}   // namespace symusic_test_c_score

TEST_CASE("OwnedCScore static properties and RAII move semantics", "[symusic][c_score]") {
    using namespace symusic_test_c_score;

    static_assert(!std::is_copy_constructible_v<symusic::OwnedCScore>);
    static_assert(!std::is_copy_assignable_v<symusic::OwnedCScore>);
    static_assert(std::is_nothrow_move_constructible_v<symusic::OwnedCScore>);
    static_assert(std::is_nothrow_move_assignable_v<symusic::OwnedCScore>);
    static_assert(!std::is_convertible_v<symusic::OwnedCScore, bool>);
    static_assert(!CanRvalueGet<symusic::OwnedCScore>);

    SECTION("Default-constructed OwnedCScore is empty") {
        symusic::OwnedCScore empty;
        REQUIRE(!static_cast<bool>(empty));
        REQUIRE(empty.get() == nullptr);
        REQUIRE_THROWS_AS(
            symusic::score_from_c_score<symusic::Tick>(std::move(empty)), std::invalid_argument
        );
    }

    SECTION("from_raw adopts owned score and ignores borrowed score") {
        ReleaseCounter counter;
        SymusicCScore  raw = make_valid_borrowed_tick_score();
        raw.release        = &counting_release;
        raw.private_data   = &counter;

        {
            auto owned = symusic::OwnedCScore::from_raw(std::move(raw));
            REQUIRE(raw.struct_size == 0);
            REQUIRE(raw.release == nullptr);
            REQUIRE(static_cast<bool>(owned));
            REQUIRE(owned.get() != nullptr);

            // Move construction and self-move assignment.
            symusic::OwnedCScore moved(std::move(owned));
            REQUIRE(!static_cast<bool>(owned));
            REQUIRE(owned.get() == nullptr);
            REQUIRE(static_cast<bool>(moved));

            symusic::OwnedCScore* self_ptr = &moved;
            moved                          = std::move(*self_ptr);
            REQUIRE(static_cast<bool>(moved));
            REQUIRE(counter.calls == 0);
        }
        REQUIRE(counter.calls == 1);

        // Non-owned borrowed struct passed to from_raw leaves owner empty and zeroes raw.
        SymusicCScore borrowed = make_valid_borrowed_tick_score();
        auto          adopted  = symusic::OwnedCScore::from_raw(std::move(borrowed));
        REQUIRE(!static_cast<bool>(adopted));
        REQUIRE(adopted.get() == nullptr);
        REQUIRE(borrowed.struct_size == 0);
    }

    SECTION("Move assignment releases previous snapshot") {
        ReleaseCounter c1;
        ReleaseCounter c2;

        SymusicCScore r1 = make_valid_borrowed_tick_score();
        r1.release       = &counting_release;
        r1.private_data  = &c1;

        SymusicCScore r2 = make_valid_borrowed_tick_score();
        r2.release       = &counting_release;
        r2.private_data  = &c2;

        {
            auto o1 = symusic::OwnedCScore::from_raw(std::move(r1));
            auto o2 = symusic::OwnedCScore::from_raw(std::move(r2));
            o1      = std::move(o2);
            REQUIRE(c1.calls == 1);
            REQUIRE(c2.calls == 0);
            REQUIRE(static_cast<bool>(o1));
            REQUIRE(!static_cast<bool>(o2));
        }
        REQUIRE(c2.calls == 1);
    }

    SECTION("release_ownership hands ownership back to C") {
        ReleaseCounter counter;
        SymusicCScore  raw = make_valid_borrowed_tick_score();
        raw.release        = &counting_release;
        raw.private_data   = &counter;

        auto          owned    = symusic::OwnedCScore::from_raw(std::move(raw));
        SymusicCScore detached = std::move(owned).release_ownership();
        REQUIRE(!static_cast<bool>(owned));
        REQUIRE(owned.get() == nullptr);
        REQUIRE(counter.calls == 0);
        REQUIRE(detached.release == &counting_release);

        detached.release(&detached);
        REQUIRE(counter.calls == 1);
        REQUIRE(detached.struct_size == 0);
    }
}

TEST_CASE("C score snapshot round-trips for Tick, Quarter, and Second", "[symusic][c_score]") {
    using namespace symusic_test_c_score;

    SECTION("Tick rich score round-trip, zeroed _pad, and source mutation immunity") {
        auto original = make_rich_score<symusic::Tick>();
        auto snapshot = symusic::to_c_score(original);
        REQUIRE(static_cast<bool>(snapshot));
        const SymusicCScore* raw = snapshot.get();
        REQUIRE(raw != nullptr);
        REQUIRE(raw->struct_size == sizeof(SymusicCScore));
        REQUIRE(raw->abi_version == SYMUSIC_C_ABI_VERSION);
        REQUIRE(raw->flags == 0);
        REQUIRE(raw->tpq == 480);
        REQUIRE(raw->ttype == SYMUSIC_TTYPE_TICK);
        REQUIRE(raw->_pad[0] == 0);
        REQUIRE(raw->_pad[1] == 0);
        REQUIRE(raw->_pad[2] == 0);
        REQUIRE(raw->tracks[0].notes[0]._pad[0] == 0);
        REQUIRE(raw->tracks[0].notes[0]._pad[1] == 0);
        REQUIRE(raw->tracks[0].controls[0]._pad[0] == 0);
        REQUIRE(raw->tracks[0].controls[0]._pad[1] == 0);
        REQUIRE(raw->time_signatures[0]._pad[0] == 0);
        REQUIRE(raw->time_signatures[0]._pad[1] == 0);
        REQUIRE(raw->key_signatures[0]._pad[0] == 0);
        REQUIRE(raw->key_signatures[0]._pad[1] == 0);

        // Mutating original score after snapshot does not affect snapshot.
        auto expected                     = original;
        original.tracks[0].notes[0].pitch = 12;
        original.tracks.clear();

        auto borrowed_copy = symusic::score_from_c_score<symusic::Tick>(*raw);
        REQUIRE(borrowed_copy == expected);
        REQUIRE(static_cast<bool>(snapshot));

        auto consumed_copy = symusic::score_from_c_score<symusic::Tick>(std::move(snapshot));
        REQUIRE(consumed_copy == expected);
        REQUIRE(!static_cast<bool>(snapshot));
    }

    SECTION("Quarter and Second scores with fractional & negative times") {
        auto q_orig = make_rich_score<symusic::Quarter>();
        q_orig.tracks[0].notes.emplace_back(-1.25, 0.75, 72, 88);
        auto q_snap = symusic::to_c_score(q_orig);
        REQUIRE(q_snap.get()->ttype == SYMUSIC_TTYPE_QUARTER);
        REQUIRE(symusic::score_from_c_score<symusic::Quarter>(std::move(q_snap)) == q_orig);

        auto s_orig = make_rich_score<symusic::Second>();
        s_orig.tracks[0].notes.emplace_back(-0.5, 2.125, 55, 77);
        auto s_snap = symusic::to_c_score(s_orig);
        REQUIRE(s_snap.get()->ttype == SYMUSIC_TTYPE_SECOND);
        REQUIRE(symusic::score_from_c_score<symusic::Second>(std::move(s_snap)) == s_orig);
    }

    SECTION("Empty score round-trip") {
        const symusic::Score<symusic::Tick> empty(960);
        auto                                snap = symusic::to_c_score(empty);
        REQUIRE(static_cast<bool>(snap));
        REQUIRE(snap.get()->release != nullptr);
        REQUIRE(snap.get()->private_data == nullptr);
        REQUIRE(symusic::score_from_c_score<symusic::Tick>(std::move(snap)) == empty);
    }
}

TEST_CASE("C score borrowing vs consuming release() contract", "[symusic][c_score]") {
    using namespace symusic_test_c_score;

    SECTION("Borrowing never invokes release() on success or error") {
        ReleaseCounter counter;
        SymusicCScore  c = make_valid_borrowed_tick_score();
        c.release        = &counting_release;
        c.private_data   = &counter;

        auto ok = symusic::score_from_c_score<symusic::Tick>(c);
        REQUIRE(ok.tpq() == 960);
        REQUIRE(counter.calls == 0);

        // Unit mismatch throws without invoking release().
        REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Second>(c), std::invalid_argument);
        REQUIRE(counter.calls == 0);

        c.release(&c);
        REQUIRE(counter.calls == 1);
    }

    SECTION("Consuming OwnedCScore invokes release() exactly once even on validation throw") {
        ReleaseCounter counter;
        SymusicCScore  c = make_valid_borrowed_tick_score();
        c.flags          = 1;   // invalid flags
        c.release        = &counting_release;
        c.private_data   = &counter;

        auto owned = symusic::OwnedCScore::from_raw(std::move(c));
        REQUIRE_THROWS_AS(
            symusic::score_from_c_score<symusic::Tick>(std::move(owned)), std::invalid_argument
        );
        REQUIRE(counter.calls == 1);
        REQUIRE(!static_cast<bool>(owned));
    }
}

TEST_CASE("C score defensive import validation rejects every invalid state", "[symusic][c_score]") {
    using namespace symusic_test_c_score;

    SECTION("Header and ownership invariants") {
        {
            auto c        = make_valid_borrowed_tick_score();
            c.struct_size = sizeof(SymusicCScore) - 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            auto c        = make_valid_borrowed_tick_score();
            c.abi_version = 2;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            auto c  = make_valid_borrowed_tick_score();
            c.flags = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            auto c = make_valid_borrowed_tick_score();
            c.tpq  = 0;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            auto c  = make_valid_borrowed_tick_score();
            c.ttype = 3;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            auto c  = make_valid_borrowed_tick_score();
            c.ttype = SYMUSIC_TTYPE_QUARTER;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            int  dummy     = 0;
            auto c         = make_valid_borrowed_tick_score();
            c.release      = nullptr;
            c.private_data = &dummy;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
    }

    SECTION("Null pointers, misalignment, and multiplication overflow") {
        {
            auto c        = make_valid_borrowed_tick_score();
            c.track_count = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            alignas(SymusicCNote) std::array<std::uint8_t, sizeof(SymusicCNote) + 4> raw_bytes{};
            const auto*                                                              misaligned_note
                = reinterpret_cast<const SymusicCNote*>(raw_bytes.data() + 1);
            SymusicCTrack track{};
            track.notes      = misaligned_note;
            track.note_count = 1;

            auto c        = make_valid_borrowed_tick_score();
            c.tracks      = &track;
            c.track_count = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCNote  note{};
            SymusicCTrack track{};
            track.notes      = &note;
            track.note_count = (std::numeric_limits<std::size_t>::max() / sizeof(SymusicCNote)) + 1;

            auto c        = make_valid_borrowed_tick_score();
            c.tracks      = &track;
            c.track_count = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::overflow_error);
        }
    }

    SECTION("SymusicCTexts offsets, count overflow, null data, and UTF-8 validation") {
        {
            auto c          = make_valid_borrowed_tick_score();
            c.markers.count = std::numeric_limits<std::size_t>::max();
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::overflow_error);
        }
        {
            const SymusicCTimeBits times[1] = {0};
            const std::size_t      offs[2]  = {1, 2};   // utf8_offsets[0] != 0
            const std::uint8_t     data[2]  = {'a', 'b'};
            auto                   c        = make_valid_borrowed_tick_score();
            c.markers                       = {1, times, data, offs};
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            const SymusicCTimeBits times[2] = {0, 0};
            const std::size_t      offs[3]  = {0, 2, 1};   // non-monotonic
            const std::uint8_t     data[2]  = {'a', 'b'};
            auto                   c        = make_valid_borrowed_tick_score();
            c.markers                       = {2, times, data, offs};
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            const SymusicCTimeBits times[1] = {0};
            const std::size_t      offs[2]  = {0, 1};
            auto                   c        = make_valid_borrowed_tick_score();
            c.markers                       = {1, times, nullptr, offs};   // null utf8_data
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            // Splitting a 2-byte UTF-8 char across two items is rejected per item.
            const SymusicCTimeBits times[2] = {0, 0};
            const std::size_t      offs[3]  = {0, 1, 2};
            const std::uint8_t     data[2]  = {0xc3u, 0xa9u};
            auto                   c        = make_valid_borrowed_tick_score();
            c.markers                       = {2, times, data, offs};
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            // Overlong / surrogate / >U+10FFFF UTF-8 sequences rejected.
            const std::vector<std::vector<std::uint8_t>> bad_utf8 = {
                {0xc0u, 0xafu},                 // overlong '/'
                {0xedu, 0xa0u, 0x80u},          // U+D800 surrogate
                {0xf4u, 0x90u, 0x80u, 0x80u},   // > U+10FFFF
                {0x80u},                        // stray continuation
            };
            for (const auto& bytes : bad_utf8) {
                const SymusicCTimeBits times[1] = {0};
                const std::size_t      offs[2]  = {0, bytes.size()};
                auto                   c        = make_valid_borrowed_tick_score();
                c.markers                       = {1, times, bytes.data(), offs};
                REQUIRE_THROWS_AS(
                    symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument
                );
            }
        }
        {
            // Track name null with non-zero length or invalid UTF-8.
            SymusicCTrack track{};
            track.name     = nullptr;
            track.name_len = 3;
            auto c         = make_valid_borrowed_tick_score();
            c.tracks       = &track;
            c.track_count  = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);

            const char bad_name[2] = {static_cast<char>(0xff), 'a'};
            track.name             = bad_name;
            track.name_len         = 2;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
    }

    SECTION("Field ranges and non-finite floats") {
        {
            SymusicCTrack track{};
            track.is_drum = 2;
            auto c        = make_valid_borrowed_tick_score();
            c.tracks      = &track;
            c.track_count = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCTrack track{};
            track.program = 128;
            auto c        = make_valid_borrowed_tick_score();
            c.tracks      = &track;
            c.track_count = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCKeySignature ks{0, 0, 2, {0, 0}};   // minor > 1
            auto                 c = make_valid_borrowed_tick_score();
            c.key_signatures       = &ks;
            c.key_signature_count  = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCKeySignature ks{0, 8, 0, {0, 0}};   // fifths > 7
            auto                 c = make_valid_borrowed_tick_score();
            c.key_signatures       = &ks;
            c.key_signature_count  = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCTimeSignature ts{0, 4, 3, {0, 0}};   // denominator not power of 2
            auto                  c = make_valid_borrowed_tick_score();
            c.time_signatures       = &ts;
            c.time_signature_count  = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCTempo tempo{0, 0};   // mspq <= 0
            auto          c = make_valid_borrowed_tick_score();
            c.tempos        = &tempo;
            c.tempo_count   = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCNote  note{0, symusic_c_time_from_tick(-1), 60, 64, {0, 0}};   // negative dur
            SymusicCTrack track{};
            track.notes      = &note;
            track.note_count = 1;
            auto c           = make_valid_borrowed_tick_score();
            c.tracks         = &track;
            c.track_count    = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCNote  note{0, 0, -1, 64, {0, 0}};   // negative pitch
            SymusicCTrack track{};
            track.notes      = &note;
            track.note_count = 1;
            auto c           = make_valid_borrowed_tick_score();
            c.tracks         = &track;
            c.track_count    = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCControl cc{0, 128, 0, {0, 0}};
            SymusicCTrack   track{};
            track.controls      = &cc;
            track.control_count = 1;
            auto c              = make_valid_borrowed_tick_score();
            c.tracks            = &track;
            c.track_count       = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            SymusicCPitchBend pb{0, 8192};
            SymusicCTrack     track{};
            track.pitch_bends      = &pb;
            track.pitch_bend_count = 1;
            auto c                 = make_valid_borrowed_tick_score();
            c.tracks               = &track;
            c.track_count          = 1;
            REQUIRE_THROWS_AS(symusic::score_from_c_score<symusic::Tick>(c), std::invalid_argument);
        }
        {
            // Non-finite float time rejected for Second scores.
            SymusicCNote note{
                symusic_c_time_from_f32(std::numeric_limits<float>::quiet_NaN()),
                symusic_c_time_from_f32(1.0f),
                60,
                64,
                {0, 0}
            };
            SymusicCTrack track{};
            track.notes      = &note;
            track.note_count = 1;
            auto c           = make_valid_borrowed_tick_score();
            c.ttype          = SYMUSIC_TTYPE_SECOND;
            c.tracks         = &track;
            c.track_count    = 1;
            REQUIRE_THROWS_AS(
                symusic::score_from_c_score<symusic::Second>(c), std::invalid_argument
            );
        }
    }

    SECTION("Export rejects invalid directly-mutated C++ fields and UTF-8") {
        symusic::Score<symusic::Tick> bad_pitch;
        symusic::Track<symusic::Tick> t;
        symusic::Note<symusic::Tick>  n;
        n.pitch = -5;
        t.notes.push_back(n);
        bad_pitch.tracks.push_back(t);
        REQUIRE_THROWS_AS(symusic::to_c_score(bad_pitch), std::invalid_argument);

        symusic::Score<symusic::Tick> bad_utf8;
        symusic::Track<symusic::Tick> t2;
        t2.name = std::string("\xff\xfe", 2);
        bad_utf8.tracks.push_back(t2);
        REQUIRE_THROWS_AS(symusic::to_c_score(bad_utf8), std::invalid_argument);

        symusic::Score<symusic::Second> bad_nan;
        symusic::Track<symusic::Second> t3;
        symusic::Note<symusic::Second>  n3;
        n3.time = std::numeric_limits<float>::infinity();
        t3.notes.push_back(n3);
        bad_nan.tracks.push_back(t3);
        REQUIRE_THROWS_AS(symusic::to_c_score(bad_nan), std::invalid_argument);
    }
}
