#include "symusic_fluidsynth/fluid_synth.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

// Canonical opaque struct tags from the FluidSynth 2.x C ABI (<fluidsynth/types.h>),
// declared at global scope so indirect calls match libfluidsynth under Clang -fsanitize=function.
extern "C" {
struct _fluid_hashtable_t;
struct _fluid_synth_t;
using FluidLogFunction = void (*)(int, const char*, void*);
}

#include <variant>

#include "symusic/arrow.h"
#include "symusic/detail/event_fields.h"
#include "symusic/detail/tempo_map.h"

namespace symusic::fluidsynth {
namespace {

constexpr int kFluidError      = 1;   // FLUID_ERR
constexpr int kFluidWarn       = 2;   // FLUID_WARN
constexpr int kMaxChannels     = 256;
constexpr int kMidiKeys        = 128;
constexpr int kDrumBank        = 128;
constexpr int kPitchBendCenter = 8192;
constexpr int kAllNotesOff     = 123;
constexpr int kOmniOff         = 124;

template<typename... Args>
std::string format_msg(Args&&... args) {
    std::ostringstream oss;
    (oss << ... << std::forward<Args>(args));
    return oss.str();
}

std::string path_as_utf8(const std::filesystem::path& path) {
    const auto utf8 = path.u8string();
    return {reinterpret_cast<const char*>(utf8.data()), utf8.size()};
}

void validate_soundfont_regular_file(const std::filesystem::path& path) {
    std::error_code ec;
    const auto      status = std::filesystem::status(path, ec);
    if (ec) {
        if (ec == std::errc::no_such_file_or_directory) {
            throw std::filesystem::filesystem_error("Cannot open SoundFont", path, ec);
        }
        throw std::filesystem::filesystem_error("Cannot inspect SoundFont", path, ec);
    }
    if (!std::filesystem::exists(status)) {
        throw std::filesystem::filesystem_error(
            "Cannot open SoundFont",
            path,
            std::make_error_code(std::errc::no_such_file_or_directory)
        );
    }
    if (!std::filesystem::is_regular_file(status)) {
        const auto error = std::filesystem::is_directory(status) ? std::errc::is_a_directory :
                                                                   std::errc::invalid_argument;
        throw std::filesystem::filesystem_error(
            "soundfont must point to a regular file", path, std::make_error_code(error)
        );
    }
}

[[noreturn]] void throw_soundfont_load_error(
    const std::filesystem::path& path, std::string_view diagnostic
) {
    validate_soundfont_regular_file(path);
#ifdef _WIN32
    std::FILE* file       = nullptr;
    const int  open_error = _wfopen_s(&file, path.c_str(), L"rb");
#else
    auto*     file       = std::fopen(path.c_str(), "rb");
    const int open_error = file ? 0 : errno;
#endif
    if (!file) {
        throw std::filesystem::filesystem_error(
            "Cannot open SoundFont", path, std::error_code(open_error, std::generic_category())
        );
    }
    errno = 0;
    std::fgetc(file);
    const bool read_failed = std::ferror(file);
    const int  read_error  = errno;
    std::fclose(file);
    if (read_failed) {
        const auto code = read_error ? std::error_code(read_error, std::generic_category()) :
                                       std::make_error_code(std::errc::io_error);
        throw std::filesystem::filesystem_error("Cannot read SoundFont", path, code);
    }
    throw std::runtime_error(format_msg(
        "Cannot load SoundFont: soundfont must be loadable by FluidSynth, got ",
        path_as_utf8(path),
        diagnostic.empty() ? "" : ": ",
        diagnostic
    ));
}

// Locate the directory containing the currently loaded shared library / binary containing this
// function so co-located bundled libfluidsynth can be discovered without ever searching CWD.
std::optional<std::filesystem::path> current_module_directory() {
#ifdef _WIN32
    HMODULE    module = nullptr;
    const BOOL ok     = GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&current_module_directory),
        &module
    );
    if (!ok || !module) { return std::nullopt; }
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD len = GetModuleFileNameW(module, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) { return std::nullopt; }
        if (len < buf.size()) {
            buf.resize(len);
            return std::filesystem::path(buf).parent_path();
        }
        if (buf.size() >= 32768) { return std::nullopt; }
        buf.resize(buf.size() * 2);
    }
#else
    Dl_info info{};
    if (dladdr(reinterpret_cast<const void*>(&current_module_directory), &info) == 0
        || info.dli_fname == nullptr || info.dli_fname[0] == '\0') {
        return std::nullopt;
    }
    std::error_code ec;
    const auto      module_path = std::filesystem::weakly_canonical(info.dli_fname, ec);
    if (ec || module_path.empty()) { return std::filesystem::path(info.dli_fname).parent_path(); }
    return module_path.parent_path();
#endif
}

std::mutex& dl_mutex() {
    static std::mutex mutex;
    return mutex;
}

class SharedLibrary {
#ifdef _WIN32
    HMODULE handle_ = nullptr;
#else
    void* handle_ = nullptr;
#endif
    std::string name_;

    bool try_open_path(const std::filesystem::path& path, std::string& error_out) {
        const std::lock_guard lock(dl_mutex());
#ifdef _WIN32
        handle_ = LoadLibraryExW(
            path.c_str(),
            nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS
        );
        if (!handle_) {
            error_out = format_msg("Windows error ", GetLastError());
            return false;
        }
#else
        dlerror();
        handle_ = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!handle_) {
            const char* err = dlerror();
            error_out       = err ? err : "unknown error";
            return false;
        }
#endif
        name_ = path_as_utf8(path);
        return true;
    }

    bool try_open_system_name(const char* soname, std::string& error_out) {
        const std::lock_guard lock(dl_mutex());
#ifdef _WIN32
        std::wstring wide(soname, soname + std::char_traits<char>::length(soname));
        // LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS explicitly avoids CWD.
        handle_ = LoadLibraryExW(
            wide.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS
        );
        if (!handle_) {
            error_out = format_msg("Windows error ", GetLastError());
            return false;
        }
#else
        dlerror();
        handle_ = dlopen(soname, RTLD_NOW | RTLD_LOCAL);
        if (!handle_) {
            const char* err = dlerror();
            error_out       = err ? err : "unknown error";
            return false;
        }
#endif
        name_ = soname;
        return true;
    }

public:
    explicit SharedLibrary(const std::optional<std::filesystem::path>& explicit_path) {
        if (explicit_path.has_value()) {
            if (explicit_path->empty() || !explicit_path->is_absolute()) {
                throw std::invalid_argument("FluidSynth library path must be absolute");
            }
            std::string error;
            if (!try_open_path(*explicit_path, error)) {
                throw std::runtime_error(format_msg(
                    "Cannot load FluidSynth at ", path_as_utf8(*explicit_path), ": ", error
                ));
            }
            return;
        }

        // Resolution order: co-located bundled library -> system FluidSynth (NEVER CWD).
        std::vector<std::string> attempts;
        if (const auto dir = current_module_directory(); dir.has_value() && dir->is_absolute()) {
#ifdef _WIN32
            constexpr std::array<const char*, 2> kBundledNames
                = {"libfluidsynth-3.dll", "fluidsynth.dll"};
#elif defined(__APPLE__)
            constexpr std::array<const char*, 2> kBundledNames
                = {"libfluidsynth.3.dylib", "libfluidsynth.dylib"};
#else
            constexpr std::array<const char*, 2> kBundledNames
                = {"libfluidsynth.so.3", "libfluidsynth.so"};
#endif
            const std::array<std::filesystem::path, 2> search_dirs
                = {*dir / "_vendor" / "fluidsynth", *dir};
            for (const auto& candidate_dir : search_dirs) {
                for (const char* lib_name : kBundledNames) {
                    const auto      candidate = candidate_dir / lib_name;
                    std::error_code ec;
                    if (std::filesystem::is_regular_file(candidate, ec)) {
                        std::string error;
                        if (try_open_path(candidate, error)) { return; }
                        attempts.push_back(format_msg(path_as_utf8(candidate), " (", error, ")"));
                    }
                }
            }
        }

#ifdef _WIN32
        constexpr std::array<const char*, 1> kSystemNames = {"libfluidsynth-3.dll"};
        for (const char* soname : kSystemNames) {
            std::string error;
            if (try_open_system_name(soname, error)) { return; }
            attempts.push_back(format_msg(soname, " (", error, ")"));
        }
#elif defined(__APPLE__)
        constexpr std::array<const char*, 2> kSystemNames
            = {"libfluidsynth.3.dylib", "libfluidsynth.dylib"};
        for (const char* soname : kSystemNames) {
            std::string error;
            if (try_open_system_name(soname, error)) { return; }
            attempts.push_back(format_msg(soname, " (", error, ")"));
        }
        for (const char* brew_path :
             {"/opt/homebrew/lib/libfluidsynth.3.dylib", "/usr/local/lib/libfluidsynth.3.dylib"}) {
            std::error_code ec;
            if (std::filesystem::is_regular_file(brew_path, ec)) {
                std::string error;
                if (try_open_path(brew_path, error)) { return; }
                attempts.push_back(format_msg(brew_path, " (", error, ")"));
            }
        }
#else
        constexpr std::array<const char*, 2> kSystemNames
            = {"libfluidsynth.so.3", "libfluidsynth.so"};
        for (const char* soname : kSystemNames) {
            std::string error;
            if (try_open_system_name(soname, error)) { return; }
            attempts.push_back(format_msg(soname, " (", error, ")"));
        }
#endif

        std::string details;
        for (std::size_t i = 0; i < attempts.size(); ++i) {
            if (i > 0) { details += "; "; }
            details += attempts[i];
        }
        throw std::runtime_error(format_msg(
            "Cannot load FluidSynth 2.6+ shared library (tried co-located and system paths: ",
            details,
            ")"
        ));
    }

    SharedLibrary(const SharedLibrary&)            = delete;
    SharedLibrary& operator=(const SharedLibrary&) = delete;

    ~SharedLibrary() {
        if (!handle_) { return; }
        const std::lock_guard lock(dl_mutex());
#ifdef _WIN32
        FreeLibrary(handle_);
#else
        dlclose(handle_);
#endif
    }

    [[nodiscard]] const std::string& name() const noexcept { return name_; }

    template<typename Signature>
    Signature* symbol(const char* entry) const {
        const std::lock_guard lock(dl_mutex());
#ifdef _WIN32
        const auto address = GetProcAddress(handle_, entry);
#else
        dlerror();
        const auto address = dlsym(handle_, entry);
#endif
        if (!address) {
            throw std::runtime_error(format_msg("FluidSynth at ", name_, " is missing ", entry));
        }
        // POSIX dlsym (void*) and Win32 GetProcAddress (FARPROC) require reinterpret_cast to
        // recover the typed C ABI function pointer.
        return reinterpret_cast<Signature*>(address);
    }
};

// Aliases to the canonical global C ABI opaque types.
using FluidSettings    = _fluid_hashtable_t;
using FluidSynthHandle = _fluid_synth_t;

thread_local std::array<char, 1024>* soundfont_diagnostic = nullptr;

extern "C" {

void capture_fluid_error(int, const char* message, void*) noexcept {
    if (soundfont_diagnostic && (*soundfont_diagnostic)[0] == '\0' && message != nullptr) {
        std::snprintf(soundfont_diagnostic->data(), soundfont_diagnostic->size(), "%s", message);
    }
}

void ignore_fluid_log(int, const char*, void*) noexcept {}

}   // extern "C"

// Same-time dispatch order matches symusic MIDI export instrument-track ordering:
// Bank Select (CC0/CC32) -> Program Change -> remaining ControlChange -> PitchBend -> NoteOff ->
// NoteOn
enum class EventKind : std::uint8_t {
    BankSelect    = 0,
    ProgramChange = 1,
    Control       = 2,
    PitchBend     = 3,
    NoteOff       = 4,
    NoteOn        = 5,
};

struct ScheduledEvent {
    double      time      = 0.0;
    std::size_t frame     = 0;
    int         channel   = 0;
    EventKind   kind      = EventKind::Control;
    int         value     = 0;
    int         parameter = 0;
    std::size_t note_id   = 0;
};

struct ChannelState {
    int                                program          = 0;
    bool                               drum             = false;
    int                                bank_msb         = 0;
    int                                selected_bank    = -1;
    bool                               program_selected = false;
    bool                               silent           = false;
    std::array<std::size_t, kMidiKeys> sounding{};
};

void validate_nonnegative_time(double time, const char* context) {
    if (!std::isfinite(time) || time < 0.0) {
        throw std::invalid_argument(
            format_msg(context, " times must be finite and nonnegative, got ", time)
        );
    }
}

template<symusic::TType T>
void validate_score(const symusic::Score<T>& score) {
    (void)symusic::detail::checked_tpq(score.tpq());
    const auto validate = []<symusic::TimeEvent E>(const symusic::vec<E>& events) {
        for (const E& ev : events) {
            validate_nonnegative_time(static_cast<double>(ev.time), "Audio render");
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (
                    [&]() {
                        if constexpr (!std::same_as<
                                          symusic::detail::EventField<E, I>,
                                          std::string>) {
                            (void)symusic::detail::checked_event_field<E, I>(
                                ev.*std::get<I>(symusic::detail::event_fields<E>).second
                            );
                        }
                    }(),
                    ...);
            }(std::make_index_sequence<symusic::detail::event_field_count<E>>{});
        }
    };
    validate(score.tempos);
    validate(score.time_signatures);
    validate(score.key_signatures);
    validate(score.markers);
    for (const auto& track : score.tracks) {
        (void)symusic::detail::checked_program(track.program);
        (void)symusic::detail::checked_stored_track_channel(track.channel, track.is_drum);
        validate(track.notes);
        validate(track.controls);
        validate(track.pitch_bends);
        validate(track.lyrics);
    }
}

template<symusic::TType T>
bool track_has_audible_notes(const symusic::Track<T>& track) noexcept {
    for (const auto& n : track.notes) {
        if (n.duration > 0 && n.velocity > 0) { return true; }
    }
    return false;
}

std::size_t checked_frame_count(double frames) {
    if (!std::isfinite(frames) || frames < 0.0) {
        throw std::invalid_argument(
            format_msg("Audio render times must be finite and nonnegative, got ", frames)
        );
    }
    // Stereo float32 buffer must fit in std::vector<float> without size_t overflow.
    const double max_frames = static_cast<double>(std::vector<float>().max_size() / 2);
    if (frames >= max_frames) {
        throw std::overflow_error("Audio render length exceeds the sample buffer limit");
    }
    return static_cast<std::size_t>(frames);
}

std::size_t event_frame(double seconds, int sample_rate, int block_size) {
    validate_nonnegative_time(seconds, "Audio render");
    return checked_frame_count(std::ceil(seconds * sample_rate / block_size) * block_size);
}

template<symusic::TType T>
void schedule_track(
    const symusic::Track<T>&     track,
    const auto&                  to_seconds,
    int                          channel,
    int                          sample_rate,
    int                          block_size,
    std::vector<ScheduledEvent>& events
) {
    const auto add
        = [&](
              double sec, EventKind kind, int value, int parameter, std::size_t note_id = 0
          ) -> ScheduledEvent& {
        events.push_back(
            {sec,
             event_frame(sec, sample_rate, block_size),
             channel,
             kind,
             value,
             parameter,
             note_id}
        );
        return events.back();
    };

    // Initial Program Change at time 0 (sorts after any time-0 Bank Select CC0/CC32).
    events.push_back({0.0, 0, channel, EventKind::ProgramChange, 0, 0, 0});

    for (const auto& c : track.controls) {
        const double sec = to_seconds(static_cast<double>(c.time));
        if (c.number == 0u || c.number == 32u) {
            add(sec, EventKind::BankSelect, static_cast<int>(c.number), static_cast<int>(c.value));
            if (sec > 0.0) {
                // Re-emit ProgramChange after mid-track Bank Select so the bank activates.
                add(sec, EventKind::ProgramChange, 0, 0);
            }
        } else {
            add(sec, EventKind::Control, static_cast<int>(c.number), static_cast<int>(c.value));
        }
    }

    for (const auto& p : track.pitch_bends) {
        const double sec = to_seconds(static_cast<double>(p.time));
        add(sec, EventKind::PitchBend, p.value + kPitchBendCenter, 0);
    }

    for (const auto& n : track.notes) {
        if (n.duration <= 0 || n.velocity <= 0) { continue; }
        const double onset_sec = to_seconds(static_cast<double>(n.time));
        const double end_sec
            = to_seconds(static_cast<double>(n.time) + static_cast<double>(n.duration));
        const std::size_t note_id       = events.size() + 1;
        const std::size_t on_frame      = add(onset_sec,
                                              EventKind::NoteOn,
                                              static_cast<int>(n.pitch),
                                              static_cast<int>(n.velocity),
                                              note_id)
                                              .frame;
        const std::size_t min_off_frame = on_frame + static_cast<std::size_t>(block_size);
        ScheduledEvent&   off_event
            = add(end_sec, EventKind::NoteOff, static_cast<int>(n.pitch), 0, note_id);
        off_event.frame = std::max(off_event.frame, min_off_frame);
    }
}

void check_fluid(int status, const char* operation) {
    if (status != 0) { throw std::runtime_error(format_msg("FluidSynth failed to ", operation)); }
}

bool is_valid_interpolation(Interpolation interp) noexcept {
    switch (interp) {
    case Interpolation::None:
    case Interpolation::Linear:
    case Interpolation::FourthOrder:
    case Interpolation::Mid:
    case Interpolation::High:
    case Interpolation::Highest: return true;
    }
    return false;
}

}   // namespace

struct FluidSynth::Backend {
    explicit Backend(const std::optional<std::filesystem::path>& library_path) :
        library(library_path) {
        load(new_fluid_settings, "new_fluid_settings");
        load(delete_fluid_settings, "delete_fluid_settings");
        load(fluid_settings_setnum, "fluid_settings_setnum");
        load(fluid_settings_setint, "fluid_settings_setint");
        load(new_fluid_synth, "new_fluid_synth");
        load(delete_fluid_synth, "delete_fluid_synth");
        load(fluid_synth_sfload, "fluid_synth_sfload");
        load(fluid_synth_set_channel_type, "fluid_synth_set_channel_type");
        load(fluid_synth_program_select, "fluid_synth_program_select");
        load(fluid_synth_noteon, "fluid_synth_noteon");
        load(fluid_synth_noteoff, "fluid_synth_noteoff");
        load(fluid_synth_cc, "fluid_synth_cc");
        load(fluid_synth_pitch_bend, "fluid_synth_pitch_bend");
        load(fluid_synth_all_notes_off, "fluid_synth_all_notes_off");
        load(fluid_synth_get_internal_bufsize, "fluid_synth_get_internal_bufsize");
        load(fluid_synth_set_interp_method, "fluid_synth_set_interp_method");
        load(fluid_synth_write_float, "fluid_synth_write_float");
        FluidLogFunction (*fluid_set_log_function)(int, FluidLogFunction, void*);
        load(fluid_set_log_function, "fluid_set_log_function");

        const std::lock_guard lock(lifecycle_mutex);
        if (live_backends == 0) {
            fluid_set_log_function(kFluidError, capture_fluid_error, nullptr);
            fluid_set_log_function(kFluidWarn, ignore_fluid_log, nullptr);
        }
        ++live_backends;
    }

    ~Backend() {
        const std::lock_guard lock(lifecycle_mutex);
        --live_backends;
    }

    template<typename F>
    void load(F*& function, const char* name) const {
        function = library.symbol<F>(name);
    }

    struct FluidLibrary : SharedLibrary {
        explicit FluidLibrary(const std::optional<std::filesystem::path>& path) :
            SharedLibrary(path) {
            int major = 0, minor = 0, patch = 0;
            symbol<void(int*, int*, int*)>("fluid_version")(&major, &minor, &patch);
            if (major != 2 || minor < 6) {
                throw std::runtime_error(format_msg(
                    "FluidSynth at ",
                    name(),
                    " reports ",
                    major,
                    ".",
                    minor,
                    ".",
                    patch,
                    ". Expected 2.6.0 or a later 2.x release."
                ));
            }
        }
    };

    FluidLibrary library;

    inline static std::mutex  lifecycle_mutex;
    inline static std::size_t live_backends = 0;

    FluidSettings* (*new_fluid_settings)();
    void (*delete_fluid_settings)(FluidSettings*);
    int (*fluid_settings_setnum)(FluidSettings*, const char*, double);
    int (*fluid_settings_setint)(FluidSettings*, const char*, int);
    FluidSynthHandle* (*new_fluid_synth)(FluidSettings*);
    void (*delete_fluid_synth)(FluidSynthHandle*);
    int (*fluid_synth_sfload)(FluidSynthHandle*, const char*, int);
    int (*fluid_synth_set_channel_type)(FluidSynthHandle*, int, int);
    int (*fluid_synth_program_select)(FluidSynthHandle*, int, int, int, int);
    int (*fluid_synth_noteon)(FluidSynthHandle*, int, int, int);
    int (*fluid_synth_noteoff)(FluidSynthHandle*, int, int);
    int (*fluid_synth_cc)(FluidSynthHandle*, int, int, int);
    int (*fluid_synth_pitch_bend)(FluidSynthHandle*, int, int);
    int (*fluid_synth_all_notes_off)(FluidSynthHandle*, int);
    int (*fluid_synth_get_internal_bufsize)(FluidSynthHandle*);
    int (*fluid_synth_set_interp_method)(FluidSynthHandle*, int, int);
    int (*fluid_synth_write_float)(FluidSynthHandle*, int, void*, int, int, void*, int, int);

    void select_program(
        FluidSynthHandle* synth, int index, int font_id, ChannelState& channel
    ) const {
        if (channel.drum) {
            if (channel.program_selected) { return; }
            channel.program_selected = true;
            channel.selected_bank    = kDrumBank;
            if (fluid_synth_program_select(synth, index, font_id, kDrumBank, channel.program)
                == 0) {
                channel.silent = false;
                return;
            }
            if (channel.program != 0
                && fluid_synth_program_select(synth, index, font_id, kDrumBank, 0) == 0) {
                channel.silent = false;
                return;
            }
            // No (128, 0) Standard Kit preset: drum notes stay silent rather than playing melodic.
            channel.silent = true;
            return;
        }

        const int target_bank = channel.bank_msb;
        if (channel.program_selected && channel.selected_bank == target_bank) { return; }

        if (fluid_synth_program_select(synth, index, font_id, target_bank, channel.program) == 0) {
            channel.selected_bank    = target_bank;
            channel.program_selected = true;
            channel.silent           = false;
            return;
        }
        if (target_bank != 0
            && fluid_synth_program_select(synth, index, font_id, 0, channel.program) == 0) {
            channel.selected_bank    = target_bank;
            channel.program_selected = true;
            channel.silent           = false;
            return;
        }
        if ((target_bank != 0 || channel.program != 0)
            && fluid_synth_program_select(synth, index, font_id, 0, 0) == 0) {
            channel.selected_bank    = target_bank;
            channel.program_selected = true;
            channel.silent           = false;
            return;
        }
        throw std::invalid_argument(format_msg(
            "SoundFont has no melodic preset for bank ",
            target_bank,
            ", program ",
            channel.program,
            " and no GM fallback preset (0, 0)"
        ));
    }

    void dispatch(
        FluidSynthHandle* synth, int font_id, ChannelState& channel, const ScheduledEvent& event
    ) const {
        const auto [time, frame, index, kind, value, parameter, note_id] = event;
        switch (kind) {
        case EventKind::BankSelect:
            if (!channel.drum && value == 0) { channel.bank_msb = parameter; }
            check_fluid(
                fluid_synth_cc(synth, index, value, parameter), "send a bank select control change"
            );
            break;
        case EventKind::ProgramChange: select_program(synth, index, font_id, channel); break;
        case EventKind::Control:
            // Omni and Mono/Poly mode messages also release notes. Keep that effect local and
            // leave FluidSynth's channel groups untouched.
            if (value >= kOmniOff) {
                check_fluid(fluid_synth_cc(synth, index, kAllNotesOff, 0), "release notes");
            } else {
                check_fluid(
                    fluid_synth_cc(synth, index, value, parameter), "send a control change"
                );
            }
            break;
        case EventKind::PitchBend:
            check_fluid(fluid_synth_pitch_bend(synth, index, value), "send a pitch bend");
            break;
        case EventKind::NoteOff:
            if (channel.sounding[static_cast<std::size_t>(value)] == note_id) {
                // FluidSynth can also end a voice before its scheduled note-off.
                fluid_synth_noteoff(synth, index, value);
                channel.sounding[static_cast<std::size_t>(value)] = 0;
            }
            break;
        case EventKind::NoteOn:
            if (!channel.program_selected) { select_program(synth, index, font_id, channel); }
            if (channel.silent) { return; }
            check_fluid(fluid_synth_noteon(synth, index, value, parameter), "start a note");
            // A retrigger ends the previous voice for this key.
            channel.sounding[static_cast<std::size_t>(value)] = note_id;
            break;
        }
    }

    template<symusic::TType T>
    AudioBuffer render(
        const symusic::Score<T>&     score,
        const std::filesystem::path& soundfont,
        const FluidSynthSettings&    config,
        const RenderOptions&         options
    ) const {
        if (options.channels != AudioChannels::Mono && options.channels != AudioChannels::Stereo) {
            throw std::invalid_argument(format_msg(
                "channels must be 1 (Mono) or 2 (Stereo), got ", static_cast<int>(options.channels)
            ));
        }
        if (!std::isfinite(options.tail_seconds) || options.tail_seconds < 0.0) {
            throw std::invalid_argument(format_msg(
                "tail_seconds must be finite and nonnegative, got ", options.tail_seconds
            ));
        }

        validate_score(score);

        const std::size_t out_channels = static_cast<std::size_t>(options.channels);
        if (options.sample_frames.has_value()) {
            const std::size_t max_frames = std::vector<float>().max_size() / 2;
            if (*options.sample_frames > max_frames) {
                throw std::overflow_error("Audio render length exceeds the sample buffer limit");
            }
        }

        std::vector<ChannelState> channels;
        std::vector<std::size_t>  active_track_indices;
        for (std::size_t i = 0; i < score.tracks.size(); ++i) {
            const auto& track = score.tracks[i];
            if (track_has_audible_notes(track)) {
                channels.push_back(
                    {static_cast<int>(track.program), track.is_drum, 0, -1, false, false, {}}
                );
                active_track_indices.push_back(i);
            }
        }
        if (channels.size() > kMaxChannels) {
            throw std::invalid_argument(format_msg(
                "FluidSynth supports up to 256 note-bearing tracks, got ", channels.size()
            ));
        }

        // Reject directories, FIFOs, and missing files before FluidSynth opens the path.
        validate_soundfont_regular_file(soundfont);

        const int channel_count = static_cast<int>(channels.size());

        // Initialization (including driver/settings probing in system FluidSynth builds) uses
        // shared global state, and SoundFont teardown can free a cached sample before a concurrent
        // load finishes acquiring its reference. Keep settings/synth lifecycle serialized while
        // audio synthesis itself runs lock-free in parallel across threads.
        // FluidSynth borrows the settings pointer for the lifetime of synth, so declare settings
        // BEFORE synth (destroying synth first, then settings) and OUTSIDE the lock scope so
        // exception unwinding releases the lock before running destructors.
        const auto destroy_settings = [this](FluidSettings* s) {
            const std::lock_guard lock(lifecycle_mutex);
            delete_fluid_settings(s);
        };
        const auto destroy_synth = [this](FluidSynthHandle* state) {
            const std::lock_guard lock(lifecycle_mutex);
            delete_fluid_synth(state);
        };
        std::unique_ptr<FluidSettings, decltype(destroy_settings)> settings(
            nullptr, destroy_settings
        );
        std::unique_ptr<FluidSynthHandle, decltype(destroy_synth)> synth(nullptr, destroy_synth);
        int                                                        font_id = -1;
        std::array<char, 1024>                                     diagnostic{};
        {
            const std::lock_guard lock(lifecycle_mutex);
            settings.reset(new_fluid_settings());
            if (!settings) { throw std::runtime_error("Cannot allocate FluidSynth settings"); }

            const auto set_int = [&](const char* setting, int value) {
                check_fluid(fluid_settings_setint(settings.get(), setting, value), setting);
            };
            const auto set_num = [&](const char* setting, double value) {
                check_fluid(fluid_settings_setnum(settings.get(), setting, value), setting);
            };

            set_num("synth.sample-rate", static_cast<double>(config.sample_rate));
            set_num("synth.gain", config.gain);
            set_int("synth.polyphony", config.polyphony);
            set_int("synth.midi-channels", std::max(16, (channel_count + 15) / 16 * 16));
            set_int("synth.cpu-cores", config.cpu_cores);
            set_int("synth.min-note-length", 0);
            set_int("synth.reverb.active", config.reverb ? 1 : 0);
            set_int("synth.chorus.active", config.chorus ? 1 : 0);

            synth.reset(new_fluid_synth(settings.get()));
            if (!synth) { throw std::runtime_error("Cannot initialize FluidSynth"); }
            const auto filename  = path_as_utf8(soundfont);
            soundfont_diagnostic = &diagnostic;
            font_id              = fluid_synth_sfload(synth.get(), filename.c_str(), 0);
            soundfont_diagnostic = nullptr;
        }
        if (font_id < 0) { throw_soundfont_load_error(soundfont, diagnostic.data()); }

        auto* state = synth.get();
        check_fluid(
            fluid_synth_set_interp_method(state, -1, static_cast<int>(config.interpolation)),
            "set interpolation method"
        );
        const int block_size = fluid_synth_get_internal_bufsize(state);
        if (block_size <= 0) {
            throw std::runtime_error("FluidSynth reported an invalid rendering block size");
        }

        const auto to_seconds = [&] {
            if constexpr (std::same_as<T, symusic::Second>) {
                return [](double time) { return time; };
            } else {
                return
                    [map = symusic::detail::TempoMap<T>(score.tpq(), score.tempos)](double time) {
                        return map.to_seconds_f64(time);
                    };
            }
        }();
        std::vector<ScheduledEvent> events;
        for (int idx = 0; idx < channel_count; ++idx) {
            check_fluid(
                fluid_synth_set_channel_type(
                    state, idx, channels[static_cast<std::size_t>(idx)].drum ? 1 : 0
                ),
                "set channel type"
            );
            schedule_track(
                score.tracks[active_track_indices[static_cast<std::size_t>(idx)]],
                to_seconds,
                idx,
                config.sample_rate,
                block_size,
                events
            );
        }

        std::stable_sort(
            events.begin(), events.end(), [](const ScheduledEvent& a, const ScheduledEvent& b) {
                return std::tie(a.frame, a.time, a.kind) < std::tie(b.frame, b.time, b.kind);
            }
        );

        std::size_t total_frames = 0;
        if (options.sample_frames.has_value()) {
            total_frames = *options.sample_frames;
            if (total_frames == 0) { return AudioBuffer{{}, out_channels, config.sample_rate}; }
            if (events.empty()) {
                return AudioBuffer{
                    std::vector<float>(total_frames * out_channels, 0.0f),
                    out_channels,
                    config.sample_rate,
                };
            }
        } else {
            if (events.empty()) { return AudioBuffer{{}, out_channels, config.sample_rate}; }
            const std::size_t last_frame = events.back().frame;
            const std::size_t tail
                = checked_frame_count(std::round(options.tail_seconds * config.sample_rate));
            const std::size_t max_frames = std::vector<float>().max_size() / 2;
            if (last_frame > max_frames || tail > max_frames - last_frame) {
                throw std::overflow_error("Audio render length exceeds the sample buffer limit");
            }
            total_frames = last_frame + tail;
        }

        AudioBuffer audio{std::vector<float>(total_frames * 2), 2, config.sample_rate};
        std::size_t written = 0;
        // Keep writes block-aligned while dispatching events.
        const int  max_write   = std::numeric_limits<int>::max() / block_size * block_size;
        const auto write_until = [&](std::size_t target_frame) {
            while (written < target_frame) {
                const int count = static_cast<int>(
                    std::min(target_frame - written, static_cast<std::size_t>(max_write))
                );
                float* out = audio.samples.data() + written * 2;
                check_fluid(
                    fluid_synth_write_float(state, count, out, 0, 2, out, 1, 2), "render audio"
                );
                written += static_cast<std::size_t>(count);
            }
        };

        for (const auto& event : events) {
            if (event.frame >= total_frames) { break; }
            write_until(event.frame);
            dispatch(state, font_id, channels[static_cast<std::size_t>(event.channel)], event);
        }
        // Unclosed CC64 >= 64 presses are intentionally NOT auto-released here so sustained notes
        // ring or decay naturally through tail_seconds (or stop cleanly at sample_frames).
        write_until(total_frames);

        if (options.channels == AudioChannels::Mono) {
            for (std::size_t frame = 0; frame < total_frames; ++frame) {
                audio.samples[frame]
                    = (audio.samples[frame * 2] + audio.samples[frame * 2 + 1]) * 0.5f;
            }
            audio.samples.resize(total_frames);
            audio.channels = 1;
        }
        return audio;
    }
};

FluidSynth::FluidSynth(const std::filesystem::path& soundfont, const FluidSynthSettings& settings) :
    settings_(settings) {
    if (settings_.sample_rate < 8000 || settings_.sample_rate > 96000) {
        throw std::invalid_argument(format_msg(
            "sample_rate must be in the range 8000 to 96000 Hz, got ", settings_.sample_rate
        ));
    }
    if (!std::isfinite(settings_.gain) || settings_.gain < 0.0 || settings_.gain > 10.0) {
        throw std::invalid_argument(
            format_msg("gain must be finite and in the range 0.0 to 10.0, got ", settings_.gain)
        );
    }
    if (settings_.polyphony < 1 || settings_.polyphony > 65535) {
        throw std::invalid_argument(
            format_msg("polyphony must be in the range 1 to 65535, got ", settings_.polyphony)
        );
    }
    if (!is_valid_interpolation(settings_.interpolation)) {
        throw std::invalid_argument(format_msg(
            "Unsupported interpolation method, got ", static_cast<int>(settings_.interpolation)
        ));
    }
    if (settings_.cpu_cores < 1 || settings_.cpu_cores > 256) {
        throw std::invalid_argument(
            format_msg("cpu_cores must be in the range 1 to 256, got ", settings_.cpu_cores)
        );
    }
    if (settings_.library_path.has_value()
        && (settings_.library_path->empty() || !settings_.library_path->is_absolute())) {
        throw std::invalid_argument("FluidSynth library path must be absolute");
    }

    soundfont_ = std::filesystem::absolute(soundfont);
    if (!std::filesystem::exists(soundfont_)) {
        throw std::filesystem::filesystem_error(
            "SoundFont file does not exist",
            soundfont_,
            std::make_error_code(std::errc::no_such_file_or_directory)
        );
    }

    backend_ = std::make_shared<Backend>(settings_.library_path);
}

int FluidSynth::sample_rate() const noexcept { return settings_.sample_rate; }

const FluidSynthSettings& FluidSynth::settings() const noexcept { return settings_; }

const std::filesystem::path& FluidSynth::soundfont() const noexcept { return soundfont_; }

AudioBuffer FluidSynth::render(
    const symusic::Score<symusic::Tick>& score, const RenderOptions& options
) const {
    return backend_->render(score, soundfont_, settings_, options);
}

AudioBuffer FluidSynth::render(
    const symusic::Score<symusic::Quarter>& score, const RenderOptions& options
) const {
    return backend_->render(score, soundfont_, settings_, options);
}

AudioBuffer FluidSynth::render(
    const symusic::Score<symusic::Second>& score, const RenderOptions& options
) const {
    return backend_->render(score, soundfont_, settings_, options);
}

AudioBuffer FluidSynth::render(
    const ArrowSchema& schema, const ArrowArray& array, const RenderOptions& options
) const {
    return std::visit(
        [&](const auto& sc) { return render(sc, options); },
        symusic::score_from_arrow(schema, array)
    );
}

}   // namespace symusic::fluidsynth
