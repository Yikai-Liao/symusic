#ifndef SYMUSIC_FLUIDSYNTH_C_H
#define SYMUSIC_FLUIDSYNTH_C_H

#include <stddef.h>
#include <stdint.h>

#include <symusic/c_score_abi.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__cplusplus) && __cplusplus >= 201703L
#define SYMUSIC_FS_C_INLINE [[maybe_unused]] static inline
#else
#define SYMUSIC_FS_C_INLINE static inline
#endif

/* Status codes returned by all C API functions (zero C enum types in ABI). */
#define SYMUSIC_FS_OK 0
#define SYMUSIC_FS_INVALID_ARGUMENT 1
#define SYMUSIC_FS_OVERFLOW 2
#define SYMUSIC_FS_IO_ERROR 3
#define SYMUSIC_FS_RUNTIME_ERROR 4
#define SYMUSIC_FS_OUT_OF_MEMORY 5

/* FluidSynth 2.6+ interpolation methods (matching FLUID_INTERP_*). */
#define SYMUSIC_FS_INTERP_NONE 0
#define SYMUSIC_FS_INTERP_LINEAR 1
#define SYMUSIC_FS_INTERP_FOURTH_ORDER 4
#define SYMUSIC_FS_INTERP_MID 5
#define SYMUSIC_FS_INTERP_HIGH 6
#define SYMUSIC_FS_INTERP_HIGHEST 7

typedef struct SymusicFluidSynth SymusicFluidSynth;

typedef struct SymusicFluidSynthError {
    int32_t code;
    int32_t os_errno;
    char    message[512];
} SymusicFluidSynthError;

typedef struct SymusicFluidSynthSettingsC {
    size_t      struct_size; /* must equal sizeof(SymusicFluidSynthSettingsC) */
    int32_t     sample_rate;
    double      gain;
    int32_t     polyphony;
    int32_t     interpolation;
    int32_t     cpu_cores;
    uint8_t     reverb; /* 0 or 1 */
    uint8_t     chorus; /* 0 or 1 */
    uint8_t     _pad[6];
    const char* library_path;     /* UTF-8, NULL for auto-discovery */
    size_t      library_path_len; /* bytes, no embedded NUL */
} SymusicFluidSynthSettingsC;

typedef struct SymusicFluidSynthRenderOptionsC {
    size_t  struct_size;       /* must equal sizeof(SymusicFluidSynthRenderOptionsC) */
    uint8_t channels;          /* 1 (mono) or 2 (stereo) */
    uint8_t has_sample_frames; /* 0 or 1 */
    uint8_t _pad[6];
    size_t  sample_frames;
    double  tail_seconds;
} SymusicFluidSynthRenderOptionsC;

typedef struct SymusicFluidSynthAudioC {
    float*  samples;
    size_t  sample_frames;
    size_t  channels;
    int32_t sample_rate;
    void (*release)(struct SymusicFluidSynthAudioC* self);
    void* private_data;
} SymusicFluidSynthAudioC;

SYMUSIC_FS_C_INLINE SymusicFluidSynthSettingsC symusic_fluidsynth_settings_default(void) {
    SymusicFluidSynthSettingsC s;
    s.struct_size      = sizeof(SymusicFluidSynthSettingsC);
    s.sample_rate      = 44100;
    s.gain             = 0.2;
    s.polyphony        = 256;
    s.interpolation    = SYMUSIC_FS_INTERP_FOURTH_ORDER;
    s.cpu_cores        = 1;
    s.reverb           = 0;
    s.chorus           = 0;
    s._pad[0]          = 0;
    s._pad[1]          = 0;
    s._pad[2]          = 0;
    s._pad[3]          = 0;
    s._pad[4]          = 0;
    s._pad[5]          = 0;
    s.library_path     = NULL;
    s.library_path_len = 0;
    return s;
}

SYMUSIC_FS_C_INLINE SymusicFluidSynthRenderOptionsC
symusic_fluidsynth_render_options_default(void) {
    SymusicFluidSynthRenderOptionsC o;
    o.struct_size       = sizeof(SymusicFluidSynthRenderOptionsC);
    o.channels          = 2;
    o.has_sample_frames = 0;
    o._pad[0]           = 0;
    o._pad[1]           = 0;
    o._pad[2]           = 0;
    o._pad[3]           = 0;
    o._pad[4]           = 0;
    o._pad[5]           = 0;
    o.sample_frames     = 0;
    o.tail_seconds      = 1.0;
    return o;
}

/* Create a FluidSynth instance for a UTF-8 SoundFont path (no embedded NUL).
 * settings may be NULL to use defaults. out_error may be NULL. */
int32_t symusic_fluidsynth_create(
    const char*                       soundfont_path,
    size_t                            soundfont_path_len,
    const SymusicFluidSynthSettingsC* settings,
    SymusicFluidSynth**               out_synth,
    SymusicFluidSynthError*           out_error
);

/* Destroy a FluidSynth instance created by symusic_fluidsynth_create (NULL-safe). */
void symusic_fluidsynth_destroy(SymusicFluidSynth* synth);

/* Return the configured sample rate in Hz, or 0 if synth is NULL. */
int32_t symusic_fluidsynth_sample_rate(const SymusicFluidSynth* synth);

/* Render a frozen v1 SymusicCScore snapshot into out_audio.
 * Does NOT take ownership of or call release() on score.
 * On success, caller releases out_audio via out_audio->release(out_audio).
 * options and out_error may be NULL. */
int32_t symusic_fluidsynth_render(
    const SymusicFluidSynth*               synth,
    const SymusicCScore*                   score,
    const SymusicFluidSynthRenderOptionsC* options,
    SymusicFluidSynthAudioC*               out_audio,
    SymusicFluidSynthError*                out_error
);

#undef SYMUSIC_FS_C_INLINE

#ifdef __cplusplus
}
#endif
#endif /* SYMUSIC_FLUIDSYNTH_C_H */
