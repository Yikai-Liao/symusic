#pragma once

#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_all.hpp>

#include "io/syms.h"
#include "symusic.h"

namespace symusic_test_syms {

using namespace symusic;
namespace sf = symusic::detail::syms;

inline Score<Tick> make_worked_example_score() {
    Score<Tick> score(480);
    Track<Tick> tr("Piano", 0, false);
    tr.notes.emplace_back(0, 480, 60, 80);
    tr.notes.emplace_back(480, 240, 64, 96);
    tr.lyrics.emplace_back(
        0,
        "\xE2\x99\xAA"
        "la"
    );
    score.tracks.push_back(std::move(tr));
    score.tempos.push_back(Tempo<Tick>::from_mspq(0, 500000));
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
    // Odd count (3 notes -> 36 B) exercises the 4-byte alignment gap after SEC_NOTE.
    t0.notes.emplace_back(-10, 0, 0, 0);
    t0.notes.emplace_back(0, 480, 60, 80);
    t0.notes.emplace_back(480, 240, 127, 127);
    t0.controls.emplace_back(0, 64, 127);
    t0.pitch_bends.emplace_back(120, -8192);
    t0.pitch_bends.emplace_back(240, 8191);
    t0.lyrics.emplace_back(0, "caf\xC3\xA9");
    t0.lyrics.emplace_back(480, "\xE6\xA1\x9C\xE8\x8A\xB1");
    score.tracks.push_back(std::move(t0));

    // Second track with empty name and empty event lists exercises non-zero empty range/string
    // offsets.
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

inline vec<u8> encode_track_bytes(const Track<Tick>& tr) {
    const auto layout = sf::plan_track<Tick>(tr);
    vec<u8>    out(layout.total_size);
    sf::write_track<Tick>(tr, layout, out);
    return out;
}

}   // namespace symusic_test_syms

TEST_CASE("SYMS matches the 506-byte worked hex example byte-for-byte", "[symusic][format]") {
    using namespace symusic_test_syms;
    static_assert(symusic::SYMS_VERSION == 1);

    // Exact 506-byte canonical encoding of the reference score (docs/design/syms.md).
    const std::array<u8, 506> expected{
        0x53, 0x59, 0x4d, 0x53, 0x01, 0x00, 0x00, 0x00, 0xfa, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0xe0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x01, 0x00, 0x50, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x58, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x60, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0xb8, 0x01,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04,
        0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x06, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0xd0, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x08, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a,
        0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0xd8, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x00, 0xf0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xe0, 0x01, 0x00, 0x00, 0x3c, 0x50,
        0x00, 0x00, 0xe0, 0x01, 0x00, 0x00, 0xf0, 0x00, 0x00, 0x00, 0x40, 0x60, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x20, 0xa1, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x50, 0x69, 0x61, 0x6e, 0x6f, 0xe2, 0x99, 0xaa, 0x6c, 0x61,
    };

    const Score<Tick> score = make_worked_example_score();
    const vec<u8>     wire  = score.to_bytes();
    REQUIRE(wire.size() == expected.size());
    REQUIRE(std::memcmp(wire.data(), expected.data(), expected.size()) == 0);
    REQUIRE(Score<Tick>::from_bytes(wire) == score);
    // Unaligned input span (offset by 1 byte) must also decode identically.
    vec<u8> unaligned(wire.size() + 1, 0xAA);
    std::memcpy(unaligned.data() + 1, wire.data(), wire.size());
    REQUIRE(
        Score<Tick>::from_bytes(std::span<const u8>(unaligned.data() + 1, wire.size())) == score
    );
}

TEST_CASE(
    "SYMS round-trips all units, cross-unit conversion, and all 5 root kinds", "[symusic][format]"
) {
    using namespace symusic_test_syms;

    const Score<Tick>    t_score = make_rich_tick_score();
    const Score<Quarter> q_score = t_score.to<Quarter>();
    const Score<Second>  s_score = t_score.to<Second>();

    const vec<u8> t_wire = t_score.to_bytes();
    const vec<u8> q_wire = q_score.to_bytes();
    const vec<u8> s_wire = s_score.to_bytes();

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

    // Track root (non-empty and empty).
    {
        const vec<u8> b = encode_track_bytes(t_score.tracks[0]);
        REQUIRE(sf::decode_track_exact<Tick>(b) == t_score.tracks[0]);
        const Track<Tick> empty_tr;
        REQUIRE(sf::decode_track_exact<Tick>(encode_track_bytes(empty_tr)) == empty_tr);
    }

    // TrackList root (non-empty and empty).
    {
        const auto layout = sf::plan_track_range<Tick>(t_score.tracks);
        vec<u8>    b(layout.total_size);
        sf::write_track_range<Tick>(t_score.tracks, sf::RootKind::TrackList, layout, b);
        REQUIRE(sf::decode_track_list_exact<Tick>(b) == t_score.tracks);

        const vec<Track<Tick>> empty_tracks;
        const auto             el = sf::plan_track_range<Tick>(empty_tracks);
        vec<u8>                eb(el.total_size);
        sf::write_track_range<Tick>(empty_tracks, sf::RootKind::TrackList, el, eb);
        REQUIRE(eb.size() == sf::HEADER_SIZE + 6 * sf::DIR_ENTRY_SIZE);
        REQUIRE(sf::decode_track_list_exact<Tick>(eb).empty());
    }

    // NumericEventList root (all 7 numeric kinds, including Pedal, non-empty and empty).
    auto check_numeric_list = [](const auto& items) {
        using E           = typename std::decay_t<decltype(items)>::value_type;
        const auto layout = sf::plan_numeric_event_list<E>(items);
        vec<u8>    b(layout.total_size);
        sf::write_numeric_event_list<E>(items, layout, b);
        REQUIRE(sf::inspect_numeric_list_kind(b) == sf::EVENT_SECTION_KIND<E>);
        REQUIRE(sf::decode_numeric_event_list_exact<E>(b) == items);

        const vec<E> empty_items;
        const auto   el = sf::plan_numeric_event_list<E>(empty_items);
        vec<u8>      eb(el.total_size);
        sf::write_numeric_event_list<E>(empty_items, el, eb);
        REQUIRE(eb.size() == sf::HEADER_SIZE + sf::DIR_ENTRY_SIZE);
        REQUIRE(sf::inspect_numeric_list_kind(eb) == sf::EVENT_SECTION_KIND<E>);
        REQUIRE(sf::decode_numeric_event_list_exact<E>(eb).empty());
    };
    check_numeric_list(t_score.tracks[0].notes);
    check_numeric_list(t_score.tracks[0].controls);
    check_numeric_list(t_score.tracks[0].pitch_bends);
    check_numeric_list(t_score.tempos);
    check_numeric_list(t_score.time_signatures);
    check_numeric_list(t_score.key_signatures);
    check_numeric_list(vec<Pedal<Tick>>{Pedal<Tick>(0, 480), Pedal<Tick>(960, 0)});

    // TextEventList root (non-empty and empty).
    {
        const auto layout = sf::plan_text_event_list<Tick>(t_score.markers);
        vec<u8>    b(layout.total_size);
        sf::write_text_event_list<Tick>(t_score.markers, layout, b);
        REQUIRE(sf::decode_text_event_list_exact<Tick>(b) == t_score.markers);

        const vec<TextEvent<Tick>> empty_text;
        const auto                 el = sf::plan_text_event_list<Tick>(empty_text);
        vec<u8>                    eb(el.total_size);
        sf::write_text_event_list<Tick>(empty_text, el, eb);
        REQUIRE(eb.size() == sf::HEADER_SIZE + 2 * sf::DIR_ENTRY_SIZE);
        REQUIRE(sf::decode_text_event_list_exact<Tick>(eb).empty());
    }
}

TEST_CASE("SYMS rejects every malformed-buffer violation", "[symusic][format]") {
    using namespace symusic_test_syms;

    const vec<u8> base_wire = make_worked_example_score().to_bytes();
    const vec<u8> rich_wire = make_rich_tick_score().to_bytes();

    const auto dir    = [](std::size_t i) { return sf::HEADER_SIZE + i * sf::DIR_ENTRY_SIZE; };
    const auto offset = [&](const vec<u8>& bytes, std::size_t i) {
        return static_cast<std::size_t>(sf::load_le<u64>(bytes.data() + dir(i) + 8));
    };
    const auto reject = [&](vec<u8> bytes, std::size_t at, auto value) {
        CAPTURE(at, +value);
        patch_le(bytes, at, value);
        REQUIRE_THROWS_AS(Score<Tick>::from_bytes(bytes), std::invalid_argument);
    };

    SECTION("Header validation rules") {
        REQUIRE_THROWS_AS(Score<Tick>::from_bytes({}), std::invalid_argument);
        REQUIRE_THROWS_AS(
            Score<Tick>::from_bytes(std::span<const u8>(base_wire.data(), 31)),
            std::invalid_argument
        );
        reject(base_wire, 3, u8{'Z'});
        for (const u32 bad_version : {u32{0}, u32{2}, u32{99}}) {
            auto bytes = base_wire;
            patch_le(bytes, 4, bad_version);
            REQUIRE_THROWS_WITH(
                Score<Tick>::from_bytes(bytes),
                Catch::Matchers::ContainsSubstring("expected 1")
                    && Catch::Matchers::ContainsSubstring("got " + std::to_string(bad_version))
            );
        }
        reject(base_wire, 8, static_cast<u64>(base_wire.size() - 1));
        for (std::size_t i = 24; i < 32; ++i) { reject(base_wire, i, u8{1}); }
        reject(base_wire, 20, u8{3});
        reject(base_wire, 21, u8{5});
        reject(base_wire, 22, u16{9});
        for (const i32 tpq : {0, -1, std::numeric_limits<i32>::min()}) {
            reject(base_wire, 16, tpq);
        }

        auto track = encode_track_bytes(make_worked_example_score().tracks[0]);
        REQUIRE_THROWS_AS(Score<Tick>::from_bytes(track), std::invalid_argument);
        patch_le(track, 16, i32{480});
        REQUIRE_THROWS_WITH(
            Score<Tick>::from_bytes(track), Catch::Matchers::ContainsSubstring("root_kind")
        );
        REQUIRE_THROWS_AS(sf::decode_track_exact<Tick>(track), std::invalid_argument);

        auto truncated = base_wire;
        truncated.resize(dir(10) - 1);
        patch_le(truncated, 8, static_cast<u64>(truncated.size()));
        REQUIRE_THROWS_WITH(
            Score<Tick>::from_bytes(truncated), Catch::Matchers::ContainsSubstring("directory")
        );
    }

    SECTION("Directory, canonical section offsets, alignment gap, and overflow rules") {
        reject(base_wire, dir(2), static_cast<u16>(sf::SectionKind::Control));
        reject(base_wire, dir(2) + 2, u16{16});
        reject(base_wire, dir(0) + 5, u8{0xFF});
        reject(base_wire, dir(3) + 8, u64{0x01D0});
        reject(base_wire, dir(2) + 8, u64{0x01B0});
        reject(base_wire, dir(9) + 8, u64{0x01F8});

        Score<Tick> odd_score(480);
        odd_score.tracks.emplace_back("A", 0, false);
        odd_score.tracks[0].notes.emplace_back(0, 120, 60, 80);
        odd_score.tempos.push_back(Tempo<Tick>::from_mspq(0, 500000));
        const auto odd_wire = odd_score.to_bytes();
        const auto note_end = offset(odd_wire, 2) + sf::NOTE_RECORD_SIZE;
        REQUIRE(offset(odd_wire, 5) == note_end + 4);
        reject(odd_wire, note_end + 2, u8{1});

        for (const u64 count : {u64{11}, std::numeric_limits<u64>::max()}) {
            auto bytes = base_wire;
            patch_le(bytes, dir(count == 11 ? 9 : 2) + 16, count);
            REQUIRE_THROWS_WITH(
                Score<Tick>::from_bytes(bytes),
                Catch::Matchers::ContainsSubstring("extends past buffer")
            );
        }

        auto trailing = base_wire;
        trailing.push_back(0);
        reject(trailing, 8, static_cast<u64>(trailing.size()));

        auto score = Score<Tick>(480).to_bytes();
        score.resize(score.size() + sf::SCORE_RECORD_SIZE);
        patch_le(score, 8, static_cast<u64>(score.size()));
        reject(score, dir(0) + 16, u64{2});

        auto track = encode_track_bytes(Track<Tick>{});
        patch_le(track, dir(0) + 8, u64{0});
        patch_le(track, dir(0) + 16, u64{0});
        track.resize(dir(6));
        patch_le(track, 8, static_cast<u64>(track.size()));
        REQUIRE_THROWS_AS(sf::decode_track_exact<Tick>(track), std::invalid_argument);
    }

    SECTION("Canonical range and string tiling rules") {
        const auto second_track = offset(rich_wire, 1) + sf::TRACK_RECORD_SIZE;
        REQUIRE(sf::load_le<u64>(rich_wire.data() + second_track + 24) == 3);
        reject(rich_wire, second_track + 24, u64{0});
        const auto notes_count = offset(base_wire, 1) + 32;
        reject(base_wire, notes_count, u64{1});
        reject(base_wire, notes_count, u64{3});
        REQUIRE(sf::load_le<u64>(rich_wire.data() + second_track) > 0);
        reject(rich_wire, second_track, u64{0});
        const auto lyric_length = offset(base_wire, 8) + 16;
        reject(base_wire, lyric_length, u64{4});
        reject(base_wire, lyric_length, u64{6});
        reject(base_wire, offset(base_wire, 9), u8{0xFF});

        for (const std::string_view text : {"\xC3\xA9", "\xE2\x99\xAA", "\xF0\x9D\x84\x9E"}) {
            const vec<TextEvent<Tick>> events{{0, std::string(text)}, {10, ""}};
            const auto                 layout = sf::plan_text_event_list<Tick>(events);
            vec<u8>                    wire(layout.total_size);
            sf::write_text_event_list<Tick>(events, layout, wire);
            const auto first = offset(wire, 0);
            for (u64 split = 1; split < text.size(); ++split) {
                auto bytes = wire;
                patch_le(bytes, first + 16, split);
                patch_le(bytes, first + 24 + 8, split);
                patch_le(bytes, first + 24 + 16, text.size() - split);
                REQUIRE_THROWS_AS(
                    sf::decode_text_event_list_exact<Tick>(bytes), std::invalid_argument
                );
            }
        }
    }

    SECTION("Record padding and domain field validation rules") {
        const auto track = offset(base_wire, 1);
        reject(base_wire, track + 20, u8{1});
        reject(base_wire, track + 16, u8{128});
        reject(base_wire, track + 17, u8{2});
        auto bad_program_and_text = base_wire;
        patch_le(bad_program_and_text, track + 16, u8{128});
        patch_le(bad_program_and_text, offset(base_wire, 8) + 5, u8{1});
        REQUIRE_THROWS_WITH(
            Score<Tick>::from_bytes(bad_program_and_text),
            Catch::Matchers::ContainsSubstring("program")
        );
        reject(base_wire, offset(base_wire, 8) + 5, u8{1});
        const auto note = offset(base_wire, 2);
        reject(base_wire, note + 10, u8{1});
        reject(base_wire, note + 4, i32{-1});
        reject(base_wire, note + 8, i8{-1});
        reject(base_wire, note + 9, i8{-1});
        reject(base_wire, offset(base_wire, 5) + 4, i32{0});
        const auto control = offset(rich_wire, 3);
        reject(rich_wire, control + 6, u8{1});
        reject(rich_wire, control + 4, u8{128});
        reject(rich_wire, control + 5, u8{128});
        reject(rich_wire, offset(rich_wire, 4) + 4, i32{8192});
        const auto meter = offset(rich_wire, 6);
        reject(rich_wire, meter + 6, u8{1});
        reject(rich_wire, meter + 4, u8{0});
        reject(rich_wire, meter + 5, u8{3});
        const auto key = offset(rich_wire, 7);
        reject(rich_wire, key + 6, u8{1});
        reject(rich_wire, key + 4, u8{8});
        reject(rich_wire, key + 5, u8{2});

        const vec<Pedal<Tick>> pedals{Pedal<Tick>(0, 10)};
        const auto             layout = sf::plan_numeric_event_list<Pedal<Tick>>(pedals);
        vec<u8>                pedal_wire(layout.total_size);
        sf::write_numeric_event_list<Pedal<Tick>>(pedals, layout, pedal_wire);
        patch_le(pedal_wire, offset(pedal_wire, 0) + 4, i32{-1});
        REQUIRE_THROWS_AS(
            sf::decode_numeric_event_list_exact<Pedal<Tick>>(pedal_wire), std::invalid_argument
        );

        const auto quarter_wire   = make_worked_example_score().to<Quarter>().to_bytes();
        const auto quarter_note   = offset(quarter_wire, 2);
        const auto text           = offset(quarter_wire, 8);
        const auto reject_quarter = [&](std::size_t at, f32 value) {
            auto bytes = quarter_wire;
            patch_le(bytes, at, std::bit_cast<u32>(value));
            REQUIRE_THROWS_AS(Score<Quarter>::from_bytes(bytes), std::invalid_argument);
        };
        for (const f32 value :
             {std::numeric_limits<f32>::quiet_NaN(),
              std::numeric_limits<f32>::infinity(),
              -std::numeric_limits<f32>::infinity()}) {
            reject_quarter(quarter_note, value);
            reject_quarter(text, value);
        }
        reject_quarter(quarter_note + 4, -0.25f);
        auto bad_text_and_note = quarter_wire;
        patch_le(
            bad_text_and_note, text, std::bit_cast<u32>(std::numeric_limits<f32>::quiet_NaN())
        );
        patch_le(bad_text_and_note, quarter_note + 10, u8{1});
        REQUIRE_THROWS_WITH(
            Score<Quarter>::from_bytes(bad_text_and_note),
            Catch::Matchers::ContainsSubstring("time")
        );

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
    const fs::path sample = fs::path("testcases") / "MIDIs" / "Maestro_6.mid";
    if (!fs::exists(sample)) { SKIP("Maestro_6.mid not present in working directory"); }
    const Score<Tick> score = Score<Tick>::read_midi(sample);
    const vec<u8>     wire  = score.to_bytes();
    REQUIRE(Score<Tick>::from_bytes(wire) == score);
    REQUIRE(Score<Quarter>::from_bytes(wire) == score.to<Quarter>());
}
