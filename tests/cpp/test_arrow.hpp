#pragma once

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <stdexcept>

#include "symusic/arrow.h"

namespace symusic::test_arrow {

TEST_CASE("Arrow C Data Interface round-trip and validation", "[core][arrow]") {
    SECTION("All event kinds round-trip across Tick, Quarter, and Second") {
        const vec<Note<Tick>> notes{
            Note<Tick>(0, 480, 60, 90),
            Note<Tick>(240, 120, 64, 80),
            Note<Tick>(480, 0, 67, 0),
        };
        auto nb = to_arrow<Note<Tick>>(notes);
        REQUIRE(events_from_arrow<Note<Tick>>(nb.schema.value, nb.array.value) == notes);

        const vec<KeySignature<Quarter>> keys{
            KeySignature<Quarter>(0.0f, -2, true),
            KeySignature<Quarter>(4.0f, 3, false),
            KeySignature<Quarter>(8.0f, 0, true),
        };
        auto kb = to_arrow<KeySignature<Quarter>>(keys);
        REQUIRE(events_from_arrow<KeySignature<Quarter>>(kb.schema.value, kb.array.value) == keys);

        const vec<TextEvent<Second>> texts{
            TextEvent<Second>(0.0f, ""),
            TextEvent<Second>(1.5f, "Allegro 乐章"),
        };
        auto tb = to_arrow<TextEvent<Second>>(texts);
        REQUIRE(events_from_arrow<TextEvent<Second>>(tb.schema.value, tb.array.value) == texts);
    }

    SECTION("Score lossless nested Arrow round-trip, unit conversion, and flat notes") {
        Score<Tick> score(480);
        score.tempos.push_back(Tempo<Tick>::from_mspq(0, 500000));
        score.time_signatures.emplace_back(0, 3, 4);
        score.key_signatures.emplace_back(0, -1, true);
        score.markers.emplace_back(0, "Intro");

        Track<Tick> piano("Piano", 0, false, 3);
        piano.notes.emplace_back(0, 480, 60, 100);
        piano.controls.emplace_back(0, 64, 127);
        piano.controls.emplace_back(480, 64, 0);
        piano.pitch_bends.emplace_back(120, 512);
        piano.lyrics.emplace_back(0, "la");
        score.tracks.push_back(std::move(piano));

        Track<Tick> drums("Drums", 0, true);
        drums.notes.emplace_back(240, 120, 36, 110);
        score.tracks.push_back(std::move(drums));

        auto batch = to_arrow(score);
        REQUIRE(batch.array.value.length == 1);
        REQUIRE(score_from_arrow<Tick>(batch.schema.value, batch.array.value) == score);
        REQUIRE(
            score_from_arrow<Quarter>(batch.schema.value, batch.array.value) == score.to<Quarter>()
        );
        REQUIRE(
            score_from_arrow<Second>(batch.schema.value, batch.array.value) == score.to<Second>()
        );

        auto flat = score_notes_to_arrow(score);
        REQUIRE(flat.array.value.length == 2);
        REQUIRE(flat.schema.value.n_children == 8);
    }

    SECTION("Rejects corrupted stored invariants and multi-row Score batches") {
        Track<Tick> bad_track("Bad", 0, false);
        bad_track.program = 200;
        Score<Tick> bad_score(480);
        bad_score.tracks.push_back(std::move(bad_track));
        REQUIRE_THROWS_AS((void)to_arrow(bad_score), std::invalid_argument);

        Score<Tick> empty(480);
        auto        b         = to_arrow(empty);
        ArrowArray  zero_rows = b.array.value;
        zero_rows.length      = 0;
        zero_rows.release     = nullptr;
        REQUIRE_THROWS_AS(
            (void)score_from_arrow<Tick>(b.schema.value, zero_rows), std::invalid_argument
        );
    }

    SECTION("AnyScore variant decode and safety checks on dictionary and utf8_view bounds") {
        Score<Quarter> qscore(480);
        qscore.tempos.push_back(Tempo<Quarter>::from_mspq(0.0, 500000));
        auto qbatch = to_arrow(qscore);
        auto any_sc = score_from_arrow(qbatch.schema.value, qbatch.array.value);
        REQUIRE(std::holds_alternative<Score<Quarter>>(any_sc));
        REQUIRE(std::get<Score<Quarter>>(any_sc) == qscore);

        // Dictionary-encoded column must be rejected rather than reading indices as values
        vec<Tempo<Tick>> tempos{Tempo<Tick>::from_mspq(0, 500000)};
        auto             tbatch = to_arrow<Tempo<Tick>>(tempos);
        ArrowSchema      fake_dict{};
        fake_dict.format                            = "g";
        tbatch.schema.value.children[1]->dictionary = &fake_dict;
        REQUIRE_THROWS_AS(
            (void)events_from_arrow<Tempo<Tick>>(tbatch.schema.value, tbatch.array.value),
            std::invalid_argument
        );
        tbatch.schema.value.children[1]->dictionary = nullptr;

        // Malformed utf8_view ("vu") with out-of-bounds variadic buffer slice must be rejected
        const i32          t0 = 0;
        std::array<u8, 16> view{};
        const i32          slen = 20;
        const i32          bidx = 0;
        const i32          boff = 8;   // boff(8) + slen(20) = 28 > buf_size(16)
        std::memcpy(view.data(), &slen, 4);
        std::memcpy(view.data() + 4, "abcd", 4);
        std::memcpy(view.data() + 8, &bidx, 4);
        std::memcpy(view.data() + 12, &boff, 4);
        const char var_buf[16] = "0123456789abcde";
        const i64  var_sizes[1]{16};

        const void* t_bufs[2]{nullptr, &t0};
        const void* v_bufs_no_sizes[3]{nullptr, view.data(), var_buf};
        const void* v_bufs_oob[4]{nullptr, view.data(), var_buf, var_sizes};

        ArrowSchema s_time{};
        s_time.format = "i";
        s_time.name   = "time";
        ArrowSchema s_text{};
        s_text.format = "vu";
        s_text.name   = "text";
        ArrowSchema* s_kids[2]{&s_time, &s_text};
        ArrowSchema  s_root{};
        s_root.format     = "+s";
        s_root.n_children = 2;
        s_root.children   = s_kids;

        ArrowArray a_time{};
        a_time.length    = 1;
        a_time.n_buffers = 2;
        a_time.buffers   = t_bufs;

        ArrowArray a_text{};
        a_text.length    = 1;
        a_text.n_buffers = 3;   // missing trailing variadic size buffer
        a_text.buffers   = v_bufs_no_sizes;

        ArrowArray* a_kids[2]{&a_time, &a_text};
        ArrowArray  a_root{};
        a_root.length    = 1;
        a_root.n_buffers = 1;
        const void* r_bufs[1]{nullptr};
        a_root.buffers    = r_bufs;
        a_root.n_children = 2;
        a_root.children   = a_kids;

        REQUIRE_THROWS_AS(
            (void)events_from_arrow<TextEvent<Tick>>(s_root, a_root), std::invalid_argument
        );

        a_text.n_buffers = 4;
        a_text.buffers   = v_bufs_oob;
        REQUIRE_THROWS_AS(
            (void)events_from_arrow<TextEvent<Tick>>(s_root, a_root), std::invalid_argument
        );

        // Uncomputed null_count == -1 with omitted validity bitmap (buffers[0] == nullptr) is valid
        // per Arrow C Data spec for both non-null columns and nullable Track.channel; < -1 throws.
        Score<Tick> nc_src(480);
        Track<Tick> nc_tr("Lead", 12, false, 4);
        nc_tr.notes.emplace_back(0, 120, 60, 100);
        nc_src.tracks.push_back(std::move(nc_tr));
        auto        nc_batch               = to_arrow(nc_src);
        ArrowArray* tr_struct              = nc_batch.array.value.children[1]->children[0];
        tr_struct->children[1]->null_count = -1;   // non-null program column, buffers[0] == nullptr
        tr_struct->children[3]->null_count = -1;   // nullable channel column, buffers[0] == nullptr
        REQUIRE(score_from_arrow<Tick>(nc_batch.schema.value, nc_batch.array.value) == nc_src);

        tr_struct->children[3]->null_count = -2;
        REQUIRE_THROWS_AS(
            (void)score_from_arrow<Tick>(nc_batch.schema.value, nc_batch.array.value),
            std::invalid_argument
        );
        tr_struct->children[3]->null_count = 0;

        // Out-of-bounds / overflow offset on child column must throw invalid_argument
        const i64 orig_off             = tr_struct->children[1]->offset;
        tr_struct->children[1]->offset = std::numeric_limits<i64>::max();
        REQUIRE_THROWS_AS(
            (void)score_from_arrow<Tick>(nc_batch.schema.value, nc_batch.array.value),
            std::invalid_argument
        );
        tr_struct->children[1]->offset = orig_off;
    }
}

}   // namespace symusic::test_arrow
