#ifndef SYMUSIC_C_SCORE_ABI_H
#define SYMUSIC_C_SCORE_ABI_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__cplusplus) && __cplusplus >= 201703L
#define SYMUSIC_C_INLINE [[maybe_unused]] static inline
#else
#define SYMUSIC_C_INLINE static inline
#endif

/* Frozen v1 interchange layout in symusic 0.7 (never modified across 0.7.x / 1.x;
 * an incompatible layout would ship under a new capsule name). */
#define SYMUSIC_C_ABI_VERSION 1u
#define SYMUSIC_TTYPE_TICK 0u
#define SYMUSIC_TTYPE_QUARTER 1u
#define SYMUSIC_TTYPE_SECOND 2u

/* 4-byte encoded time scalar: raw two's-complement int32_t (TICK) or IEEE-754 float32 (QUARTER /
 * SECOND). Stored as uint32_t and decoded via memcpy helpers below (zero union type-punning in C99
 * and C++20). */
typedef uint32_t SymusicCTimeBits;

SYMUSIC_C_INLINE int32_t symusic_c_time_to_tick(SymusicCTimeBits bits) {
    int32_t out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

SYMUSIC_C_INLINE float symusic_c_time_to_f32(SymusicCTimeBits bits) {
    float out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

SYMUSIC_C_INLINE SymusicCTimeBits symusic_c_time_from_tick(int32_t tick) {
    SymusicCTimeBits out;
    memcpy(&out, &tick, sizeof(out));
    return out;
}

SYMUSIC_C_INLINE SymusicCTimeBits symusic_c_time_from_f32(float value) {
    SymusicCTimeBits out;
    memcpy(&out, &value, sizeof(out));
    return out;
}

/* Checked size_t multiplication: returns 1 on overflow, 0 on success (writes *out). */
SYMUSIC_C_INLINE int symusic_c_mul_overflow(size_t count, size_t elem_size, size_t* out) {
    if (elem_size != 0 && count > SIZE_MAX / elem_size) return 1;
    *out = count * elem_size;
    return 0;
}

/* Self-contained AoS event structs allocated by the producer's copying snapshot arena.
 * Consumers index typed arrays directly (track->notes[i]); `_pad` bytes are zero-initialized by the
 * arena. */
typedef struct {
    SymusicCTimeBits time_bits;
    SymusicCTimeBits duration_bits;
    int8_t           pitch;
    int8_t           velocity;
    uint8_t          _pad[2];
} SymusicCNote; /* 12 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          number;
    uint8_t          value;
    uint8_t          _pad[2];
} SymusicCControl; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          value;
} SymusicCPitchBend; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          mspq;
} SymusicCTempo; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          numerator;
    uint8_t          denominator;
    uint8_t          _pad[2];
} SymusicCTimeSignature; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int8_t           fifths;
    uint8_t          minor; /* 0 or 1 */
    uint8_t          _pad[2];
} SymusicCKeySignature; /* 8 bytes */

/* Variable-length UTF-8 text: Arrow-style offsets avoid N per-string allocations.
 * utf8_offsets has (count + 1) entries (NULL allowed when count == 0; check count < SIZE_MAX);
 * when count > 0, utf8_offsets[0] == 0 and item i is utf8_data[utf8_offsets[i]..utf8_offsets[i +
 * 1]]. */
typedef struct {
    size_t                  count;
    const SymusicCTimeBits* time_bits;
    const uint8_t*          utf8_data;
    const size_t*           utf8_offsets;
} SymusicCTexts;

typedef struct {
    const char*              name;
    size_t                   name_len; /* UTF-8, explicit length */
    uint8_t                  program;  /* 0..127 */
    uint8_t                  is_drum;  /* 0 or 1 */
    const SymusicCNote*      notes;
    size_t                   note_count;
    const SymusicCControl*   controls;
    size_t                   control_count;
    const SymusicCPitchBend* pitch_bends;
    size_t                   pitch_bend_count;
    SymusicCTexts            lyrics;
} SymusicCTrack;

typedef struct SymusicCScore {
    size_t                       struct_size; /* must equal sizeof(SymusicCScore) */
    uint32_t                     abi_version; /* SYMUSIC_C_ABI_VERSION (1) */
    uint32_t                     flags;       /* reserved, must be 0 */
    int32_t                      tpq;         /* >= 1 */
    uint8_t                      ttype;       /* SYMUSIC_TTYPE_{TICK,QUARTER,SECOND} */
    uint8_t                      _pad[3];
    const SymusicCTrack*         tracks;
    size_t                       track_count;
    const SymusicCTempo*         tempos;
    size_t                       tempo_count;
    const SymusicCTimeSignature* time_signatures;
    size_t                       time_signature_count;
    const SymusicCKeySignature*  key_signatures;
    size_t                       key_signature_count;
    SymusicCTexts                markers;
    /* Owned snapshot: release != NULL (frees private_data only, never free(self), then zeroes
     * *self). Borrowed synchronous view: release == NULL && private_data == NULL. */
    void (*release)(struct SymusicCScore* self);
    void* private_data;
} SymusicCScore;

/* Arrow-style ownership transfer: moves *src to *dst (caller ensures *dst holds no unreleased
 * score) and zero-initializes *src via struct assignment (ISO C99 null-pointer safe, never memset).
 */
SYMUSIC_C_INLINE void symusic_c_score_move(SymusicCScore* dst, SymusicCScore* src) {
    if (dst == src) return;
    *dst = *src;
#ifdef __cplusplus
    SymusicCScore empty{};
#else
    SymusicCScore empty = {0};
#endif
    *src = empty;
}

/* Pure C99 stateless domain helpers (zero linking, no <math.h> / -lm required) */
SYMUSIC_C_INLINE int symusic_is_valid_midi7(int64_t v) { return v >= 0 && v <= 127; }

SYMUSIC_C_INLINE int symusic_is_valid_pitch_bend(int64_t v) { return v >= -8192 && v <= 8191; }

SYMUSIC_C_INLINE int symusic_is_valid_key_fifths(int64_t fifths) {
    return fifths >= -7 && fifths <= 7;
}

SYMUSIC_C_INLINE int symusic_is_valid_time_sig(int64_t num, int64_t den) {
    return num >= 1 && num <= 255 && den >= 1 && den <= 128 && (den & (den - 1)) == 0;
}

SYMUSIC_C_INLINE int symusic_note_is_silent_tick(int32_t duration, int8_t velocity) {
    return duration == 0 || velocity == 0;
}

SYMUSIC_C_INLINE int symusic_note_is_silent_f32(float duration, int8_t velocity) {
    return duration == 0.0f || velocity == 0;
}

SYMUSIC_C_INLINE uint8_t symusic_key_tonic(int8_t fifths, uint8_t minor) {
    int r = (7 * (int)fifths + 9 * (minor ? 1 : 0)) % 12;
    return (uint8_t)(r < 0 ? r + 12 : r);
}

/* Returns 0.0 if mspq <= 0 (symmetric with symusic_qpm_to_mspq returning 0 on invalid qpm). */
SYMUSIC_C_INLINE double symusic_mspq_to_qpm(int32_t mspq) {
    if (mspq <= 0) return 0.0;
    return 60000000.0 / (double)mspq;
}

/* Bit-exact round half away from zero; returns 0 if qpm <= 0, NaN/Inf, or out of 1..INT32_MAX */
SYMUSIC_C_INLINE int32_t symusic_qpm_to_mspq(double qpm) {
    double  raw;
    int64_t trunc_val;
    if (!(qpm > 0.0)) return 0;
    raw = 60000000.0 / qpm;
    if (!(raw >= 0.5 && raw < 2147483647.5)) return 0;
    trunc_val = (int64_t)raw;
    return (int32_t)(trunc_val + ((raw - (double)trunc_val) >= 0.5 ? 1 : 0));
}

#undef SYMUSIC_C_INLINE

#ifdef __cplusplus
}
#endif
#endif /* SYMUSIC_C_SCORE_ABI_H */
