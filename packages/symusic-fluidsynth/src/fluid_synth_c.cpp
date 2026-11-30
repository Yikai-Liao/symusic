#include "symusic_fluidsynth/fluid_synth_c.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>

#include "symusic_fluidsynth/fluid_synth.h"

struct SymusicFluidSynth {
    symusic::fluidsynth::FluidSynth impl;

    SymusicFluidSynth(
        const std::filesystem::path& sf, const symusic::fluidsynth::FluidSynthSettings& cfg
    ) : impl(sf, cfg) {}
};

namespace {

void clear_error(SymusicFluidSynthError* err) noexcept {
    if (!err) { return; }
    err->code       = SYMUSIC_FS_OK;
    err->os_errno   = 0;
    err->message[0] = '\0';
}

int32_t set_error(
    SymusicFluidSynthError* err, int32_t code, int32_t os_errno, const char* msg
) noexcept {
    if (err) {
        err->code     = code;
        err->os_errno = os_errno;
        std::snprintf(err->message, sizeof(err->message), "%s", msg ? msg : "");
    }
    return code;
}

int32_t translate_exception(SymusicFluidSynthError* err) noexcept {
    try {
        throw;
    } catch (const std::invalid_argument& e) {
        return set_error(err, SYMUSIC_FS_INVALID_ARGUMENT, 0, e.what());
    } catch (const std::overflow_error& e) {
        return set_error(err, SYMUSIC_FS_OVERFLOW, 0, e.what());
    } catch (const std::filesystem::filesystem_error& e) {
        const auto cond = e.code().default_error_condition();
        const int  no   = cond.category() == std::generic_category() ? cond.value() : EIO;
        return set_error(err, SYMUSIC_FS_IO_ERROR, static_cast<int32_t>(no), e.what());
    } catch (const std::bad_alloc& e) {
        return set_error(err, SYMUSIC_FS_OUT_OF_MEMORY, 0, e.what());
    } catch (const std::runtime_error& e) {
        return set_error(err, SYMUSIC_FS_RUNTIME_ERROR, 0, e.what());
    } catch (const std::exception& e) {
        return set_error(err, SYMUSIC_FS_RUNTIME_ERROR, 0, e.what());
    } catch (...) { return set_error(err, SYMUSIC_FS_RUNTIME_ERROR, 0, "Unknown C++ exception"); }
}

std::filesystem::path decode_utf8_path(const char* ptr, size_t len, const char* name) {
    if (ptr == nullptr || len == 0) {
        throw std::invalid_argument(std::string(name) + " must not be null or empty");
    }
    if (std::memchr(ptr, '\0', len) != nullptr) {
        throw std::invalid_argument(std::string(name) + " must not contain embedded NUL bytes");
    }
    const std::u8string u8(
        reinterpret_cast<const char8_t*>(ptr), reinterpret_cast<const char8_t*>(ptr) + len
    );
    return std::filesystem::path(u8);
}

void release_audio_buffer(SymusicFluidSynthAudioC* self) noexcept {
    if (!self) { return; }
    delete static_cast<symusic::fluidsynth::AudioBuffer*>(self->private_data);
    SymusicFluidSynthAudioC empty{};
    *self = empty;
}

}   // namespace

extern "C" {

int32_t symusic_fluidsynth_create(
    const char*                       soundfont_path,
    size_t                            soundfont_path_len,
    const SymusicFluidSynthSettingsC* settings,
    SymusicFluidSynth**               out_synth,
    SymusicFluidSynthError*           out_error
) {
    clear_error(out_error);
    if (!out_synth) {
        return set_error(out_error, SYMUSIC_FS_INVALID_ARGUMENT, 0, "out_synth must not be null");
    }
    *out_synth = nullptr;

    try {
        const auto sf_path = decode_utf8_path(soundfont_path, soundfont_path_len, "soundfont_path");
        symusic::fluidsynth::FluidSynthSettings cpp_settings{};
        if (settings != nullptr) {
            if (settings->struct_size != sizeof(SymusicFluidSynthSettingsC)) {
                throw std::invalid_argument("SymusicFluidSynthSettingsC struct_size mismatch");
            }
            if (settings->reverb > 1u || settings->chorus > 1u) {
                throw std::invalid_argument("reverb and chorus flags must be 0 or 1");
            }
            cpp_settings.sample_rate = settings->sample_rate;
            cpp_settings.gain        = settings->gain;
            cpp_settings.polyphony   = settings->polyphony;
            cpp_settings.interpolation
                = static_cast<symusic::fluidsynth::Interpolation>(settings->interpolation);
            cpp_settings.cpu_cores = settings->cpu_cores;
            cpp_settings.reverb    = settings->reverb != 0u;
            cpp_settings.chorus    = settings->chorus != 0u;
            if (settings->library_path != nullptr || settings->library_path_len != 0) {
                cpp_settings.library_path = decode_utf8_path(
                    settings->library_path, settings->library_path_len, "library_path"
                );
            }
        }
        auto created = std::make_unique<SymusicFluidSynth>(sf_path, cpp_settings);
        *out_synth   = created.release();
        return SYMUSIC_FS_OK;
    } catch (...) { return translate_exception(out_error); }
}

void symusic_fluidsynth_destroy(SymusicFluidSynth* synth) { delete synth; }

int32_t symusic_fluidsynth_sample_rate(const SymusicFluidSynth* synth) {
    if (!synth) { return 0; }
    return synth->impl.sample_rate();
}

int32_t symusic_fluidsynth_render(
    const SymusicFluidSynth*               synth,
    const SymusicCScore*                   score,
    const SymusicFluidSynthRenderOptionsC* options,
    SymusicFluidSynthAudioC*               out_audio,
    SymusicFluidSynthError*                out_error
) {
    clear_error(out_error);
    if (out_audio) {
        SymusicFluidSynthAudioC empty{};
        *out_audio = empty;
    }
    if (!synth) {
        return set_error(out_error, SYMUSIC_FS_INVALID_ARGUMENT, 0, "synth must not be null");
    }
    if (!score) {
        return set_error(out_error, SYMUSIC_FS_INVALID_ARGUMENT, 0, "score must not be null");
    }
    if (!out_audio) {
        return set_error(out_error, SYMUSIC_FS_INVALID_ARGUMENT, 0, "out_audio must not be null");
    }

    try {
        symusic::fluidsynth::RenderOptions cpp_opts{};
        if (options != nullptr) {
            if (options->struct_size != sizeof(SymusicFluidSynthRenderOptionsC)) {
                throw std::invalid_argument("SymusicFluidSynthRenderOptionsC struct_size mismatch");
            }
            if (options->has_sample_frames > 1u) {
                throw std::invalid_argument("has_sample_frames must be 0 or 1");
            }
            cpp_opts.channels = static_cast<symusic::fluidsynth::AudioChannels>(options->channels);
            if (options->has_sample_frames != 0u) {
                cpp_opts.sample_frames = options->sample_frames;
            }
            cpp_opts.tail_seconds = options->tail_seconds;
        }

        auto owned = std::make_unique<symusic::fluidsynth::AudioBuffer>(
            synth->impl.render(*score, cpp_opts)
        );
        out_audio->samples       = owned->samples.empty() ? nullptr : owned->samples.data();
        out_audio->sample_frames = owned->sample_frames();
        out_audio->channels      = owned->channels;
        out_audio->sample_rate   = owned->sample_rate;
        out_audio->release       = &release_audio_buffer;
        out_audio->private_data  = owned.release();
        return SYMUSIC_FS_OK;
    } catch (...) { return translate_exception(out_error); }
}

}   // extern "C"
