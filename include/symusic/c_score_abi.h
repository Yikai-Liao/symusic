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

/**
 * Frozen v1 C ABI version and time-unit discriminators for `SymusicCScore`.
 *
 * Layout, field sizes, offsets, and `SYMUSIC_C_ABI_VERSION == 1u` are frozen across
 * symusic `0.7.x` and `1.x`; any incompatible layout must ship under a new capsule name.
 */
#define SYMUSIC_C_ABI_VERSION 1u
#define SYMUSIC_TTYPE_TICK 0u
#define SYMUSIC_TTYPE_QUARTER 1u
#define SYMUSIC_TTYPE_SECOND 2u

/**
 * 4-byte encoded time scalar shared by all C ABI event structs.
 *
 * Holds the raw bit pattern of a two's-complement `int32_t` (`SYMUSIC_TTYPE_TICK`) or an
 * IEEE-754 `float` (`SYMUSIC_TTYPE_QUARTER` / `SYMUSIC_TTYPE_SECOND`). Stored as `uint32_t`
 * and converted via `memcpy` helpers below to avoid union type-punning in C99 and C++20.
 */
typedef uint32_t SymusicCTimeBits;

/** Decode `SymusicCTimeBits` as a signed 32-bit tick count (`SYMUSIC_TTYPE_TICK`). */
SYMUSIC_C_INLINE int32_t symusic_c_time_to_tick(SymusicCTimeBits bits) {
    int32_t out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

/** Decode `SymusicCTimeBits` as an IEEE-754 `float` (`SYMUSIC_TTYPE_QUARTER`/`SECOND`). */
SYMUSIC_C_INLINE float symusic_c_time_to_f32(SymusicCTimeBits bits) {
    float out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

/** Encode a signed 32-bit tick count into `SymusicCTimeBits`. */
SYMUSIC_C_INLINE SymusicCTimeBits symusic_c_time_from_tick(int32_t tick) {
    SymusicCTimeBits out;
    memcpy(&out, &tick, sizeof(out));
    return out;
}

/** Encode an IEEE-754 `float` timestamp or duration into `SymusicCTimeBits`. */
SYMUSIC_C_INLINE SymusicCTimeBits symusic_c_time_from_f32(float value) {
    SymusicCTimeBits out;
    memcpy(&out, &value, sizeof(out));
    return out;
}

/**
 * Multiply `count * elem_size` with overflow checking for `size_t` byte counts.
 *
 * Returns
 * -------
 * int
 *     `1` on overflow (`*out` is not modified); `0` on success after writing the product to `*out`.
 */
SYMUSIC_C_INLINE int symusic_c_mul_overflow(size_t count, size_t elem_size, size_t* out) {
    if (elem_size != 0 && count > SIZE_MAX / elem_size) return 1;
    *out = count * elem_size;
    return 0;
}

/** Frozen 12-byte AoS note event (`pitch`, `velocity` in `0..127`; `_pad` zeroed). */
typedef struct {
    SymusicCTimeBits time_bits;
    SymusicCTimeBits duration_bits;
    int8_t           pitch;
    int8_t           velocity;
    uint8_t          _pad[2];
} SymusicCNote;

/** Frozen 8-byte AoS control-change event (`number`, `value` in `0..127`; `_pad` zeroed). */
typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          number;
    uint8_t          value;
    uint8_t          _pad[2];
} SymusicCControl;

/** Frozen 8-byte AoS pitch-bend event (`value` in `-8192..8191`). */
typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          value;
} SymusicCPitchBend;

/** Frozen 8-byte AoS tempo event (`mspq >= 1`, microseconds per quarter note). */
typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          mspq;
} SymusicCTempo;

/**
 * Frozen 8-byte AoS time-signature event (`numerator` in `1..255`, `denominator` power of 2 in
 * `1..128`; `_pad` zeroed).
 */
typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          numerator;
    uint8_t          denominator;
    uint8_t          _pad[2];
} SymusicCTimeSignature;

/** Frozen 8-byte AoS key-signature event (`fifths` in `-7..7`, `minor` in `{0, 1}`; `_pad` zeroed).
 */
typedef struct {
    SymusicCTimeBits time_bits;
    int8_t           fifths;
    uint8_t          minor; /* 0 = major, 1 = minor */
    uint8_t          _pad[2];
} SymusicCKeySignature;

/**
 * Arrow-style packed array of timestamped UTF-8 text events (lyrics or markers).
 *
 * Avoids per-string heap allocations by packing UTF-8 bytes into one buffer indexed by
 * `utf8_offsets`. When `count == 0`, pointer fields may be `NULL`. When `count > 0`,
 * `count < SIZE_MAX`, `time_bits` has `count` entries, `utf8_offsets` has `count + 1`
 * monotonically non-decreasing entries with `utf8_offsets[0] == 0`, and item `i` is the
 * valid UTF-8 byte slice `utf8_data[utf8_offsets[i] .. utf8_offsets[i + 1])` (`utf8_data`
 * may be `NULL` only when `utf8_offsets[count] == 0`).
 */
typedef struct {
    size_t                  count;
    const SymusicCTimeBits* time_bits;
    const uint8_t*          utf8_data;
    const size_t*           utf8_offsets;
} SymusicCTexts;

/**
 * Instrument or percussion track inside a `SymusicCScore`.
 *
 * `name` is an explicit-length (`name_len` bytes, not required to be NUL-terminated) valid
 * UTF-8 string (`NULL` allowed when `name_len == 0`). Any event pointer may be `NULL` when
 * its `*_count == 0`, and must otherwise be naturally aligned for its element type.
 */
typedef struct {
    const char*              name;
    size_t                   name_len; /* UTF-8 byte length */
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

/**
 * Frozen v1 C ABI interchange representation of a `Score` (Arrow C Data Interface lifecycle).
 *
 * Header invariants: `struct_size == sizeof(SymusicCScore)`,
 * `abi_version == SYMUSIC_C_ABI_VERSION`, `flags == 0` (reserved), `tpq >= 1`, `ttype` in
 * `0..2`, and `_pad` zeroed. Every non-empty array pointer must be non-null and naturally
 * aligned for its element type.
 *
 * Notes
 * -----
 * Two ownership states are valid:
 * - Owned snapshot (`release != NULL`): `release(self)` frees `private_data` (never
 *   `free(self)`) and zeroes `*self`. Safe to pass across threads or `PyCapsule` hand-off.
 * - Borrowed synchronous view (`release == NULL && private_data == NULL`): consumer must
 *   not call `release` and must not retain pointers past the synchronous call.
 * `release == NULL && private_data != NULL` violates the ABI ownership invariant.
 */
typedef struct SymusicCScore {
    size_t                       struct_size; /* must equal sizeof(SymusicCScore) */
    uint32_t                     abi_version; /* SYMUSIC_C_ABI_VERSION (1) */
    uint32_t                     flags;       /* reserved, must be 0 */
    int32_t                      tpq;         /* ticks per quarter note, >= 1 */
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
    void (*release)(struct SymusicCScore* self);
    void* private_data;
} SymusicCScore;

/**
 * Move ownership of `*src` into `*dst` and zero-initialize `*src` (Arrow-style move).
 *
 * Self-move (`dst == src`) is a no-op. Uses struct assignment rather than `memset` so
 * null-pointer representation remains ISO C99 compliant.
 *
 * Notes
 * -----
 * Caller must ensure `*dst` holds no unreleased owned score (`dst->release == NULL`).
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

/* Pure ISO C99 stateless domain helpers (header-only, no <math.h> / -lm required). */

/** Return `1` iff `v` is a valid 7-bit MIDI data value (`0..127`), else `0`. */
SYMUSIC_C_INLINE int symusic_is_valid_midi7(int64_t v) { return v >= 0 && v <= 127; }

/** Return `1` iff `v` is a valid signed 14-bit pitch bend value (`-8192..8191`), else `0`. */
SYMUSIC_C_INLINE int symusic_is_valid_pitch_bend(int64_t v) { return v >= -8192 && v <= 8191; }

/** Return `1` iff `fifths` is a valid circle-of-fifths key signature (`-7..7`), else `0`. */
SYMUSIC_C_INLINE int symusic_is_valid_key_fifths(int64_t fifths) {
    return fifths >= -7 && fifths <= 7;
}

/** Return `1` iff `num` is in `1..255` and `den` is a power of 2 in `1..128`, else `0`. */
SYMUSIC_C_INLINE int symusic_is_valid_time_sig(int64_t num, int64_t den) {
    return num >= 1 && num <= 255 && den >= 1 && den <= 128 && (den & (den - 1)) == 0;
}

/** Return `1` iff a `Tick` note is silent (`duration == 0 || velocity == 0`), else `0`. */
SYMUSIC_C_INLINE int symusic_note_is_silent_tick(int32_t duration, int8_t velocity) {
    return duration == 0 || velocity == 0;
}

/** Return `1` iff a `Quarter`/`Second` note is silent (`duration == 0.0f || velocity == 0`). */
SYMUSIC_C_INLINE int symusic_note_is_silent_f32(float duration, int8_t velocity) {
    return duration == 0.0f || velocity == 0;
}

/** Return tonic pitch class (`0..11`, `C = 0` .. `B = 11`) for `(fifths, minor)`. */
SYMUSIC_C_INLINE uint8_t symusic_key_tonic(int8_t fifths, uint8_t minor) {
    int r = (7 * (int)fifths + 9 * (minor ? 1 : 0)) % 12;
    return (uint8_t)(r < 0 ? r + 12 : r);
}

/**
 * Convert microseconds per quarter note (`mspq`) to quarters per minute (`60000000.0 / mspq`).
 *
 * Returns `0.0` when `mspq <= 0` (symmetric with `symusic_qpm_to_mspq` returning `0`).
 */
SYMUSIC_C_INLINE double symusic_mspq_to_qpm(int32_t mspq) {
    if (mspq <= 0) return 0.0;
    return 60000000.0 / (double)mspq;
}

/**
 * Convert quarters per minute (`qpm`) to `mspq`, rounding half away from zero to `[1, INT32_MAX]`.
 *
 * Returns `0` if `qpm <= 0`, NaN, infinite, or the rounded result leaves `[1, INT32_MAX]`.
 */
SYMUSIC_C_INLINE int32_t symusic_qpm_to_mspq(double qpm) {
    double  raw;
    int64_t trunc_val;
    if (!(qpm > 0.0)) return 0; /* also rejects NaN */
    raw = 60000000.0 / qpm;
    /* Reject NaN, values that round to 0 (< 0.5), and values that round above INT32_MAX. */
    if (!(raw >= 0.5 && raw < 2147483647.5)) return 0;
    trunc_val = (int64_t)raw;
    return (int32_t)(trunc_val + ((raw - (double)trunc_val) >= 0.5 ? 1 : 0));
}

#undef SYMUSIC_C_INLINE

#ifdef __cplusplus
}
#endif
#endif /* SYMUSIC_C_SCORE_ABI_H */
