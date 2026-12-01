#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "symusic/c_score_abi.h"

/* Pure ISO C99 compile-time assertions and alignment probes (no C11 _Static_assert or C23 inline
 * struct inside offsetof). */
#define SYMUSIC_STATIC_ASSERT(name, cond) typedef char symusic_sa_##name[(cond) ? 1 : -1]

#define SYMUSIC_DECL_ALIGN(name, type) \
    typedef struct {                   \
        char c;                        \
        type x;                        \
    } symusic_align_##name
#define SYMUSIC_ALIGNOF_DECL(name) offsetof(symusic_align_##name, x)

SYMUSIC_DECL_ALIGN(void_ptr, void*);
SYMUSIC_DECL_ALIGN(time_bits, SymusicCTimeBits);
SYMUSIC_DECL_ALIGN(note, SymusicCNote);
SYMUSIC_DECL_ALIGN(control, SymusicCControl);
SYMUSIC_DECL_ALIGN(pitch_bend, SymusicCPitchBend);
SYMUSIC_DECL_ALIGN(tempo, SymusicCTempo);
SYMUSIC_DECL_ALIGN(time_sig, SymusicCTimeSignature);
SYMUSIC_DECL_ALIGN(key_sig, SymusicCKeySignature);
SYMUSIC_DECL_ALIGN(texts, SymusicCTexts);
SYMUSIC_DECL_ALIGN(track, SymusicCTrack);
SYMUSIC_DECL_ALIGN(score, SymusicCScore);

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                       \
        }                                                                   \
    } while (0)

/* Frozen v1 ABI version, time unit constants, and AoS event sizes & offsets. */
SYMUSIC_STATIC_ASSERT(abi_version, SYMUSIC_C_ABI_VERSION == 1u);
SYMUSIC_STATIC_ASSERT(ttype_tick, SYMUSIC_TTYPE_TICK == 0u);
SYMUSIC_STATIC_ASSERT(ttype_quarter, SYMUSIC_TTYPE_QUARTER == 1u);
SYMUSIC_STATIC_ASSERT(ttype_second, SYMUSIC_TTYPE_SECOND == 2u);

SYMUSIC_STATIC_ASSERT(time_bits_size, sizeof(SymusicCTimeBits) == 4);
SYMUSIC_STATIC_ASSERT(note_size, sizeof(SymusicCNote) == 12);
SYMUSIC_STATIC_ASSERT(control_size, sizeof(SymusicCControl) == 8);
SYMUSIC_STATIC_ASSERT(pitch_bend_size, sizeof(SymusicCPitchBend) == 8);
SYMUSIC_STATIC_ASSERT(tempo_size, sizeof(SymusicCTempo) == 8);
SYMUSIC_STATIC_ASSERT(time_sig_size, sizeof(SymusicCTimeSignature) == 8);
SYMUSIC_STATIC_ASSERT(key_sig_size, sizeof(SymusicCKeySignature) == 8);

SYMUSIC_STATIC_ASSERT(note_off_time, offsetof(SymusicCNote, time_bits) == 0);
SYMUSIC_STATIC_ASSERT(note_off_dur, offsetof(SymusicCNote, duration_bits) == 4);
SYMUSIC_STATIC_ASSERT(note_off_pitch, offsetof(SymusicCNote, pitch) == 8);
SYMUSIC_STATIC_ASSERT(note_off_vel, offsetof(SymusicCNote, velocity) == 9);
SYMUSIC_STATIC_ASSERT(note_off_pad, offsetof(SymusicCNote, _pad) == 10);

SYMUSIC_STATIC_ASSERT(ctrl_off_time, offsetof(SymusicCControl, time_bits) == 0);
SYMUSIC_STATIC_ASSERT(ctrl_off_num, offsetof(SymusicCControl, number) == 4);
SYMUSIC_STATIC_ASSERT(ctrl_off_val, offsetof(SymusicCControl, value) == 5);
SYMUSIC_STATIC_ASSERT(ctrl_off_pad, offsetof(SymusicCControl, _pad) == 6);

SYMUSIC_STATIC_ASSERT(pb_off_time, offsetof(SymusicCPitchBend, time_bits) == 0);
SYMUSIC_STATIC_ASSERT(pb_off_val, offsetof(SymusicCPitchBend, value) == 4);

SYMUSIC_STATIC_ASSERT(tempo_off_time, offsetof(SymusicCTempo, time_bits) == 0);
SYMUSIC_STATIC_ASSERT(tempo_off_mspq, offsetof(SymusicCTempo, mspq) == 4);

SYMUSIC_STATIC_ASSERT(ts_off_time, offsetof(SymusicCTimeSignature, time_bits) == 0);
SYMUSIC_STATIC_ASSERT(ts_off_num, offsetof(SymusicCTimeSignature, numerator) == 4);
SYMUSIC_STATIC_ASSERT(ts_off_den, offsetof(SymusicCTimeSignature, denominator) == 5);
SYMUSIC_STATIC_ASSERT(ts_off_pad, offsetof(SymusicCTimeSignature, _pad) == 6);

SYMUSIC_STATIC_ASSERT(ks_off_time, offsetof(SymusicCKeySignature, time_bits) == 0);
SYMUSIC_STATIC_ASSERT(ks_off_fifths, offsetof(SymusicCKeySignature, fifths) == 4);
SYMUSIC_STATIC_ASSERT(ks_off_minor, offsetof(SymusicCKeySignature, minor) == 5);
SYMUSIC_STATIC_ASSERT(ks_off_pad, offsetof(SymusicCKeySignature, _pad) == 6);

enum { PTR_SIZE = sizeof(void*) };
SYMUSIC_STATIC_ASSERT(pointer_size, PTR_SIZE == 4 || PTR_SIZE == 8);
SYMUSIC_STATIC_ASSERT(size_t_size, sizeof(size_t) == PTR_SIZE);

SYMUSIC_STATIC_ASSERT(texts_size, sizeof(SymusicCTexts) == 4 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(texts_off_count, offsetof(SymusicCTexts, count) == 0);
SYMUSIC_STATIC_ASSERT(texts_off_time_bits, offsetof(SymusicCTexts, time_bits) == PTR_SIZE);
SYMUSIC_STATIC_ASSERT(texts_off_utf8_data, offsetof(SymusicCTexts, utf8_data) == 2 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(
    texts_off_utf8_offsets, offsetof(SymusicCTexts, utf8_offsets) == 3 * PTR_SIZE
);

SYMUSIC_STATIC_ASSERT(track_size, sizeof(SymusicCTrack) == 13 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(track_off_name, offsetof(SymusicCTrack, name) == 0);
SYMUSIC_STATIC_ASSERT(track_off_name_len, offsetof(SymusicCTrack, name_len) == PTR_SIZE);
SYMUSIC_STATIC_ASSERT(track_off_program, offsetof(SymusicCTrack, program) == 2 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(track_off_is_drum, offsetof(SymusicCTrack, is_drum) == 2 * PTR_SIZE + 1);
SYMUSIC_STATIC_ASSERT(track_off_notes, offsetof(SymusicCTrack, notes) == 3 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(track_off_note_count, offsetof(SymusicCTrack, note_count) == 4 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(track_off_controls, offsetof(SymusicCTrack, controls) == 5 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(
    track_off_control_count, offsetof(SymusicCTrack, control_count) == 6 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(track_off_pitch_bends, offsetof(SymusicCTrack, pitch_bends) == 7 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(
    track_off_pitch_bend_count, offsetof(SymusicCTrack, pitch_bend_count) == 8 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(track_off_lyrics, offsetof(SymusicCTrack, lyrics) == 9 * PTR_SIZE);

SYMUSIC_STATIC_ASSERT(score_size, sizeof(SymusicCScore) == 16 + 15 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(score_off_size, offsetof(SymusicCScore, struct_size) == 0);
SYMUSIC_STATIC_ASSERT(score_off_abi_version, offsetof(SymusicCScore, abi_version) == PTR_SIZE);
SYMUSIC_STATIC_ASSERT(score_off_flags, offsetof(SymusicCScore, flags) == PTR_SIZE + 4);
SYMUSIC_STATIC_ASSERT(score_off_tpq, offsetof(SymusicCScore, tpq) == PTR_SIZE + 8);
SYMUSIC_STATIC_ASSERT(score_off_ttype, offsetof(SymusicCScore, ttype) == PTR_SIZE + 12);
SYMUSIC_STATIC_ASSERT(score_off_pad, offsetof(SymusicCScore, _pad) == PTR_SIZE + 13);
SYMUSIC_STATIC_ASSERT(score_off_tracks, offsetof(SymusicCScore, tracks) == 16 + PTR_SIZE);
SYMUSIC_STATIC_ASSERT(
    score_off_track_count, offsetof(SymusicCScore, track_count) == 16 + 2 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(score_off_tempos, offsetof(SymusicCScore, tempos) == 16 + 3 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(
    score_off_tempo_count, offsetof(SymusicCScore, tempo_count) == 16 + 4 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(
    score_off_time_signatures, offsetof(SymusicCScore, time_signatures) == 16 + 5 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(
    score_off_time_signature_count,
    offsetof(SymusicCScore, time_signature_count) == 16 + 6 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(
    score_off_key_signatures, offsetof(SymusicCScore, key_signatures) == 16 + 7 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(
    score_off_key_signature_count, offsetof(SymusicCScore, key_signature_count) == 16 + 8 * PTR_SIZE
);
SYMUSIC_STATIC_ASSERT(score_off_markers, offsetof(SymusicCScore, markers) == 16 + 9 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(score_off_release, offsetof(SymusicCScore, release) == 16 + 13 * PTR_SIZE);
SYMUSIC_STATIC_ASSERT(
    score_off_private_data, offsetof(SymusicCScore, private_data) == 16 + 14 * PTR_SIZE
);

static int test_layout_and_alignment(void) {
    CHECK(SYMUSIC_ALIGNOF_DECL(time_bits) == 4);
    CHECK(SYMUSIC_ALIGNOF_DECL(note) == 4);
    CHECK(SYMUSIC_ALIGNOF_DECL(control) == 4);
    CHECK(SYMUSIC_ALIGNOF_DECL(pitch_bend) == 4);
    CHECK(SYMUSIC_ALIGNOF_DECL(tempo) == 4);
    CHECK(SYMUSIC_ALIGNOF_DECL(time_sig) == 4);
    CHECK(SYMUSIC_ALIGNOF_DECL(key_sig) == 4);
    CHECK(SYMUSIC_ALIGNOF_DECL(texts) == SYMUSIC_ALIGNOF_DECL(void_ptr));
    CHECK(SYMUSIC_ALIGNOF_DECL(track) == SYMUSIC_ALIGNOF_DECL(void_ptr));
    CHECK(SYMUSIC_ALIGNOF_DECL(score) == SYMUSIC_ALIGNOF_DECL(void_ptr));
    return 0;
}

static int test_time_bits_roundtrip(void) {
    const int32_t ticks[] = {0, 1, -1, 480, -960, 123456789, INT32_MIN, INT32_MAX};
    size_t        i;
    for (i = 0; i < sizeof(ticks) / sizeof(ticks[0]); ++i) {
        SymusicCTimeBits bits = symusic_c_time_from_tick(ticks[i]);
        CHECK(symusic_c_time_to_tick(bits) == ticks[i]);
    }
    CHECK(symusic_c_time_from_tick(-1) == UINT32_C(0xffffffff));
    CHECK(symusic_c_time_from_tick(INT32_MIN) == UINT32_C(0x80000000));

    {
        const float floats[]
            = {0.0f, 1.0f, -1.0f, 0.25f, 123.5f, -9876.125f, 1.175494351e-38f, 3.402823466e+38f};
        for (i = 0; i < sizeof(floats) / sizeof(floats[0]); ++i) {
            SymusicCTimeBits bits = symusic_c_time_from_f32(floats[i]);
            float            back = symusic_c_time_to_f32(bits);
            CHECK(back == floats[i]);
            CHECK(symusic_c_time_from_f32(back) == bits);
        }
    }

    /* Signed zero, infinities, and quiet NaN preserve exact IEEE-754 bit patterns. */
    {
        const SymusicCTimeBits special_bits[] = {
            UINT32_C(0x00000000), /* +0.0f */
            UINT32_C(0x80000000), /* -0.0f */
            UINT32_C(0x7f800000), /* +inf */
            UINT32_C(0xff800000), /* -inf */
            UINT32_C(0x7fc00000)  /* quiet NaN */
        };
        for (i = 0; i < sizeof(special_bits) / sizeof(special_bits[0]); ++i) {
            float            v    = symusic_c_time_to_f32(special_bits[i]);
            SymusicCTimeBits back = symusic_c_time_from_f32(v);
            CHECK(back == special_bits[i]);
        }
        CHECK(
            symusic_c_time_to_f32(UINT32_C(0x7fc00000))
            != symusic_c_time_to_f32(UINT32_C(0x7fc00000))
        );
    }
    return 0;
}

static int test_mul_overflow(void) {
    size_t out = 999;

    CHECK(symusic_c_mul_overflow(0, 0, &out) == 0 && out == 0);
    CHECK(symusic_c_mul_overflow(0, SIZE_MAX, &out) == 0 && out == 0);
    CHECK(symusic_c_mul_overflow(SIZE_MAX, 0, &out) == 0 && out == 0);
    CHECK(symusic_c_mul_overflow(1, SIZE_MAX, &out) == 0 && out == SIZE_MAX);
    CHECK(symusic_c_mul_overflow(SIZE_MAX, 1, &out) == 0 && out == SIZE_MAX);
    CHECK(symusic_c_mul_overflow(1024, sizeof(SymusicCNote), &out) == 0 && out == 12288);
    CHECK(symusic_c_mul_overflow(2, SIZE_MAX / 2, &out) == 0 && out == (SIZE_MAX / 2) * 2);

    out = 42;
    CHECK(symusic_c_mul_overflow(2, SIZE_MAX / 2 + 1, &out) == 1 && out == 42);
    CHECK(symusic_c_mul_overflow(SIZE_MAX / 2 + 1, 2, &out) == 1 && out == 42);
    CHECK(symusic_c_mul_overflow(SIZE_MAX, 2, &out) == 1 && out == 42);
    CHECK(symusic_c_mul_overflow(SIZE_MAX, SIZE_MAX, &out) == 1 && out == 42);
    return 0;
}

typedef struct {
    int release_calls;
} TestArena;

static void test_score_release(SymusicCScore* self) {
    SymusicCScore empty = {0};
    TestArena*    arena = (TestArena*)self->private_data;
    if (arena != NULL) { arena->release_calls += 1; }
    *self = empty;
}

static int test_score_move_and_release(void) {
    TestArena             arena         = {0};
    SymusicCNote          notes[1]      = {{0, 0, 60, 100, {0, 0}}};
    SymusicCControl       controls[1]   = {{0, 64, 127, {0, 0}}};
    SymusicCPitchBend     bends[1]      = {{0, 1024}};
    SymusicCTempo         tempos[1]     = {{0, 500000}};
    SymusicCTimeSignature ts[1]         = {{0, 4, 4, {0, 0}}};
    SymusicCKeySignature  ks[1]         = {{0, 0, 0, {0, 0}}};
    SymusicCTimeBits      text_times[2] = {0, 0};
    const uint8_t         text_utf8[]   = "hello\xc3\xa9";
    const size_t          text_offs[3]  = {0, 5, 7};
    SymusicCTrack         tracks[1];
    SymusicCScore         src      = {0};
    SymusicCScore         dst      = {0};
    SymusicCScore         borrowed = {0};

    notes[0].time_bits     = symusic_c_time_from_tick(480);
    notes[0].duration_bits = symusic_c_time_from_tick(240);
    text_times[0]          = symusic_c_time_from_tick(0);
    text_times[1]          = symusic_c_time_from_tick(480);

    tracks[0].name                = "Piano";
    tracks[0].name_len            = 5;
    tracks[0].program             = 0;
    tracks[0].is_drum             = 0;
    tracks[0].notes               = notes;
    tracks[0].note_count          = 1;
    tracks[0].controls            = controls;
    tracks[0].control_count       = 1;
    tracks[0].pitch_bends         = bends;
    tracks[0].pitch_bend_count    = 1;
    tracks[0].lyrics.count        = 2;
    tracks[0].lyrics.time_bits    = text_times;
    tracks[0].lyrics.utf8_data    = text_utf8;
    tracks[0].lyrics.utf8_offsets = text_offs;

    src.struct_size          = sizeof(SymusicCScore);
    src.abi_version          = SYMUSIC_C_ABI_VERSION;
    src.flags                = 0;
    src.tpq                  = 960;
    src.ttype                = SYMUSIC_TTYPE_TICK;
    src.tracks               = tracks;
    src.track_count          = 1;
    src.tempos               = tempos;
    src.tempo_count          = 1;
    src.time_signatures      = ts;
    src.time_signature_count = 1;
    src.key_signatures       = ks;
    src.key_signature_count  = 1;
    src.markers.count        = 2;
    src.markers.time_bits    = text_times;
    src.markers.utf8_data    = text_utf8;
    src.markers.utf8_offsets = text_offs;
    src.release              = test_score_release;
    src.private_data         = &arena;

    /* Move transfers ownership and zeroes src. */
    symusic_c_score_move(&dst, &src);
    CHECK(src.struct_size == 0);
    CHECK(src.abi_version == 0);
    CHECK(src.tpq == 0);
    CHECK(src.tracks == NULL);
    CHECK(src.track_count == 0);
    CHECK(src.release == NULL);
    CHECK(src.private_data == NULL);

    CHECK(dst.struct_size == sizeof(SymusicCScore));
    CHECK(dst.abi_version == SYMUSIC_C_ABI_VERSION);
    CHECK(dst.flags == 0);
    CHECK(dst.tpq == 960);
    CHECK(dst.ttype == SYMUSIC_TTYPE_TICK);
    CHECK(dst.tracks == tracks);
    CHECK(dst.track_count == 1);
    CHECK(symusic_c_time_to_tick(dst.tracks[0].notes[0].time_bits) == 480);
    CHECK(dst.tracks[0].lyrics.utf8_offsets[2] == 7);
    CHECK(dst.release == test_score_release);
    CHECK(dst.private_data == &arena);

    /* Self-move is a no-op. */
    symusic_c_score_move(&dst, &dst);
    CHECK(dst.struct_size == sizeof(SymusicCScore));
    CHECK(dst.release == test_score_release);
    CHECK(dst.private_data == &arena);

    /* Release frees private_data once and zeroes *self. */
    dst.release(&dst);
    CHECK(arena.release_calls == 1);
    CHECK(dst.struct_size == 0);
    CHECK(dst.abi_version == 0);
    CHECK(dst.release == NULL);
    CHECK(dst.private_data == NULL);

    /* Borrowed synchronous view keeps release == NULL && private_data == NULL. */
    borrowed.struct_size = sizeof(SymusicCScore);
    borrowed.abi_version = SYMUSIC_C_ABI_VERSION;
    borrowed.tpq         = 480;
    borrowed.ttype       = SYMUSIC_TTYPE_QUARTER;
    CHECK(borrowed.release == NULL && borrowed.private_data == NULL);
    return 0;
}

static int test_domain_helpers(void) {
    /* symusic_is_valid_midi7 */
    CHECK(!symusic_is_valid_midi7(INT64_MIN));
    CHECK(!symusic_is_valid_midi7(-1));
    CHECK(symusic_is_valid_midi7(0));
    CHECK(symusic_is_valid_midi7(64));
    CHECK(symusic_is_valid_midi7(127));
    CHECK(!symusic_is_valid_midi7(128));
    CHECK(!symusic_is_valid_midi7(INT64_MAX));

    /* symusic_is_valid_pitch_bend */
    CHECK(!symusic_is_valid_pitch_bend(INT64_MIN));
    CHECK(!symusic_is_valid_pitch_bend(-8193));
    CHECK(symusic_is_valid_pitch_bend(-8192));
    CHECK(symusic_is_valid_pitch_bend(0));
    CHECK(symusic_is_valid_pitch_bend(8191));
    CHECK(!symusic_is_valid_pitch_bend(8192));
    CHECK(!symusic_is_valid_pitch_bend(INT64_MAX));

    /* symusic_is_valid_key_fifths */
    CHECK(!symusic_is_valid_key_fifths(-8));
    CHECK(symusic_is_valid_key_fifths(-7));
    CHECK(symusic_is_valid_key_fifths(0));
    CHECK(symusic_is_valid_key_fifths(7));
    CHECK(!symusic_is_valid_key_fifths(8));

    /* symusic_is_valid_time_sig */
    CHECK(symusic_is_valid_time_sig(1, 1));
    CHECK(symusic_is_valid_time_sig(4, 4));
    CHECK(symusic_is_valid_time_sig(3, 8));
    CHECK(symusic_is_valid_time_sig(6, 16));
    CHECK(symusic_is_valid_time_sig(12, 32));
    CHECK(symusic_is_valid_time_sig(7, 64));
    CHECK(symusic_is_valid_time_sig(255, 128));
    CHECK(!symusic_is_valid_time_sig(0, 4));
    CHECK(!symusic_is_valid_time_sig(-1, 4));
    CHECK(!symusic_is_valid_time_sig(256, 4));
    CHECK(!symusic_is_valid_time_sig(4, 0));
    CHECK(!symusic_is_valid_time_sig(4, -4));
    CHECK(!symusic_is_valid_time_sig(4, 3));
    CHECK(!symusic_is_valid_time_sig(4, 6));
    CHECK(!symusic_is_valid_time_sig(4, 12));
    CHECK(!symusic_is_valid_time_sig(4, 256));

    /* symusic_note_is_silent_tick / f32 */
    CHECK(symusic_note_is_silent_tick(0, 64));
    CHECK(symusic_note_is_silent_tick(100, 0));
    CHECK(symusic_note_is_silent_tick(0, 0));
    CHECK(!symusic_note_is_silent_tick(1, 1));
    CHECK(!symusic_note_is_silent_tick(480, 127));

    CHECK(symusic_note_is_silent_f32(0.0f, 64));
    CHECK(symusic_note_is_silent_f32(symusic_c_time_to_f32(UINT32_C(0x80000000)), 64));
    CHECK(symusic_note_is_silent_f32(0.5f, 0));
    CHECK(!symusic_note_is_silent_f32(0.5f, 64));

    /* symusic_key_tonic: fifths -7..7 for major (0) and minor (1), plus nonzero normalization. */
    {
        const uint8_t major_expected[15] = {11, 6, 1, 8, 3, 10, 5, 0, 7, 2, 9, 4, 11, 6, 1};
        const uint8_t minor_expected[15] = {8, 3, 10, 5, 0, 7, 2, 9, 4, 11, 6, 1, 8, 3, 10};
        int           f;
        for (f = -7; f <= 7; ++f) {
            CHECK(symusic_key_tonic((int8_t)f, 0) == major_expected[f + 7]);
            CHECK(symusic_key_tonic((int8_t)f, 1) == minor_expected[f + 7]);
            CHECK(symusic_key_tonic((int8_t)f, 2) == minor_expected[f + 7]);
        }
    }

    /* symusic_mspq_to_qpm */
    CHECK(symusic_mspq_to_qpm(0) == 0.0);
    CHECK(symusic_mspq_to_qpm(-1) == 0.0);
    CHECK(symusic_mspq_to_qpm(INT32_MIN) == 0.0);
    CHECK(symusic_mspq_to_qpm(500000) == 120.0);
    CHECK(symusic_mspq_to_qpm(1000000) == 60.0);
    CHECK(symusic_mspq_to_qpm(1) == 60000000.0);

    /* symusic_qpm_to_mspq */
    {
        const double qnan  = (double)symusic_c_time_to_f32(UINT32_C(0x7fc00000));
        const double pinf  = (double)symusic_c_time_to_f32(UINT32_C(0x7f800000));
        const double ninf  = (double)symusic_c_time_to_f32(UINT32_C(0xff800000));
        const double nzero = (double)symusic_c_time_to_f32(UINT32_C(0x80000000));

        CHECK(symusic_qpm_to_mspq(0.0) == 0);
        CHECK(symusic_qpm_to_mspq(nzero) == 0);
        CHECK(symusic_qpm_to_mspq(-120.0) == 0);
        CHECK(symusic_qpm_to_mspq(qnan) == 0);
        CHECK(symusic_qpm_to_mspq(pinf) == 0);
        CHECK(symusic_qpm_to_mspq(ninf) == 0);
        CHECK(symusic_qpm_to_mspq(1e-300) == 0);

        /* Exact conversions and half-away-from-zero tie breaking. */
        CHECK(symusic_qpm_to_mspq(120.0) == 500000);
        CHECK(symusic_qpm_to_mspq(60.0) == 1000000);
        CHECK(symusic_qpm_to_mspq(40000000.0) == 2);  /* 1.5 -> 2 */
        CHECK(symusic_qpm_to_mspq(24000000.0) == 3);  /* 2.5 -> 3 */
        CHECK(symusic_qpm_to_mspq(120000000.0) == 1); /* 0.5 -> 1 */
        CHECK(symusic_qpm_to_mspq(120000001.0) == 0); /* < 0.5 -> out of 1..INT32_MAX */

        /* Upper boundary near INT32_MAX (2147483647). */
        CHECK(symusic_qpm_to_mspq(60000000.0 / 2147483647.0) == INT32_MAX);
        CHECK(symusic_qpm_to_mspq(60000000.0 / 2147483647.5) == 0);
        CHECK(symusic_qpm_to_mspq(60000000.0 / 2147483648.0) == 0);
    }
    return 0;
}

int main(void) {
    if (test_layout_and_alignment() != 0) return 1;
    if (test_time_bits_roundtrip() != 0) return 1;
    if (test_mul_overflow() != 0) return 1;
    if (test_score_move_and_release() != 0) return 1;
    if (test_domain_helpers() != 0) return 1;
    return 0;
}
