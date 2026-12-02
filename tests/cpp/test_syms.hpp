#pragma once

#include <array>
#include <bit>
#include <cstring>
#include <filesystem>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <catch2/catch_all.hpp>

#include "io/syms.h"
#include "symusic.h"

namespace symusic_test_syms {

using namespace symusic;
namespace sf = symusic::detail::syms;

inline Score<Tick> make_sequential_reference_score() {
    Score<Tick> score(480);
    score.tempos.push_back(Tempo<Tick>::from_mspq(0, 500000));
    score.time_signatures.emplace_back(0, 4, 4);
    score.key_signatures.emplace_back(0, -2, true);
    score.markers.emplace_back(480, "\xE2\x99\xAA");

    Track<Tick> track("A", 12, false);
    track.notes.emplace_back(0, 480, 60, 80);
    track.controls.emplace_back(0, 64, 127);
    track.pitch_bends.emplace_back(240, -8192);
    score.tracks.push_back(std::move(track));
    score.tracks.emplace_back("", 127, true);
    return score;
}

inline Score<Tick> make_rich_tick_score() {
    Score<Tick> score(960);
    score.tempos.push_back(Tempo<Tick>::from_mspq(0, 500000));
    score.tempos.push_back(Tempo<Tick>::from_mspq(1920, 400000));
    score.time_signatures.emplace_back(0, 4, 4);
    score.time_signatures.emplace_back(1920, 7, 8);
    score.key_signatures.emplace_back(0, -3, true);
    score.key_signatures.emplace_back(960, 4, false);
    score.markers.emplace_back(0, "");
    score.markers.emplace_back(480, std::string("Intro\0\xE2\x99\xAA", 9));

    Track<Tick> t0("Lead \xC3\xA9 \xF0\x9D\x84\x9E", 12, false);
    t0.notes.emplace_back(-10, 0, 0, 0);
    t0.notes.emplace_back(0, 480, 60, 80);
    t0.notes.emplace_back(480, 240, 127, 127);
    t0.controls.emplace_back(0, 64, 127);
    t0.pitch_bends.emplace_back(120, -8192);
    t0.pitch_bends.emplace_back(240, 8191);
    t0.lyrics.emplace_back(0, "caf\xC3\xA9");
    t0.lyrics.emplace_back(480, "\xE6\xA1\x9C\xE8\x8A\xB1");
    score.tracks.push_back(std::move(t0));

    Track<Tick> t1("", 127, true);
    score.tracks.push_back(std::move(t1));

    Track<Tick> t2("Drums", 0, true);
    t2.notes.emplace_back(960, 120, 36, 100);
    t2.lyrics.emplace_back(960, "");
    score.tracks.push_back(std::move(t2));
    return score;
}

template<typename Int>
inline void patch_le(vec<u8>& buf, const std::size_t off, const Int value) {
    sf::store_le<Int>(buf.data() + off, value);
}

template<sf::RootKind Root, TType T>
void check_roundtrip(const auto& value) {
    const auto wire = sf::encode<Root, T>(value);
    REQUIRE(sf::parse_header(wire).root == Root);
    REQUIRE(sf::decode<Root, T>(wire) == value);
    if constexpr (
        Root == sf::RootKind::TrackList || static_cast<u8>(Root) >= sf::FIRST_EVENT_ROOT
    ) {
        if (value.empty()) { REQUIRE(wire.size() == sf::HEADER_SIZE + sizeof(u64)); }
    }
}

template<TimeEvent E>
void check_event_list(const vec<E>& events) {
    using T = typename E::ttype;
    check_roundtrip<sf::EVENT_ROOT<E>, T>(events);
    check_roundtrip<sf::EVENT_ROOT<E>, T>(vec<E>{});
    const auto wire = sf::encode<sf::EVENT_ROOT<E>, T>(events);
    sf::decode_event_list_in_stored_unit(wire, [&](auto decoded) {
        if constexpr (std::same_as<decltype(decoded), vec<E>>) {
            REQUIRE(decoded == events);
        } else {
            FAIL("decode_event_list_in_stored_unit chose another event type");
        }
    });
}

template<TimeEvent E>
u8 event_root_byte() {
    return sf::encode<sf::EVENT_ROOT<E>, Tick>(vec<E>{}).at(21);
}

template<TType T>
void check_roots(const Score<T>& score) {
    check_roundtrip<sf::RootKind::Track, T>(score.tracks.front());
    check_roundtrip<sf::RootKind::Track, T>(Track<T>{});
    check_roundtrip<sf::RootKind::TrackList, T>(score.tracks);
    check_roundtrip<sf::RootKind::TrackList, T>(vec<Track<T>>{});
    check_event_list(score.tracks.front().notes);
    check_event_list(score.tracks.front().controls);
    check_event_list(score.tracks.front().pitch_bends);
    check_event_list(score.tempos);
    check_event_list(score.time_signatures);
    check_event_list(score.key_signatures);
    check_event_list(vec<Pedal<T>>{{0, 1}, {2, 0}});
    check_event_list(score.markers);
}

template<TimeEvent E>
void reject_event_field(const E& event, std::size_t offset, auto value, std::string_view field) {
    using T             = typename E::ttype;
    constexpr auto root = sf::EVENT_ROOT<E>;
    auto           wire = sf::encode<root, T>(vec<E>{event});
    patch_le(wire, sf::HEADER_SIZE + sizeof(u64) + offset, value);
    CHECK_THROWS_AS((sf::decode<root, T>(wire)), std::invalid_argument);
    CHECK_THROWS_WITH(
        (sf::decode<root, T>(wire)), Catch::Matchers::ContainsSubstring(std::string(field))
    );
}

}   // namespace symusic_test_syms

TEST_CASE("SYMS matches the 208-byte sequential reference", "[symusic][format]") {
    using namespace symusic_test_syms;
    static_assert(symusic::SYMS_VERSION == 1);

    const auto expected = std::to_array<u8>({
        0x53, 0x59, 0x4d, 0x53,                           // magic
        0x01, 0x00, 0x00, 0x00,                           // version
        0xd0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // total_size
        0xe0, 0x01, 0x00, 0x00,                           // ticks_per_quarter
        0x00,                                             // ttype
        0x00,                                             // root_kind
        0x00, 0x00,                                       // padding
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // tempos count
        0x00, 0x00, 0x00, 0x00,                           // time
        0x20, 0xa1, 0x07, 0x00,                           // mspq
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // time_signatures count
        0x00, 0x00, 0x00, 0x00,                           // time
        0x04,                                             // numerator
        0x04,                                             // denominator
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // key_signatures count
        0x00, 0x00, 0x00, 0x00,                           // time
        0xfe,                                             // fifths
        0x01,                                             // minor
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // markers count
        0xe0, 0x01, 0x00, 0x00,                           // time
        0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // text length
        0xe2, 0x99, 0xaa,                                 // text
        0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // tracks count
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // name length
        0x41,                                             // name
        0x0c,                                             // program
        0x00,                                             // is_drum
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // notes count
        0x00, 0x00, 0x00, 0x00,                           // time
        0xe0, 0x01, 0x00, 0x00,                           // duration
        0x3c,                                             // pitch
        0x50,                                             // velocity
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // controls count
        0x00, 0x00, 0x00, 0x00,                           // time
        0x40,                                             // number
        0x7f,                                             // value
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // pitch_bends count
        0xf0, 0x00, 0x00, 0x00,                           // time
        0x00, 0xe0, 0xff, 0xff,                           // value
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // lyrics count
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // name length
        0x7f,                                             // program
        0x01,                                             // is_drum
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // notes count
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // controls count
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // pitch_bends count
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   // lyrics count
    });
    static_assert(expected.size() == 208);

    const Score<Tick> score = make_sequential_reference_score();
    const vec<u8>     wire  = score.to_bytes();
    REQUIRE(wire == vec<u8>(expected.begin(), expected.end()));
    REQUIRE(Score<Tick>::from_bytes(expected) == score);
    // Unaligned input span (offset by 1 byte) must also decode identically.
    vec<u8> unaligned(wire.size() + 1, 0xAA);
    std::memcpy(unaligned.data() + 1, wire.data(), wire.size());
    REQUIRE(Score<Tick>::from_bytes(std::span<const u8>(unaligned).subspan(1)) == score);
}

TEST_CASE("SYMS round-trips all roots and units", "[symusic][format]") {
    using namespace symusic_test_syms;

    const auto t_score = make_rich_tick_score();
    const auto q_score = t_score.to<Quarter>();
    const auto s_score = t_score.to<Second>();
    const auto t_wire  = t_score.to_bytes();
    const auto q_wire  = q_score.to_bytes();
    const auto s_wire  = s_score.to_bytes();

    // Same-unit round-trips & determinism.
    REQUIRE(Score<Tick>::from_bytes(t_wire) == t_score);
    REQUIRE(Score<Quarter>::from_bytes(q_wire) == q_score);
    REQUIRE(Score<Second>::from_bytes(s_wire) == s_score);
    REQUIRE(Score<Tick>::from_bytes(t_wire).to_bytes() == t_wire);

    // Cross-unit conversion goes through Score<WireT>::to<TargetT>().
    REQUIRE(Score<Quarter>::from_bytes(t_wire) == t_score.to<Quarter>());
    REQUIRE(Score<Second>::from_bytes(t_wire) == t_score.to<Second>());
    REQUIRE(Score<Tick>::from_bytes(q_wire) == q_score.to<Tick>());
    REQUIRE(Score<Second>::from_bytes(q_wire) == q_score.to<Second>());
    REQUIRE(Score<Tick>::from_bytes(s_wire) == s_score.to<Tick>());
    REQUIRE(Score<Quarter>::from_bytes(s_wire) == s_score.to<Quarter>());

    // Empty score round-trip.
    const Score<Tick> empty(960);
    REQUIRE(Score<Tick>::from_bytes(empty.to_bytes()) == empty);

    // -0.0f duration is accepted on float units.
    Score<Quarter> neg_zero_score(480);
    Track<Quarter> nz_tr("nz", 0, false);
    nz_tr.notes.emplace_back(0.0, -0.0, 60, 80);
    neg_zero_score.tracks.push_back(std::move(nz_tr));
    REQUIRE(Score<Quarter>::from_bytes(neg_zero_score.to_bytes()) == neg_zero_score);

    check_roots(t_score);
    check_roots(q_score);
    check_roots(s_score);
}

TEST_CASE("SYMS validates the header", "[symusic][format]") {
    using namespace symusic_test_syms;
    const auto valid  = make_sequential_reference_score().to_bytes();
    const auto reject = [&](std::size_t offset, auto value, std::string_view field) {
        auto wire = valid;
        patch_le(wire, offset, value);
        CHECK_THROWS_AS(sf::parse_header(wire), std::invalid_argument);
        CHECK_THROWS_WITH(
            sf::parse_header(wire), Catch::Matchers::ContainsSubstring(std::string(field))
        );
    };

    SECTION("minimum size") {
        CHECK_THROWS_WITH(
            sf::parse_header(std::span<const u8>(valid).first(23)),
            Catch::Matchers::ContainsSubstring("header is truncated")
        );
    }
    SECTION("magic") { reject(3, u8{'Z'}, "magic"); }
    SECTION("version") {
        for (const u32 version : {0U, 2U, 99U}) {
            auto wire = valid;
            patch_le(wire, 4, version);
            CHECK_THROWS_AS(sf::parse_header(wire), std::invalid_argument);
            CHECK_THROWS_WITH(
                sf::parse_header(wire),
                Catch::Matchers::ContainsSubstring("expected 1")
                    && Catch::Matchers::ContainsSubstring("got " + std::to_string(version))
            );
        }
    }
    SECTION("total_size") { reject(8, static_cast<u64>(valid.size() - 1), "total_size"); }
    SECTION("padding") {
        reject(22, u8{1}, "padding");
        reject(23, u8{1}, "padding");
    }
    SECTION("ttype") { reject(20, u8{3}, "ttype"); }
    SECTION("root_kind") { reject(21, u8{11}, "root_kind"); }
    SECTION("requested root") {
        const auto wire = sf::encode<sf::RootKind::Track, Tick>(Track<Tick>{});
        CHECK_THROWS_AS(Score<Tick>::from_bytes(wire), std::invalid_argument);
        CHECK_THROWS_WITH(
            Score<Tick>::from_bytes(wire), Catch::Matchers::ContainsSubstring("root_kind mismatch")
        );
    }
    SECTION("requested unit") {
        CHECK_THROWS_AS((sf::decode<sf::RootKind::Score, Quarter>(valid)), std::invalid_argument);
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::Score, Quarter>(valid)),
            Catch::Matchers::ContainsSubstring("ttype mismatch")
        );
    }
    SECTION("Score ticks_per_quarter") {
        for (const i32 tpq : {0, -1, std::numeric_limits<i32>::min()}) { reject(16, tpq, "tpq"); }
    }
    SECTION("non-Score ticks_per_quarter") {
        auto wire = sf::encode<sf::RootKind::Track, Tick>(Track<Tick>{});
        patch_le(wire, 16, i32{480});
        CHECK_THROWS_AS(sf::parse_header(wire), std::invalid_argument);
        CHECK_THROWS_WITH(
            sf::parse_header(wire), Catch::Matchers::ContainsSubstring("ticks_per_quarter")
        );
    }
}

TEST_CASE("SYMS validates body bounds", "[symusic][format]") {
    using namespace symusic_test_syms;
    const auto valid = make_sequential_reference_score().to_bytes();

    SECTION("proper prefixes") {
        for (std::size_t size = 0; size < valid.size(); ++size) {
            CAPTURE(size);
            const auto prefix = std::span<const u8>(valid).first(size);
            REQUIRE_THROWS_AS(Score<Tick>::from_bytes(prefix), std::invalid_argument);
            if (size >= sf::HEADER_SIZE) {
                vec<u8> wire = valid;
                patch_le(wire, 8, static_cast<u64>(size));
                REQUIRE_THROWS_AS(
                    Score<Tick>::from_bytes(std::span<const u8>(wire).first(size)),
                    std::invalid_argument
                );
            }
        }
    }
    SECTION("scalar read") {
        auto       wire   = valid;
        const auto prefix = std::span<const u8>(wire).first(sf::HEADER_SIZE + 7);
        patch_le(wire, 8, static_cast<u64>(prefix.size()));
        CHECK_THROWS_WITH(
            Score<Tick>::from_bytes(prefix),
            Catch::Matchers::ContainsSubstring("truncated in tempos")
        );
    }
    SECTION("string read") {
        auto       wire   = sf::encode<sf::RootKind::Track, Tick>(Track<Tick>{"A"});
        const auto prefix = std::span<const u8>(wire).first(sf::HEADER_SIZE + sizeof(u64));
        patch_le(wire, 8, static_cast<u64>(prefix.size()));
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::Track, Tick>(prefix)),
            Catch::Matchers::ContainsSubstring("truncated in track name")
        );
    }
    SECTION("event count") {
        auto wire = sf::encode<sf::RootKind::Note, Tick>(vec<Note<Tick>>{});
        patch_le(wire, sf::HEADER_SIZE, std::numeric_limits<u64>::max());
        CHECK_THROWS_AS((sf::decode<sf::RootKind::Note, Tick>(wire)), std::invalid_argument);
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::Note, Tick>(wire)),
            Catch::Matchers::ContainsSubstring("events count")
        );
    }
    SECTION("text count") {
        auto wire = sf::encode<sf::RootKind::TextEvent, Tick>(vec<TextEvent<Tick>>{{0, ""}});
        wire.resize(wire.size() - 1);
        patch_le(wire, 8, static_cast<u64>(wire.size()));
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::TextEvent, Tick>(wire)),
            Catch::Matchers::ContainsSubstring("events count")
        );
    }
    SECTION("track count") {
        auto wire = sf::encode<sf::RootKind::TrackList, Tick>(vec<Track<Tick>>{});
        patch_le(wire, sf::HEADER_SIZE, std::numeric_limits<u64>::max());
        CHECK_THROWS_AS((sf::decode<sf::RootKind::TrackList, Tick>(wire)), std::invalid_argument);
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::TrackList, Tick>(wire)),
            Catch::Matchers::ContainsSubstring("tracks count")
        );
    }
    SECTION("trailing bytes") {
        auto wire = valid;
        wire.push_back(0);
        patch_le(wire, 8, static_cast<u64>(wire.size()));
        CHECK_THROWS_AS(Score<Tick>::from_bytes(wire), std::invalid_argument);
        CHECK_THROWS_WITH(
            Score<Tick>::from_bytes(wire), Catch::Matchers::ContainsSubstring("trailing bytes")
        );
    }
}

TEST_CASE("SYMS validates field values", "[symusic][format]") {
    using namespace symusic_test_syms;

    SECTION("UTF-8") {
        auto wire = sf::encode<sf::RootKind::Track, Tick>(Track<Tick>{"A"});
        patch_le(wire, sf::HEADER_SIZE + sizeof(u64), u8{0xff});
        CHECK_THROWS_AS((sf::decode<sf::RootKind::Track, Tick>(wire)), std::invalid_argument);
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::Track, Tick>(wire)),
            Catch::Matchers::ContainsSubstring("track name is not valid UTF-8")
        );

        for (const std::string_view text : {"\xC3\xA9", "\xE2\x99\xAA", "\xF0\x9D\x84\x9E"}) {
            const auto valid = sf::encode<sf::RootKind::TextEvent, Tick>(
                vec<TextEvent<Tick>>{{0, std::string(text)}}
            );
            for (std::size_t split = 1; split < text.size(); ++split) {
                auto bytes = valid;
                bytes.resize(bytes.size() - text.size() + split);
                patch_le(bytes, 8, static_cast<u64>(bytes.size()));
                patch_le(
                    bytes, sf::HEADER_SIZE + sizeof(u64) + sizeof(i32), static_cast<u64>(split)
                );
                CHECK_THROWS_WITH(
                    (sf::decode<sf::RootKind::TextEvent, Tick>(bytes)),
                    Catch::Matchers::ContainsSubstring("text is not valid UTF-8")
                );
            }
        }
    }
    SECTION("is_drum") {
        auto wire = sf::encode<sf::RootKind::Track, Tick>(Track<Tick>{});
        patch_le(wire, sf::HEADER_SIZE + sizeof(u64) + sizeof(u8), u8{2});
        CHECK_THROWS_AS((sf::decode<sf::RootKind::Track, Tick>(wire)), std::invalid_argument);
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::Track, Tick>(wire)),
            Catch::Matchers::ContainsSubstring("is_drum")
        );
    }
    SECTION("minor") { reject_event_field(KeySignature<Tick>{0, -2, true}, 5, u8{2}, "minor"); }
    SECTION("program") {
        auto wire = sf::encode<sf::RootKind::Track, Tick>(Track<Tick>{});
        patch_le(wire, sf::HEADER_SIZE + sizeof(u64), u8{128});
        CHECK_THROWS_AS((sf::decode<sf::RootKind::Track, Tick>(wire)), std::invalid_argument);
        CHECK_THROWS_WITH(
            (sf::decode<sf::RootKind::Track, Tick>(wire)),
            Catch::Matchers::ContainsSubstring("program")
        );
    }
    SECTION("event domains") {
        const Note<Tick> note{0, 10, 60, 80};
        reject_event_field(note, 4, i32{-1}, "duration");
        reject_event_field(note, 8, i8{-1}, "pitch");
        reject_event_field(note, 9, i8{-1}, "velocity");
        reject_event_field(Tempo<Tick>::from_mspq(0, 500000), 4, i32{0}, "mspq");
        reject_event_field(ControlChange<Tick>{0, 64, 127}, 4, u8{128}, "number");
        reject_event_field(ControlChange<Tick>{0, 64, 127}, 5, u8{128}, "value");
        reject_event_field(PitchBend<Tick>{0, 0}, 4, i32{8192}, "value");
        reject_event_field(TimeSignature<Tick>{0, 4, 4}, 4, u8{0}, "numerator");
        reject_event_field(TimeSignature<Tick>{0, 4, 4}, 5, u8{3}, "denominator");
        reject_event_field(KeySignature<Tick>{0, 0, false}, 4, i8{8}, "fifths");
        reject_event_field(Pedal<Tick>{0, 10}, 4, i32{-1}, "duration");

        for (const f32 value :
             {std::numeric_limits<f32>::quiet_NaN(),
              std::numeric_limits<f32>::infinity(),
              -std::numeric_limits<f32>::infinity()}) {
            reject_event_field(Note<Quarter>{0, 1, 60, 80}, 0, std::bit_cast<u32>(value), "time");
            reject_event_field(TextEvent<Quarter>{0, "text"}, 0, std::bit_cast<u32>(value), "time");
        }
        reject_event_field(Note<Quarter>{0, 1, 60, 80}, 4, std::bit_cast<u32>(-0.25f), "duration");
    }
    SECTION("encoding invalid fields") {
        Score<Tick> bad_utf8(480);
        bad_utf8.tracks.emplace_back(std::string("\xFF", 1), 0, false);
        REQUIRE_THROWS_AS(bad_utf8.to_bytes(), std::invalid_argument);
        Score<Tick> bad_pitch(480);
        bad_pitch.tracks.emplace_back("p", 0, false);
        bad_pitch.tracks[0].notes.emplace_back(0, 10, 60, 80);
        bad_pitch.tracks[0].notes[0].pitch = -5;
        REQUIRE_THROWS_AS(bad_pitch.to_bytes(), std::invalid_argument);
    }
}

TEST_CASE("SYMS round-trips real MIDI fixture", "[symusic][format]") {
    using namespace symusic_test_syms;
    namespace fs          = std::filesystem;
    const fs::path sample = fs::path("testcases") / "One_track_MIDIs" / "Maestro_6.mid";
    if (!fs::exists(sample)) { SKIP("Maestro_6.mid not present in working directory"); }
    const Score<Tick> score = Score<Tick>::read_midi(sample);
    const vec<u8>     wire  = score.to_bytes();
    REQUIRE(Score<Tick>::from_bytes(wire) == score);
    REQUIRE(Score<Quarter>::from_bytes(wire) == score.to<Quarter>());
}

TEST_CASE("SYMS root_kind wire values are fixed", "[symusic][format]") {
    using namespace symusic_test_syms;
    CHECK(make_sequential_reference_score().to_bytes().at(21) == 0);
    CHECK(sf::encode<sf::RootKind::Track, Tick>(Track<Tick>{}).at(21) == 1);
    CHECK(sf::encode<sf::RootKind::TrackList, Tick>(vec<Track<Tick>>{}).at(21) == 2);
    CHECK(event_root_byte<Note<Tick>>() == 3);
    CHECK(event_root_byte<ControlChange<Tick>>() == 4);
    CHECK(event_root_byte<PitchBend<Tick>>() == 5);
    CHECK(event_root_byte<Tempo<Tick>>() == 6);
    CHECK(event_root_byte<TimeSignature<Tick>>() == 7);
    CHECK(event_root_byte<KeySignature<Tick>>() == 8);
    CHECK(event_root_byte<Pedal<Tick>>() == 9);
    CHECK(event_root_byte<TextEvent<Tick>>() == 10);
}
