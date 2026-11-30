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

namespace symusic::fluidsynth {
namespace {

constexpr int    kFluidError      = 1;   // FLUID_ERR
constexpr int    kFluidWarn       = 2;   // FLUID_WARN
constexpr int    kMaxChannels     = 256;
constexpr int    kMidiKeys        = 128;
constexpr int    kDrumBank        = 128;
constexpr int    kPitchBendCenter = 8192;
constexpr int    kAllNotesOff     = 123;
constexpr int    kOmniOff         = 124;
constexpr double kDefaultMspq     = 500000.0;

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

// Strict RFC 3629 UTF-8 validation for C ABI strings (track names, lyrics, markers).
bool is_valid_utf8(const std::uint8_t* data, std::size_t len) noexcept {
    std::size_t i = 0;
    while (i < len) {
        const std::uint8_t c = data[i];
        if (c <= 0x7Fu) {
            ++i;
        } else if (c >= 0xC2u && c <= 0xDFu) {
            if (i + 1 >= len || (data[i + 1] & 0xC0u) != 0x80u) { return false; }
            i += 2;
        } else if (c == 0xE0u) {
            if (i + 2 >= len || data[i + 1] < 0xA0u || data[i + 1] > 0xBFu
                || (data[i + 2] & 0xC0u) != 0x80u) {
                return false;
            }
            i += 3;
        } else if ((c >= 0xE1u && c <= 0xECu) || (c >= 0xEEu && c <= 0xEFu)) {
            if (i + 2 >= len || (data[i + 1] & 0xC0u) != 0x80u || (data[i + 2] & 0xC0u) != 0x80u) {
                return false;
            }
            i += 3;
        } else if (c == 0xEDu) {
            if (i + 2 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x9Fu
                || (data[i + 2] & 0xC0u) != 0x80u) {
                return false;
            }
            i += 3;
        } else if (c == 0xF0u) {
            if (i + 3 >= len || data[i + 1] < 0x90u || data[i + 1] > 0xBFu
                || (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) {
                return false;
            }
            i += 4;
        } else if (c >= 0xF1u && c <= 0xF3u) {
            if (i + 3 >= len || (data[i + 1] & 0xC0u) != 0x80u || (data[i + 2] & 0xC0u) != 0x80u
                || (data[i + 3] & 0xC0u) != 0x80u) {
                return false;
            }
            i += 4;
        } else if (c == 0xF4u) {
            if (i + 3 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x8Fu
                || (data[i + 2] & 0xC0u) != 0x80u || (data[i + 3] & 0xC0u) != 0x80u) {
                return false;
            }
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

template<typename T>
void validate_pointer_array(const T* ptr, std::size_t count, const char* name) {
    std::size_t byte_size = 0;
    if (symusic_c_mul_overflow(count, sizeof(T), &byte_size)) {
        throw std::overflow_error(format_msg(name, " byte size overflows size_t"));
    }
    if (count == 0) { return; }
    if (ptr == nullptr) {
        throw std::invalid_argument(format_msg(name, " pointer must not be null when count > 0"));
    }
    if ((reinterpret_cast<std::uintptr_t>(ptr) % alignof(T)) != 0) {
        throw std::invalid_argument(format_msg(name, " pointer is not naturally aligned"));
    }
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

// Direct f64 tempo map converting Tick or Quarter coordinates to seconds without f32 narrowing.
class TempoMap {
public:
    explicit TempoMap(const SymusicCScore& score) : ttype_(score.ttype) {
        if (ttype_ == SYMUSIC_TTYPE_SECOND) { return; }

        struct RawTempo {
            double      time;
            std::size_t order;
            double      mspq;
        };

        std::vector<RawTempo> raw;
        raw.reserve(score.tempo_count);
        for (std::size_t i = 0; i < score.tempo_count; ++i) {
            const auto&  t   = score.tempos[i];
            const double src = decode_time_f64(t.time_bits, ttype_);
            raw.push_back({src, i, static_cast<double>(t.mspq)});
        }
        std::stable_sort(raw.begin(), raw.end(), [](const RawTempo& a, const RawTempo& b) {
            return a.time < b.time;
        });

        // Collapse equal timestamps keeping the last tempo in list order.
        std::vector<std::pair<double, double>> merged;
        merged.reserve(raw.size() + 1);
        for (const auto& r : raw) {
            if (!merged.empty() && merged.back().first == r.time) {
                merged.back().second = r.mspq;
            } else {
                merged.emplace_back(r.time, r.mspq);
            }
        }
        if (merged.empty() || merged.front().first > 0.0) {
            merged.insert(merged.begin(), {0.0, kDefaultMspq});
        }

        const double divisor = (ttype_ == SYMUSIC_TTYPE_TICK) ?
                                   (1000000.0 * static_cast<double>(score.tpq)) :
                                   1000000.0;

        src_times_.reserve(merged.size());
        sec_times_.reserve(merged.size());
        sec_per_unit_.reserve(merged.size());

        for (std::size_t i = 0; i < merged.size(); ++i) {
            const double t_src  = merged[i].first;
            const double factor = merged[i].second / divisor;
            double       t_sec  = 0.0;
            if (i > 0) {
                t_sec = sec_times_[i - 1] + (t_src - src_times_[i - 1]) * sec_per_unit_[i - 1];
            }
            src_times_.push_back(t_src);
            sec_times_.push_back(t_sec);
            sec_per_unit_.push_back(factor);
        }
    }

    static double decode_time_f64(SymusicCTimeBits bits, std::uint8_t ttype) noexcept {
        if (ttype == SYMUSIC_TTYPE_TICK) {
            return static_cast<double>(symusic_c_time_to_tick(bits));
        }
        return static_cast<double>(symusic_c_time_to_f32(bits));
    }

    [[nodiscard]] double to_seconds(double src_time) const noexcept {
        if (ttype_ == SYMUSIC_TTYPE_SECOND) { return src_time; }
        // All validated times are >= 0 and src_times_[0] == 0.0.
        const auto it  = std::upper_bound(src_times_.begin(), src_times_.end(), src_time);
        const auto idx = static_cast<std::size_t>(it - src_times_.begin()) - 1;
        return sec_times_[idx] + (src_time - src_times_[idx]) * sec_per_unit_[idx];
    }

private:
    std::uint8_t        ttype_;
    std::vector<double> src_times_;
    std::vector<double> sec_times_;
    std::vector<double> sec_per_unit_;
};

void validate_nonnegative_time(double time, const char* context) {
    if (!std::isfinite(time) || time < 0.0) {
        throw std::invalid_argument(
            format_msg(context, " times must be finite and nonnegative, got ", time)
        );
    }
}

void validate_midi_data(int value, const char* label = "MIDI data") {
    if (value < 0 || value >= kMidiKeys) {
        throw std::invalid_argument(
            format_msg(label, " must be in the range 0 to 127, got ", value)
        );
    }
}

void validate_texts(const SymusicCTexts& texts, std::uint8_t ttype, const char* name) {
    if (texts.count == std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error(format_msg(name, " count overflows size_t"));
    }
    validate_pointer_array(texts.time_bits, texts.count, name);
    if (texts.count == 0) { return; }

    validate_pointer_array(texts.utf8_offsets, texts.count + 1, name);
    if (texts.utf8_offsets[0] != 0) {
        throw std::invalid_argument(format_msg(name, " utf8_offsets[0] must be 0"));
    }
    for (std::size_t i = 0; i < texts.count; ++i) {
        const double t = TempoMap::decode_time_f64(texts.time_bits[i], ttype);
        validate_nonnegative_time(t, "Audio render");
        if (texts.utf8_offsets[i + 1] < texts.utf8_offsets[i]) {
            throw std::invalid_argument(format_msg(name, " utf8_offsets must be monotonic"));
        }
    }
    const std::size_t total_bytes = texts.utf8_offsets[texts.count];
    if (total_bytes > 0) {
        if (texts.utf8_data == nullptr) {
            throw std::invalid_argument(format_msg(name, " utf8_data must not be null"));
        }
        for (std::size_t i = 0; i < texts.count; ++i) {
            const std::size_t start = texts.utf8_offsets[i];
            const std::size_t len   = texts.utf8_offsets[i + 1] - start;
            if (!is_valid_utf8(texts.utf8_data + start, len)) {
                throw std::invalid_argument(format_msg(name, " contains invalid UTF-8"));
            }
        }
    }
}

// Validate the entire SymusicCScore defensively before touching FluidSynth.
void validate_c_score(const SymusicCScore& score) {
    if (score.struct_size != sizeof(SymusicCScore)) {
        throw std::invalid_argument(format_msg(
            "SymusicCScore struct_size mismatch: expected ",
            sizeof(SymusicCScore),
            ", got ",
            score.struct_size
        ));
    }
    if (score.abi_version != SYMUSIC_C_ABI_VERSION) {
        throw std::invalid_argument(format_msg(
            "Unsupported SymusicCScore abi_version: expected ",
            SYMUSIC_C_ABI_VERSION,
            ", got ",
            score.abi_version
        ));
    }
    if (score.flags != 0u) {
        throw std::invalid_argument(format_msg("SymusicCScore flags must be 0, got ", score.flags));
    }
    if (score.tpq < 1) {
        throw std::invalid_argument(format_msg("SymusicCScore tpq must be >= 1, got ", score.tpq));
    }
    if (score.ttype > SYMUSIC_TTYPE_SECOND) {
        throw std::invalid_argument(format_msg(
            "SymusicCScore ttype must be 0 (Tick), 1 (Quarter), or 2 (Second), got ",
            static_cast<int>(score.ttype)
        ));
    }
    if (score.release == nullptr && score.private_data != nullptr) {
        throw std::invalid_argument(
            "SymusicCScore has null release callback with non-null private_data"
        );
    }

    validate_pointer_array(score.tracks, score.track_count, "tracks");
    validate_pointer_array(score.tempos, score.tempo_count, "tempos");
    validate_pointer_array(score.time_signatures, score.time_signature_count, "time_signatures");
    validate_pointer_array(score.key_signatures, score.key_signature_count, "key_signatures");
    validate_texts(score.markers, score.ttype, "markers");

    for (std::size_t i = 0; i < score.tempo_count; ++i) {
        const auto& t = score.tempos[i];
        validate_nonnegative_time(
            TempoMap::decode_time_f64(t.time_bits, score.ttype), "Audio render"
        );
        if (t.mspq <= 0) {
            throw std::invalid_argument(format_msg("Tempo mspq must be positive, got ", t.mspq));
        }
    }
    for (std::size_t i = 0; i < score.time_signature_count; ++i) {
        const auto& ts = score.time_signatures[i];
        validate_nonnegative_time(
            TempoMap::decode_time_f64(ts.time_bits, score.ttype), "Audio render"
        );
        if (!symusic_is_valid_time_sig(ts.numerator, ts.denominator)) {
            throw std::invalid_argument(format_msg(
                "Invalid time signature ",
                static_cast<int>(ts.numerator),
                "/",
                static_cast<int>(ts.denominator)
            ));
        }
    }
    for (std::size_t i = 0; i < score.key_signature_count; ++i) {
        const auto& ks = score.key_signatures[i];
        validate_nonnegative_time(
            TempoMap::decode_time_f64(ks.time_bits, score.ttype), "Audio render"
        );
        if (!symusic_is_valid_key_fifths(ks.fifths) || ks.minor > 1u) {
            throw std::invalid_argument(format_msg(
                "Invalid key signature fifths=",
                static_cast<int>(ks.fifths),
                " minor=",
                static_cast<int>(ks.minor)
            ));
        }
    }

    for (std::size_t ti = 0; ti < score.track_count; ++ti) {
        const auto& track = score.tracks[ti];
        if (track.name_len > 0) {
            if (track.name == nullptr) {
                throw std::invalid_argument(
                    "Track name pointer must not be null when name_len > 0"
                );
            }
            if (!is_valid_utf8(reinterpret_cast<const std::uint8_t*>(track.name), track.name_len)) {
                throw std::invalid_argument("Track name contains invalid UTF-8");
            }
        }
        validate_midi_data(static_cast<int>(track.program), "Track program");
        if (track.is_drum > 1u) {
            throw std::invalid_argument(
                format_msg("Track is_drum must be 0 or 1, got ", static_cast<int>(track.is_drum))
            );
        }
        validate_pointer_array(track.notes, track.note_count, "notes");
        validate_pointer_array(track.controls, track.control_count, "controls");
        validate_pointer_array(track.pitch_bends, track.pitch_bend_count, "pitch_bends");
        validate_texts(track.lyrics, score.ttype, "lyrics");

        for (std::size_t ni = 0; ni < track.note_count; ++ni) {
            const auto& n = track.notes[ni];
            validate_midi_data(static_cast<int>(n.pitch));
            validate_midi_data(static_cast<int>(n.velocity));
            const double time = TempoMap::decode_time_f64(n.time_bits, score.ttype);
            const double dur  = TempoMap::decode_time_f64(n.duration_bits, score.ttype);
            if (!std::isfinite(dur) || dur < 0.0) {
                throw std::invalid_argument(
                    format_msg("Note duration must be finite and nonnegative, got ", dur)
                );
            }
            validate_nonnegative_time(time, "Audio render");
        }
        for (std::size_t ci = 0; ci < track.control_count; ++ci) {
            const auto& c = track.controls[ci];
            validate_midi_data(static_cast<int>(c.number));
            validate_midi_data(static_cast<int>(c.value));
            validate_nonnegative_time(
                TempoMap::decode_time_f64(c.time_bits, score.ttype), "Audio render"
            );
        }
        for (std::size_t pi = 0; pi < track.pitch_bend_count; ++pi) {
            const auto& p = track.pitch_bends[pi];
            if (!symusic_is_valid_pitch_bend(p.value)) {
                throw std::invalid_argument(
                    format_msg("Pitch bend must be in the range -8192 to 8191, got ", p.value)
                );
            }
            validate_nonnegative_time(
                TempoMap::decode_time_f64(p.time_bits, score.ttype), "Audio render"
            );
        }
    }
}

bool track_has_audible_notes(const SymusicCTrack& track, std::uint8_t ttype) noexcept {
    for (std::size_t i = 0; i < track.note_count; ++i) {
        const auto& n = track.notes[i];
        if (ttype == SYMUSIC_TTYPE_TICK) {
            if (!symusic_note_is_silent_tick(symusic_c_time_to_tick(n.duration_bits), n.velocity)) {
                return true;
            }
        } else {
            if (!symusic_note_is_silent_f32(symusic_c_time_to_f32(n.duration_bits), n.velocity)) {
                return true;
            }
        }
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

void schedule_track(
    const SymusicCTrack&         track,
    std::uint8_t                 ttype,
    const TempoMap&              tempo_map,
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

    for (std::size_t i = 0; i < track.control_count; ++i) {
        const auto&  c   = track.controls[i];
        const double sec = tempo_map.to_seconds(TempoMap::decode_time_f64(c.time_bits, ttype));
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

    for (std::size_t i = 0; i < track.pitch_bend_count; ++i) {
        const auto&  p   = track.pitch_bends[i];
        const double sec = tempo_map.to_seconds(TempoMap::decode_time_f64(p.time_bits, ttype));
        add(sec, EventKind::PitchBend, p.value + kPitchBendCenter, 0);
    }

    for (std::size_t i = 0; i < track.note_count; ++i) {
        const auto& n         = track.notes[i];
        double      onset_sec = 0.0;
        double      end_sec   = 0.0;
        if (ttype == SYMUSIC_TTYPE_TICK) {
            const std::int32_t t_i32 = symusic_c_time_to_tick(n.time_bits);
            const std::int32_t d_i32 = symusic_c_time_to_tick(n.duration_bits);
            if (symusic_note_is_silent_tick(d_i32, n.velocity)) { continue; }
            const auto end_i64
                = static_cast<std::int64_t>(t_i32) + static_cast<std::int64_t>(d_i32);
            onset_sec = tempo_map.to_seconds(static_cast<double>(t_i32));
            end_sec   = tempo_map.to_seconds(static_cast<double>(end_i64));
        } else {
            const float t_f32 = symusic_c_time_to_f32(n.time_bits);
            const float d_f32 = symusic_c_time_to_f32(n.duration_bits);
            if (symusic_note_is_silent_f32(d_f32, n.velocity)) { continue; }
            onset_sec = tempo_map.to_seconds(static_cast<double>(t_f32));
            end_sec = tempo_map.to_seconds(static_cast<double>(t_f32) + static_cast<double>(d_f32));
        }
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

    AudioBuffer render(
        const SymusicCScore&         score,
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

        validate_c_score(score);

        const std::size_t out_channels = static_cast<std::size_t>(options.channels);
        if (options.sample_frames.has_value()) {
            const std::size_t max_frames = std::vector<float>().max_size() / 2;
            if (*options.sample_frames > max_frames) {
                throw std::overflow_error("Audio render length exceeds the sample buffer limit");
            }
        }

        std::vector<ChannelState> channels;
        std::vector<std::size_t>  active_track_indices;
        for (std::size_t i = 0; i < score.track_count; ++i) {
            const auto& track = score.tracks[i];
            if (track_has_audible_notes(track, score.ttype)) {
                channels.push_back(
                    {static_cast<int>(track.program), track.is_drum != 0u, 0, -1, false, false, {}}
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

        const TempoMap              tempo_map(score);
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
                score.ttype,
                tempo_map,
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

AudioBuffer FluidSynth::render(const SymusicCScore& score, const RenderOptions& options) const {
    return backend_->render(score, soundfont_, settings_, options);
}

}   // namespace symusic::fluidsynth
