#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <symusic/c_score_abi.h>
#include <symusic_fluidsynth/fluid_synth_c.h>

int main(void) {
    SymusicFluidSynthSettingsC      settings = symusic_fluidsynth_settings_default();
    SymusicFluidSynthRenderOptionsC opts     = symusic_fluidsynth_render_options_default();
    SymusicFluidSynthError          err;
    SymusicFluidSynth*              synth = NULL;
    SymusicFluidSynthAudioC         audio;
    SymusicCNote                    note;
    SymusicCTrack                   track;
    SymusicCScore                   score;
    int32_t                         rc;
    const char*                     runtime_path = SYMUSIC_TEST_FLUID_RUNTIME;
    const char                      bad_nul[5]   = {'a', '\0', 'b', 'c', '\0'};

    /* Reject embedded NUL in UTF-8 path. */
    rc = symusic_fluidsynth_create(bad_nul, 4, NULL, &synth, &err);
    assert(rc == SYMUSIC_FS_INVALID_ARGUMENT);
    assert(synth == NULL);

    /* Create synth using mock runtime path (also exists as a regular file for soundfont). */
    settings.sample_rate      = 22050;
    settings.gain             = 0.3;
    settings.interpolation    = SYMUSIC_FS_INTERP_HIGHEST;
    settings.library_path     = runtime_path;
    settings.library_path_len = strlen(runtime_path);

    rc = symusic_fluidsynth_create(runtime_path, strlen(runtime_path), &settings, &synth, &err);
    assert(rc == SYMUSIC_FS_OK);
    assert(synth != NULL);
    assert(symusic_fluidsynth_sample_rate(synth) == 22050);

    memset(&note, 0, sizeof(note));
    note.time_bits     = symusic_c_time_from_tick(0);
    note.duration_bits = symusic_c_time_from_tick(480);
    note.pitch         = 69;
    note.velocity      = 100;

    memset(&track, 0, sizeof(track));
    track.program    = 0;
    track.is_drum    = 0;
    track.notes      = &note;
    track.note_count = 1;

    memset(&score, 0, sizeof(score));
    score.struct_size = sizeof(SymusicCScore);
    score.abi_version = SYMUSIC_C_ABI_VERSION;
    score.flags       = 0;
    score.tpq         = 480;
    score.ttype       = SYMUSIC_TTYPE_TICK;
    score.tracks      = &track;
    score.track_count = 1;

    opts.channels          = 2;
    opts.has_sample_frames = 1;
    opts.sample_frames     = 256;

    rc = symusic_fluidsynth_render(synth, &score, &opts, &audio, &err);
    assert(rc == SYMUSIC_FS_OK);
    assert(audio.sample_frames == 256);
    assert(audio.channels == 2);
    assert(audio.sample_rate == 22050);
    assert(audio.samples != NULL);
    assert(audio.samples[0] > 0.0f);
    assert(audio.release != NULL);
    audio.release(&audio);
    assert(audio.samples == NULL);
    assert(audio.release == NULL);

    /* Invalid channels fails cleanly. */
    opts.channels = 3;
    rc            = symusic_fluidsynth_render(synth, &score, &opts, &audio, &err);
    assert(rc == SYMUSIC_FS_INVALID_ARGUMENT);
    assert(err.code == SYMUSIC_FS_INVALID_ARGUMENT);

    symusic_fluidsynth_destroy(synth);
    symusic_fluidsynth_destroy(NULL);
    return 0;
}
