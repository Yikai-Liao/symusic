#include <string_view>

#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/string_view.h>

#if __has_include("symusic/audio.h")
#define SYMUSIC_HAS_AUDIO 1
#include "symusic/audio.h"
#endif

#include "binding_registration.h"
#include "unit_value.h"

namespace symusic::py {

#ifdef SYMUSIC_HAS_AUDIO
namespace {

AudioEncoding read_audio_encoding(const std::string_view encoding) {
    if (encoding == "pcm16") { return AudioEncoding::Pcm16; }
    if (encoding == "float32") { return AudioEncoding::Float32; }
    throw std::invalid_argument(
        "encoding must be 'pcm16' or 'float32', got '" + std::string(encoding) + "'"
    );
}

// Returns the owning contiguous float32 ndarray alongside channels so its buffer outlives the span.
std::pair<nb::object, AudioChannels> read_audio_2d(nb::handle audio_in) {
    nb::object np   = nb::module_::import_("numpy");
    nb::object arr  = np.attr("ascontiguousarray")(audio_in, nb::arg("dtype") = np.attr("float32"));
    const auto ndim = nb::cast<i64>(arr.attr("ndim"));
    if (ndim != 2) {
        throw std::invalid_argument(
            "audio must be a 2-D array of shape (frames, channels), got " + std::to_string(ndim)
            + "-D"
        );
    }
    const auto ch = nb::cast<i64>(arr.attr("shape")[1]);
    if (ch != 1 && ch != 2) {
        throw std::invalid_argument("audio must have 1 or 2 channels, got " + std::to_string(ch));
    }
    return {std::move(arr), ch == 1 ? AudioChannels::Mono : AudioChannels::Stereo};
}

auto with_audio(nb::handle audio, nb::handle sample_rate, std::string_view encoding, auto convert) {
    auto [arr, channels] = read_audio_2d(audio);
    const auto rate      = detail::checked_int_range<int>(
        read_integer(sample_rate, "sample_rate"), 1, std::numeric_limits<int>::max(), "sample_rate"
    );
    const auto view = nb::cast<nb::ndarray<const f32, nb::ndim<2>, nb::c_contig>>(arr);
    return convert(
        std::span(view.data(), view.size()), rate, channels, read_audio_encoding(encoding)
    );
}

}   // namespace
#endif

NB_MODULE(_core, m) {
    m.doc() = "Native C++20 symbolic-music core extension for symusic.";

    // Map symusic::ParseError to a ValueError subclass and filesystem_error to errno-based OSError.
    nb::exception<symusic::ParseError>(m, "ParseError", PyExc_ValueError);
    register_filesystem_error_translator();
    register_generic_alias_type(m);

    // Non-instantiable final time-unit marker classes (no __init__ defined).
    nb::class_<Tick>(m, "Tick", nb::is_final(), "Marker class for MIDI tick time units.");
    nb::class_<Quarter>(m, "Quarter", nb::is_final(), "Marker class for quarter-note time units.");
    nb::class_<Second>(m, "Second", nb::is_final(), "Marker class for second time units.");

    bind_event_types(m);
    bind_list_types(m);
    bind_track_type(m);
    bind_score_type(m);

#ifdef SYMUSIC_HAS_AUDIO
    m.def(
         "to_wav",
         [](nb::handle audio, nb::handle sample_rate, std::string_view encoding) {
             return with_audio(
                 audio, sample_rate, encoding, [](auto samples, int rate, auto ch, auto enc) {
                     return python_bytes(symusic::to_wav(samples, rate, ch, enc));
                 }
             );
         },
         "audio"_a,
         "sample_rate"_a,
         nb::kw_only(),
         "encoding"_a = "pcm16",
         nb::sig(
             "def to_wav(audio: object, sample_rate: int, *, encoding: str = 'pcm16') -> bytes"
         ),
         "Encode a 2-D (frames, channels) float32 audio array as WAV bytes."
    )
        .def(
            "write_wav",
            [](nb::handle       path_obj,
               nb::handle       audio,
               nb::handle       sample_rate,
               std::string_view encoding) {
                const auto path = read_path(path_obj);
                with_audio(
                    audio, sample_rate, encoding, [&](auto samples, int rate, auto ch, auto enc) {
                        symusic::write_wav(path, samples, rate, ch, enc);
                    }
                );
            },
            "path"_a,
            "audio"_a,
            "sample_rate"_a,
            nb::kw_only(),
            "encoding"_a = "pcm16",
            nb::sig(
                "def write_wav(path: str | bytes | os.PathLike[str] | os.PathLike[bytes], "
                "audio: object, sample_rate: int, *, encoding: str = 'pcm16') -> None"
            ),
            "Write a 2-D (frames, channels) float32 audio array to a WAV file."
        );
#endif
}

}   // namespace symusic::py
