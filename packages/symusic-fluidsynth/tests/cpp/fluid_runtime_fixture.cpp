// Mock FluidSynth 2.6+ runtime shared library for deterministic C++ and C99 unit tests.
// Resolves the full dynamically loaded API and simulates concurrency hazards, preset fallback,
// event ordering, and simple audio rendering.
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

extern "C" {

struct _fluid_hashtable_t {
    double sample_rate = 44100.0;
    double gain        = 0.2;
    int    polyphony   = 256;
    int    cpu_cores   = 1;
    int    reverb      = 0;
    int    chorus      = 0;
    int    channels    = 16;
};

struct _fluid_synth_t {
    _fluid_hashtable_t settings{};
    int                interp       = 4;
    bool               no_gm        = false;
    bool               no_drum      = false;
    bool               only_bank1   = false;
    int                active_notes = 0;
    bool               sustain_held = false;
    int                sustained    = 0;
    int                selected_bank[256]{};
    int                selected_prog[256]{};
    int                channel_type[256]{};
};

}   // extern "C"

namespace {

using FluidSettings = _fluid_hashtable_t;
using FluidSynth    = _fluid_synth_t;

std::atomic_flag initializing            = ATOMIC_FLAG_INIT;
std::atomic<int> sample_cache_operations = 0;

bool ends_with(const char* str, const char* suffix) {
    if (!str || !suffix) { return false; }
    const std::size_t len = std::strlen(str);
    const std::size_t suf = std::strlen(suffix);
    return len >= suf && std::strcmp(str + (len - suf), suffix) == 0;
}

}   // namespace

extern "C" {

void fluid_version(int* major, int* minor, int* patch) {
    *major = 2;
    *minor = 6;
    *patch = 3;
}

FluidSettings* new_fluid_settings() { return new FluidSettings; }
void           delete_fluid_settings(FluidSettings* settings) { delete settings; }

int fluid_settings_setnum(FluidSettings* s, const char* name, double val) {
    if (!s || !name) { return -1; }
    if (std::strcmp(name, "synth.sample-rate") == 0) { s->sample_rate = val; }
    if (std::strcmp(name, "synth.gain") == 0) { s->gain = val; }
    return 0;
}

int fluid_settings_setint(FluidSettings* s, const char* name, int val) {
    if (!s || !name) { return -1; }
    if (std::strcmp(name, "synth.polyphony") == 0) { s->polyphony = val; }
    if (std::strcmp(name, "synth.cpu-cores") == 0) { s->cpu_cores = val; }
    if (std::strcmp(name, "synth.reverb.active") == 0) { s->reverb = val; }
    if (std::strcmp(name, "synth.chorus.active") == 0) { s->chorus = val; }
    if (std::strcmp(name, "synth.midi-channels") == 0) { s->channels = val; }
    return 0;
}

FluidSynth* new_fluid_synth(FluidSettings* s) {
    if (initializing.test_and_set()) { return nullptr; }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    initializing.clear();
    auto* synth = new FluidSynth;
    if (s) { synth->settings = *s; }
    return synth;
}

void delete_fluid_synth(FluidSynth* synth) {
    ++sample_cache_operations;
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    delete synth;
    --sample_cache_operations;
}

int fluid_synth_sfload(FluidSynth* synth, const char* path, int) {
    const bool overlaps_teardown = ++sample_cache_operations > 1;
    --sample_cache_operations;
    if (overlaps_teardown || !synth || !path) { return -1; }
    if (ends_with(path, "malformed.sf2")) { return -1; }
    synth->no_gm      = ends_with(path, "no_gm.sf2");
    synth->no_drum    = ends_with(path, "no_drum.sf2");
    synth->only_bank1 = ends_with(path, "only_bank1.sf2");
    return 1;
}

using FluidLogFunction = void (*)(int, const char*, void*);
FluidLogFunction fluid_set_log_function(int, FluidLogFunction, void*) { return nullptr; }

int fluid_synth_set_channel_type(FluidSynth* s, int chan, int type) {
    if (!s || chan < 0 || chan >= 256) { return -1; }
    s->channel_type[chan] = type;
    return 0;
}

int fluid_synth_program_select(FluidSynth* s, int chan, int, int bank, int prog) {
    if (!s || chan < 0 || chan >= 256) { return -1; }
    if (bank == 128) {
        if (s->no_drum) { return -1; }
        if (prog != 0 && prog != 1) { return -1; }
        s->selected_bank[chan] = bank;
        s->selected_prog[chan] = prog;
        return 0;
    }
    if (s->no_gm) { return -1; }
    if (s->only_bank1) {
        if (bank == 1 && prog == 5) {
            s->selected_bank[chan] = bank;
            s->selected_prog[chan] = prog;
            return 0;
        }
        return -1;
    }
    // Standard mock presets: (0,0), (0,1), (1,0).
    if ((bank == 0 && (prog == 0 || prog == 1)) || (bank == 1 && prog == 0)) {
        s->selected_bank[chan] = bank;
        s->selected_prog[chan] = prog;
        return 0;
    }
    return -1;
}

int fluid_synth_noteon(FluidSynth* s, int chan, int, int vel) {
    if (!s || chan < 0 || chan >= 256) { return -1; }
    if (vel > 0) { ++s->active_notes; }
    return 0;
}

int fluid_synth_noteoff(FluidSynth* s, int, int) {
    if (!s) { return -1; }
    if (s->active_notes > 0) {
        --s->active_notes;
        if (s->sustain_held) { ++s->sustained; }
    }
    return 0;
}

int fluid_synth_cc(FluidSynth* s, int, int ctrl, int val) {
    if (!s) { return -1; }
    if (ctrl == 64) {
        s->sustain_held = val >= 64;
        if (!s->sustain_held) { s->sustained = 0; }
    }
    return 0;
}

int fluid_synth_pitch_bend(FluidSynth*, int, int) { return 0; }
int fluid_synth_all_notes_off(FluidSynth* s, int) {
    if (s) { s->active_notes = 0; }
    return 0;
}
int fluid_synth_get_internal_bufsize(FluidSynth*) { return 64; }
int fluid_synth_set_interp_method(FluidSynth* s, int, int method) {
    if (!s) { return -1; }
    s->interp = method;
    return 0;
}

int fluid_synth_write_float(
    FluidSynth* s, int len, void* lout, int loff, int lincr, void* rout, int roff, int rincr
) {
    if (!s || len < 0) { return -1; }
    auto*       lbuf = static_cast<float*>(lout);
    auto*       rbuf = static_cast<float*>(rout);
    const float amp
        = (s->active_notes > 0 || s->sustained > 0) ? static_cast<float>(s->settings.gain) : 0.0f;
    for (int i = 0; i < len; ++i) {
        lbuf[loff + i * lincr] = amp;
        rbuf[roff + i * rincr] = amp;
    }
    return 0;
}

}   // extern "C"
