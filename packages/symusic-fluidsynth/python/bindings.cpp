#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/filesystem.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <symusic/c_score_abi.h>

#include "symusic_fluidsynth/fluid_synth.h"

namespace nb = nanobind;

namespace symusic::fluidsynth::py {
namespace {

using AudioArray = nb::ndarray<nb::numpy, float, nb::ndim<2>, nb::c_contig, nb::device::cpu>;

void register_filesystem_error_translator() {
    nb::register_exception_translator([](const std::exception_ptr& exception, void*) {
        try {
            std::rethrow_exception(exception);
        } catch (const std::filesystem::filesystem_error& error) {
            const auto& native_path = error.path1().native();
            nb::object  filename;
            if (!native_path.empty()) {
                const auto length = static_cast<Py_ssize_t>(native_path.size());
#ifdef _WIN32
                filename = nb::steal(PyUnicode_FromWideChar(native_path.data(), length));
#else
                filename = nb::steal(PyUnicode_DecodeFSDefaultAndSize(native_path.data(), length));
#endif
                if (!filename.is_valid()) { return; }
            }
            const int  saved_errno = errno;
            const auto condition   = error.code().default_error_condition();
            errno = condition.category() == std::generic_category() ? condition.value() : EIO;
            PyErr_SetFromErrnoWithFilenameObject(PyExc_OSError, filename.ptr());
            errno = saved_errno;
        }
    });
}

// Strict integer parsing: accepts __index__ (including NumPy ints), rejects bool and float.
long long parse_strict_i64(nb::handle obj, const char* name) {
    if (PyBool_Check(obj.ptr()) || !PyIndex_Check(obj.ptr())) {
        throw nb::type_error(
            (std::string(name) + " must be an integer (bool and float are not accepted)").c_str()
        );
    }
    nb::object idx = nb::steal(PyNumber_Index(obj.ptr()));
    if (!idx.is_valid()) { throw nb::python_error(); }
    int       overflow = 0;
    long long value    = PyLong_AsLongLongAndOverflow(idx.ptr(), &overflow);
    if (overflow != 0) {
        throw std::overflow_error(std::string(name) + " overflows 64-bit signed integer");
    }
    if (value == -1 && PyErr_Occurred()) { throw nb::python_error(); }
    return value;
}

int parse_strict_int(nb::handle obj, const char* name) {
    const long long value = parse_strict_i64(obj, name);
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
        throw std::invalid_argument(std::string(name) + " is out of 32-bit int range");
    }
    return static_cast<int>(value);
}

std::size_t parse_strict_nonneg_size(nb::handle obj, const char* name) {
    if (PyBool_Check(obj.ptr()) || !PyIndex_Check(obj.ptr())) {
        throw nb::type_error(
            (std::string(name) + " must be an integer (bool and float are not accepted)").c_str()
        );
    }
    nb::object idx = nb::steal(PyNumber_Index(obj.ptr()));
    if (!idx.is_valid()) { throw nb::python_error(); }
    const int sign = PyObject_RichCompareBool(idx.ptr(), nb::int_(0).ptr(), Py_LT);
    if (sign < 0) { throw nb::python_error(); }
    if (sign > 0) { throw std::invalid_argument(std::string(name) + " must be nonnegative"); }
    const unsigned long long value = PyLong_AsUnsignedLongLong(idx.ptr());
    if (value == static_cast<unsigned long long>(-1) && PyErr_Occurred()) {
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
            throw std::overflow_error(std::string(name) + " exceeds size_t limit");
        }
        throw nb::python_error();
    }
    if (value > std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error(std::string(name) + " exceeds size_t limit");
    }
    return static_cast<std::size_t>(value);
}

// Strict float parsing: accepts real numbers (int or float), rejects bool.
double parse_strict_double(nb::handle obj, const char* name) {
    if (PyBool_Check(obj.ptr())) {
        throw nb::type_error((std::string(name) + " must be a real number, not bool").c_str());
    }
    const double value = PyFloat_AsDouble(obj.ptr());
    if (value == -1.0 && PyErr_Occurred()) { throw nb::python_error(); }
    return value;
}

Interpolation parse_interpolation(std::string_view name) {
    if (name == "none") { return Interpolation::None; }
    if (name == "linear") { return Interpolation::Linear; }
    if (name == "fourth_order") { return Interpolation::FourthOrder; }
    if (name == "mid") { return Interpolation::Mid; }
    if (name == "high") { return Interpolation::High; }
    if (name == "highest") { return Interpolation::Highest; }
    throw std::invalid_argument(
        "interpolation must be one of 'none', 'linear', 'fourth_order', 'mid', 'high', "
        "'highest', got '"
        + std::string(name) + "'"
    );
}

std::string_view interpolation_name(Interpolation interp) noexcept {
    switch (interp) {
    case Interpolation::None: return "none";
    case Interpolation::Linear: return "linear";
    case Interpolation::FourthOrder: return "fourth_order";
    case Interpolation::Mid: return "mid";
    case Interpolation::High: return "high";
    case Interpolation::Highest: return "highest";
    }
    return "fourth_order";
}

// RAII owner for an adopted SymusicCScore snapshot (zero PyObject* dependency, safe without GIL).
struct OwnedCScoreGuard {
    SymusicCScore score{};

    OwnedCScoreGuard()                                   = default;
    OwnedCScoreGuard(const OwnedCScoreGuard&)            = delete;
    OwnedCScoreGuard& operator=(const OwnedCScoreGuard&) = delete;
    OwnedCScoreGuard(OwnedCScoreGuard&& other) noexcept {
        symusic_c_score_move(&score, &other.score);
    }
    OwnedCScoreGuard& operator=(OwnedCScoreGuard&& other) noexcept {
        if (this != &other) {
            if (score.release != nullptr) { score.release(&score); }
            symusic_c_score_move(&score, &other.score);
        }
        return *this;
    }

    ~OwnedCScoreGuard() noexcept {
        if (score.release != nullptr) { score.release(&score); }
    }
};

// Extract and adopt an owned SymusicCScore snapshot from either a raw PyCapsule("symusic_c_score")
// or an object implementing __symusic_c_score__(). Must be called with the GIL held.
OwnedCScoreGuard take_c_score_snapshot(nb::handle obj) {
    nb::object capsule;
    if (PyCapsule_CheckExact(obj.ptr())) {
        capsule = nb::borrow(obj);
    } else {
        if (!nb::hasattr(obj, "__symusic_c_score__")) {
            throw nb::type_error(
                "score must implement __symusic_c_score__() or be a 'symusic_c_score' PyCapsule"
            );
        }
        capsule = obj.attr("__symusic_c_score__")();
        if (!PyCapsule_CheckExact(capsule.ptr())) {
            throw nb::type_error("__symusic_c_score__() must return a PyCapsule");
        }
    }

    const char* cap_name = PyCapsule_GetName(capsule.ptr());
    if (cap_name == nullptr) {
        throw std::invalid_argument("Expected a 'symusic_c_score' PyCapsule, got unnamed capsule");
    }
    if (std::strcmp(cap_name, "used_symusic_c_score") == 0) {
        throw std::invalid_argument("SymusicCScore capsule has already been consumed");
    }
    if (std::strcmp(cap_name, "symusic_c_score") != 0) {
        throw std::invalid_argument(
            std::string("Expected a 'symusic_c_score' PyCapsule, got '") + cap_name + "'"
        );
    }

    auto* raw_ptr
        = static_cast<SymusicCScore*>(PyCapsule_GetPointer(capsule.ptr(), "symusic_c_score"));
    if (raw_ptr == nullptr) {
        if (PyErr_Occurred()) { throw nb::python_error(); }
        throw std::invalid_argument("SymusicCScore capsule contains a null pointer");
    }

    // Validate header and ownership BEFORE taking ownership so failures leave the capsule
    // unconsumed for the producer's capsule destructor.
    if (raw_ptr->struct_size != sizeof(SymusicCScore)) {
        throw std::invalid_argument("SymusicCScore struct_size mismatch");
    }
    if (raw_ptr->abi_version != SYMUSIC_C_ABI_VERSION) {
        throw std::invalid_argument("Unsupported SymusicCScore abi_version");
    }
    if (raw_ptr->release == nullptr) {
        throw std::invalid_argument(
            "SymusicCScore capsule must carry an owned snapshot (release != NULL)"
        );
    }

    OwnedCScoreGuard guard;
    symusic_c_score_move(&guard.score, raw_ptr);
    if (PyCapsule_SetName(capsule.ptr(), "used_symusic_c_score") != 0) { throw nb::python_error(); }
    return guard;
}

AudioArray render_python(
    const FluidSynth& self,
    nb::handle        score_obj,
    nb::handle        channels_obj,
    nb::handle        sample_frames_obj,
    nb::handle        tail_seconds_obj
) {
    const long long channels_val = parse_strict_i64(channels_obj, "channels");
    if (channels_val != 1 && channels_val != 2) {
        throw std::invalid_argument("channels must be 1 or 2, got " + std::to_string(channels_val));
    }
    RenderOptions opts{};
    opts.channels = channels_val == 1 ? AudioChannels::Mono : AudioChannels::Stereo;
    if (!sample_frames_obj.is_none()) {
        opts.sample_frames = parse_strict_nonneg_size(sample_frames_obj, "sample_frames");
    }
    opts.tail_seconds = parse_strict_double(tail_seconds_obj, "tail_seconds");

    OwnedCScoreGuard snapshot = take_c_score_snapshot(score_obj);

    std::unique_ptr<AudioBuffer> audio;
    {
        // Release the GIL for the entire offline synthesis; OwnedCScoreGuard releases the
        // snapshot once the GIL-release scope exits (including on exception unwind).
        nb::gil_scoped_release release_gil;
        audio = std::make_unique<AudioBuffer>(self.render(snapshot.score, opts));
    }

    nb::capsule owner(audio.get(), [](void* data) noexcept {
        delete static_cast<AudioBuffer*>(data);
    });
    auto*       buffer = audio.release();
    // NumPy requires a non-null data pointer even for zero-length arrays.
    static float empty_sample = 0.0f;
    float*       samples      = buffer->samples.empty() ? &empty_sample : buffer->samples.data();
    return {samples, {buffer->sample_frames(), buffer->channels}, owner};
}

constexpr const char* kFluidSynthDoc = R"pbdoc(
Offline FluidSynth 2.6+ SoundFont synthesizer (LGPL-2.1-or-later).

Consumes frozen v1 ``SymusicCScore`` snapshots via ``__symusic_c_score__()`` or a
``PyCapsule("symusic_c_score")`` and renders C-contiguous ``float32`` PCM arrays.
)pbdoc";

constexpr const char* kInitDoc = R"pbdoc(
Configure offline SoundFont synthesis with FluidSynth 2.6+.

Parameters
----------
soundfont : os.PathLike[str] | str
    Path to a local SF2 or SF3 SoundFont file.
sample_rate : int, default 44100
    Output sample rate in Hz (8000..96000).
gain : float, default 0.2
    FluidSynth master gain (0.0..10.0).
polyphony : int, default 256
    Maximum simultaneous voices (1..65535).
interpolation : {"none", "linear", "fourth_order", "mid", "high", "highest"}, default "fourth_order"
    FluidSynth 2.6+ sample interpolation method.
cpu_cores : int, default 1
    Number of FluidSynth synthesis worker threads (1..256).
reverb : bool, default False
    Enable FluidSynth built-in reverb effect.
chorus : bool, default False
    Enable FluidSynth built-in chorus effect.
library_path : os.PathLike[str] | str | None, default None
    Optional explicit absolute path to the FluidSynth 2.6+ shared library.
)pbdoc";

constexpr const char* kRenderDoc = R"pbdoc(
Render a score to a C-contiguous ``float32`` NumPy array of shape ``(sample_frames, channels)``.

The score snapshot is extracted under the GIL and synthesized with the GIL released.
)pbdoc";

}   // namespace

NB_MODULE(_core, m) {
    m.doc() = "FluidSynth 2.6+ companion extension for symusic (LGPL-2.1-or-later).";
    register_filesystem_error_translator();

    nb::class_<FluidSynth>(m, "FluidSynth", nb::is_final(), kFluidSynthDoc)
        .def(
            "__init__",
            [](FluidSynth*                          self,
               const std::filesystem::path&         soundfont,
               nb::handle                           sample_rate,
               nb::handle                           gain,
               nb::handle                           polyphony,
               std::string_view                     interpolation,
               nb::handle                           cpu_cores,
               bool                                 reverb,
               bool                                 chorus,
               std::optional<std::filesystem::path> library_path) {
                FluidSynthSettings cfg{};
                cfg.sample_rate   = parse_strict_int(sample_rate, "sample_rate");
                cfg.gain          = parse_strict_double(gain, "gain");
                cfg.polyphony     = parse_strict_int(polyphony, "polyphony");
                cfg.interpolation = parse_interpolation(interpolation);
                cfg.cpu_cores     = parse_strict_int(cpu_cores, "cpu_cores");
                cfg.reverb        = reverb;
                cfg.chorus        = chorus;
                cfg.library_path  = std::move(library_path);
                new (self) FluidSynth(soundfont, cfg);
            },
            nb::arg("soundfont"),
            nb::kw_only(),
            nb::arg("sample_rate")   = 44100,
            nb::arg("gain")          = 0.2,
            nb::arg("polyphony")     = 256,
            nb::arg("interpolation") = "fourth_order",
            nb::arg("cpu_cores")     = 1,
            nb::arg("reverb")        = false,
            nb::arg("chorus")        = false,
            nb::arg("library_path")  = nb::none(),
            kInitDoc
        )
        .def_prop_ro("sample_rate", &FluidSynth::sample_rate)
        .def_prop_ro(
            "soundfont",
            [](const FluidSynth& self) {
                return nb::module_::import_("pathlib").attr("Path")(self.soundfont());
            }
        )
        .def_prop_ro("gain", [](const FluidSynth& self) { return self.settings().gain; })
        .def_prop_ro("polyphony", [](const FluidSynth& self) { return self.settings().polyphony; })
        .def_prop_ro(
            "interpolation",
            [](const FluidSynth& self) {
                return std::string(interpolation_name(self.settings().interpolation));
            }
        )
        .def_prop_ro("cpu_cores", [](const FluidSynth& self) { return self.settings().cpu_cores; })
        .def_prop_ro("reverb", [](const FluidSynth& self) { return self.settings().reverb; })
        .def_prop_ro("chorus", [](const FluidSynth& self) { return self.settings().chorus; })
        .def(
            "render",
            &render_python,
            nb::arg("score"),
            nb::kw_only(),
            nb::arg("channels")      = 2,
            nb::arg("sample_frames") = nb::none(),
            nb::arg("tail_seconds")  = 1.0,
            kRenderDoc
        )
        .def("__repr__", [](const FluidSynth& self) {
            const auto& cfg = self.settings();
            return "FluidSynth(soundfont="
                   + nb::cast<std::string>(nb::repr(nb::str(self.soundfont().string().c_str())))
                   + ", sample_rate=" + std::to_string(cfg.sample_rate) + ", interpolation='"
                   + std::string(interpolation_name(cfg.interpolation)) + "')";
        });
}

}   // namespace symusic::fluidsynth::py
