#include "binding_registration.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>
#include <nanobind/stl/tuple.h>

#if __has_include("symusic/c_score.h")
#define SYMUSIC_HAS_C_SCORE 1
#include "symusic/c_score.h"
#endif

#include "deepcopy.h"
#include "repr.h"
#include "syms_io.h"
#include "unit_value.h"
#include "zpp_pickle.h"

namespace symusic::py {

namespace {

// Read bytes from any Python buffer-protocol object (bytes, bytearray, memoryview).
[[nodiscard]] vec<u8> copy_buffer_bytes(nb::handle data) {
    if (nb::isinstance<nb::bytes>(data)) {
        auto        b = nb::cast<nb::bytes>(data);
        const auto* p = reinterpret_cast<const u8*>(b.c_str());
        return vec<u8>(p, p + b.size());
    }
    nb::object  mv     = nb::module_::import_("builtins").attr("memoryview")(data);
    nb::bytes   packed = nb::cast<nb::bytes>(mv.attr("tobytes")());
    const auto* p      = reinterpret_cast<const u8*>(packed.c_str());
    return vec<u8>(p, p + packed.size());
}

// Write bytes completely to a binary Python stream, handling short writes.
void write_all_to_stream(nb::handle stream, const std::span<const u8> bytes) {
    nb::object  write_fn = stream.attr("write");
    nb::bytes   buf      = python_bytes(bytes);
    nb::object  view     = nb::module_::import_("builtins").attr("memoryview")(buf);
    std::size_t written  = 0;
    while (written < bytes.size()) {
        nb::object chunk
            = written == 0 ?
                  view :
                  view[nb::slice(nb::int_(written), nb::int_(bytes.size()), nb::int_(1))];
        nb::object res = write_fn(chunk);
        if (res.is_none()) { throw std::runtime_error("Binary stream write() returned None"); }
        const i64 n = read_integer(res, "write result");
        if (n <= 0 || static_cast<u64>(n) > bytes.size() - written) {
            throw std::runtime_error("Binary stream write() returned an invalid count");
        }
        written += static_cast<std::size_t>(n);
    }
}

void write_midi_impl(const ScoreValue& self, nb::handle path_or_io) {
    if (nb::hasattr(path_or_io, "write") && !is_path_like(path_or_io)) {
        const vec<u8> bytes = self.visit([](const auto& ptr) { return ptr->to_core().to_midi(); });
        write_all_to_stream(path_or_io, bytes);
        return;
    }
    const auto path = read_path(path_or_io);
    self.visit([&](const auto& ptr) { ptr->to_core().write_midi(path); });
}

[[nodiscard]] ScoreValue read_score_by_extension(
    nb::handle path_obj, nb::handle ttype, const std::string_view caller
) {
    // Validate marker class before touching the filesystem or emitting warnings.
    with_unit(ttype, [](auto) {});
    const auto  path = read_path(path_obj);
    std::string ext  = path.extension().string();
    std::ranges::transform(ext, ext.begin(), [](const unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    if (ext == ".abc") {
        const std::string msg = std::string(caller)
                                + " is deprecated and will be removed in 0.8; use Score.read_abc()"
                                  " instead.";
        emit_future_warning(msg.c_str());
        nb::object score_obj
            = nb::module_::import_("symusic._abc").attr("read_abc")(path_obj, "ttype"_a = ttype);
        return nb::cast<ScoreValue>(score_obj);
    }
    if (ext == ".mid" || ext == ".midi") {
        const std::string msg = std::string(caller)
                                + " is deprecated and will be removed in 0.8; use Score.read_midi()"
                                  " instead.";
        emit_future_warning(msg.c_str());
        return with_unit(ttype, [&](auto unit_tag) {
            using T = decltype(unit_tag);
            return ScoreValue(
                std::make_shared<Score<T>>(
                    Score<T>::from_core(symusic::Score<T>::read_midi(path, MidiReadOptions{}))
                )
            );
        });
    }
    const std::string msg = std::string(caller)
                            + " is deprecated and will be removed in 0.8; use Score.read_midi()"
                              " or Score.read_abc() instead.";
    emit_future_warning(msg.c_str());
    throw std::invalid_argument(
        "Unsupported file extension '" + ext
        + "'; call Score.read_midi() or Score.read_abc() explicitly."
    );
}

#ifdef SYMUSIC_HAS_C_SCORE
constexpr const char* C_SCORE_CAPSULE_NAME      = "symusic_c_score";
constexpr const char* USED_C_SCORE_CAPSULE_NAME = "used_symusic_c_score";

// Unconsumed capsules own both the C ABI payload and the heap shell; consumed capsules already
// transferred payload ownership, so only the empty shell is deleted.
void c_score_capsule_destructor(PyObject* capsule) noexcept {
    if (PyCapsule_IsValid(capsule, C_SCORE_CAPSULE_NAME)) {
        auto* raw
            = static_cast<SymusicCScore*>(PyCapsule_GetPointer(capsule, C_SCORE_CAPSULE_NAME));
        if (raw != nullptr) {
            if (raw->release != nullptr) { raw->release(raw); }
            delete raw;
        }
        return;
    }
    if (PyCapsule_IsValid(capsule, USED_C_SCORE_CAPSULE_NAME)) {
        auto* raw
            = static_cast<SymusicCScore*>(PyCapsule_GetPointer(capsule, USED_C_SCORE_CAPSULE_NAME));
        delete raw;
    }
}

nb::object export_c_score_capsule(const ScoreValue& self) {
    OwnedCScore owned = self.visit([](const auto& ptr) { return to_c_score(ptr->to_core()); });
    auto*       shell = new SymusicCScore(std::move(owned).release_ownership());
    PyObject*   cap   = PyCapsule_New(shell, C_SCORE_CAPSULE_NAME, &c_score_capsule_destructor);
    if (cap == nullptr) {
        if (shell->release != nullptr) { shell->release(shell); }
        delete shell;
        nb::raise_python_error();
    }
    return nb::steal<nb::object>(cap);
}

ScoreValue import_c_score_capsule(nb::handle obj) {
    nb::object capsule;
    if (nb::hasattr(obj, "__symusic_c_score__")) {
        capsule = obj.attr("__symusic_c_score__")();
    } else {
        capsule = nb::borrow(obj);
    }
    if (!PyCapsule_CheckExact(capsule.ptr())) {
        throw nb::type_error(
            "from_c_score expects an object implementing __symusic_c_score__() or a "
            "PyCapsule('symusic_c_score')"
        );
    }
    if (PyCapsule_IsValid(capsule.ptr(), USED_C_SCORE_CAPSULE_NAME)) {
        throw std::invalid_argument("symusic_c_score capsule has already been consumed");
    }
    if (!PyCapsule_IsValid(capsule.ptr(), C_SCORE_CAPSULE_NAME)) {
        throw std::invalid_argument("Invalid PyCapsule: expected name 'symusic_c_score'");
    }
    auto* ptr
        = static_cast<SymusicCScore*>(PyCapsule_GetPointer(capsule.ptr(), C_SCORE_CAPSULE_NAME));
    if (ptr == nullptr || ptr->struct_size != sizeof(SymusicCScore)
        || ptr->abi_version != SYMUSIC_C_ABI_VERSION || ptr->release == nullptr) {
        throw std::invalid_argument("Invalid SymusicCScore capsule header");
    }
    // Move ownership out and mark the capsule consumed before importing so it stays single-use
    // even if validation throws; OwnedCScore then releases `local` on any subsequent failure.
    SymusicCScore local{};
    symusic_c_score_move(&local, ptr);
    if (PyCapsule_SetName(capsule.ptr(), USED_C_SCORE_CAPSULE_NAME) != 0) {
        if (local.release != nullptr) { local.release(&local); }
        nb::raise_python_error();
    }
    OwnedCScore owned = OwnedCScore::from_raw(std::move(local));
    const u8    ttype = owned.get()->ttype;
    if (ttype == SYMUSIC_TTYPE_TICK) {
        return ScoreValue(
            std::make_shared<Score<Tick>>(
                Score<Tick>::from_core(score_from_c_score<Tick>(std::move(owned)))
            )
        );
    }
    if (ttype == SYMUSIC_TTYPE_QUARTER) {
        return ScoreValue(
            std::make_shared<Score<Quarter>>(
                Score<Quarter>::from_core(score_from_c_score<Quarter>(std::move(owned)))
            )
        );
    }
    if (ttype == SYMUSIC_TTYPE_SECOND) {
        return ScoreValue(
            std::make_shared<Score<Second>>(
                Score<Second>::from_core(score_from_c_score<Second>(std::move(owned)))
            )
        );
    }
    throw std::invalid_argument("Invalid SymusicCScore ttype");
}
#endif

}   // namespace

void bind_score_type(nb::module_& m) {
    auto cls = unit_class<ScoreValue>(
        m,
        "Score",
        "Symbolic music score holding tracks, tempos, time signatures, key signatures, and "
        "markers.",
        nullptr,
        nb::is_weak_referenceable()
    );

    bind_event_list_property(
        cls,
        "time_signatures",
        [](auto& score) -> auto& { return score.time_signatures; },
        "Time signature events in this score."
    );
    bind_event_list_property(
        cls,
        "key_signatures",
        [](auto& score) -> auto& { return score.key_signatures; },
        "Key signature events in this score."
    );
    bind_event_list_property(
        cls,
        "tempos",
        [](auto& score) -> auto& { return score.tempos; },
        "Tempo events in this score."
    );
    bind_event_list_property(
        cls,
        "markers",
        [](auto& score) -> auto& { return score.markers; },
        "Text marker events in this score."
    );

    cls.def(
           "__init__",
           // Parse args/kwargs manually to support deprecated Score(path, ttype=Tick) while
           // raising targeted TypeErrors for misplaced positional arguments like Score(480).
           [](nb::pointer_and_handle<ScoreValue> self,
              const nb::args&                    args,
              const nb::kwargs&                  kwargs) {
               if (args.size() == 0) {
                   nb::object ttype           = nb::borrow<nb::object>(nb::type<Tick>());
                   nb::object tpq             = nb::int_(960);
                   nb::object tracks          = nb::none();
                   nb::object time_signatures = nb::none();
                   nb::object key_signatures  = nb::none();
                   nb::object tempos          = nb::none();
                   nb::object markers         = nb::none();
                   for (auto [k, v] : kwargs) {
                       const auto key = nb::cast<std::string_view>(k);
                       if (key == "ttype") {
                           ttype = nb::borrow(v);
                       } else if (key == "tpq") {
                           tpq = nb::borrow(v);
                       } else if (key == "tracks") {
                           tracks = nb::borrow(v);
                       } else if (key == "time_signatures") {
                           time_signatures = nb::borrow(v);
                       } else if (key == "key_signatures") {
                           key_signatures = nb::borrow(v);
                       } else if (key == "tempos") {
                           tempos = nb::borrow(v);
                       } else if (key == "markers") {
                           markers = nb::borrow(v);
                       } else {
                           throw nb::type_error(("Score() got an unexpected keyword argument '"
                                                 + std::string(key) + "'")
                                                    .c_str());
                       }
                   }
                   const i64 tpq_val = read_integer(tpq, "tpq");
                   init_wrapper(
                       self, with_unit(ttype, [&](auto unit_tag) {
                           using T = decltype(unit_tag);
                           return ScoreValue(
                               std::make_shared<Score<T>>(
                                   tpq_val,
                                   read_track_list_input<T>(tracks),
                                   read_event_list_input<TimeSignature<T>>(time_signatures),
                                   read_event_list_input<KeySignature<T>>(key_signatures),
                                   read_event_list_input<Tempo<T>>(tempos),
                                   read_event_list_input<TextEvent<T>>(markers)
                               )
                           );
                       })
                   );
                   return;
               }
               nb::handle first = args[0];
               if (!is_path_like(first)) {
                   if (!PyBool_Check(first.ptr())
                       && (PyLong_Check(first.ptr()) || nb::hasattr(first, "__index__"))) {
                       throw nb::type_error(
                           "Score() takes keyword-only arguments; pass tpq=... "
                           "(for example, Score(tpq=960)) instead."
                       );
                   }
                   throw nb::type_error(
                       "Score() takes keyword-only arguments; use Score.read_midi()/read_abc() "
                       "to read files, or score.copy()/score.to(ttype) to copy or convert."
                   );
               }
               if (args.size() > 2) {
                   throw nb::type_error(
                       "Deprecated Score(path, ttype=Tick) takes at most 2 positional arguments"
                   );
               }
               nb::object ttype = nb::borrow<nb::object>(nb::type<Tick>());
               if (args.size() == 2) {
                   if (kwargs.contains("ttype")) {
                       throw nb::type_error("Score() got multiple values for argument 'ttype'");
                   }
                   ttype = nb::borrow(args[1]);
               } else if (kwargs.contains("ttype")) {
                   ttype = nb::borrow(kwargs["ttype"]);
               }
               for (auto [k, _] : kwargs) {
                   const auto key = nb::cast<std::string_view>(k);
                   if (key != "ttype") {
                       throw nb::type_error(
                           ("Deprecated Score(path, ttype=Tick) got an unexpected keyword "
                            "argument '"
                            + std::string(key) + "'")
                               .c_str()
                       );
                   }
               }
               init_wrapper(self, read_score_by_extension(first, ttype, "Score(path)"));
           },
           nb::sig(
               "def __init__(self, *, ttype: type[Tick] | type[Quarter] | type[Second] = Tick, "
               "tpq: int = 960, tracks: collections.abc.Iterable[Track] | None = None, "
               "time_signatures: collections.abc.Iterable[TimeSignature] | None = None, "
               "key_signatures: collections.abc.Iterable[KeySignature] | None = None, "
               "tempos: collections.abc.Iterable[Tempo] | None = None, "
               "markers: collections.abc.Iterable[TextEvent] | None = None) -> None"
           ),
           "Create an in-memory Score. All arguments are keyword-only."
    )
        .def_static(
            "from_file",
            [](nb::handle path_obj, nb::handle ttype) {
                return wrap(read_score_by_extension(path_obj, ttype, "Score.from_file()"));
            },
            "path"_a,
            nb::kw_only(),
            "ttype"_a = nb::type<Tick>(),
            nb::sig(
                "def from_file(path: str | bytes | os.PathLike[str] | os.PathLike[bytes], *, "
                "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> Score"
            ),
            "Deprecated in 0.7 (removed in 0.8): use Score.read_midi() or Score.read_abc()."
        )
        .def_static(
            "from_midi",
            [](nb::handle data, nb::handle ttype, std::string_view overflow) {
                const MidiReadOptions opts{.overflow = read_byte_overflow(overflow)};
                const vec<u8>         bytes = copy_buffer_bytes(data);
                return with_unit(ttype, [&](auto unit_tag) {
                    using T = decltype(unit_tag);
                    return wrap(ScoreValue(
                        std::make_shared<Score<T>>(
                            Score<T>::from_core(symusic::Score<T>::from_midi(bytes, opts))
                        )
                    ));
                });
            },
            "data"_a,
            nb::kw_only(),
            "ttype"_a    = nb::type<Tick>(),
            "overflow"_a = "raise",
            nb::sig(
                "def from_midi(data: bytes | bytearray | memoryview, *, "
                "ttype: type[Tick] | type[Quarter] | type[Second] = Tick, "
                "overflow: str = 'raise') -> Score"
            ),
            "Parse Standard MIDI File bytes into a Score."
        )
        .def_static(
            "read_midi",
            [](nb::handle path_or_io, nb::handle ttype, std::string_view overflow) {
                const MidiReadOptions opts{.overflow = read_byte_overflow(overflow)};
                if (nb::hasattr(path_or_io, "read") && !is_path_like(path_or_io)) {
                    nb::object    raw   = path_or_io.attr("read")();
                    const vec<u8> bytes = copy_buffer_bytes(raw);
                    return with_unit(ttype, [&](auto unit_tag) {
                        using T = decltype(unit_tag);
                        return wrap(ScoreValue(
                            std::make_shared<Score<T>>(
                                Score<T>::from_core(symusic::Score<T>::from_midi(bytes, opts))
                            )
                        ));
                    });
                }
                const auto path = read_path(path_or_io);
                return with_unit(ttype, [&](auto unit_tag) {
                    using T = decltype(unit_tag);
                    return wrap(ScoreValue(
                        std::make_shared<Score<T>>(
                            Score<T>::from_core(symusic::Score<T>::read_midi(path, opts))
                        )
                    ));
                });
            },
            "path"_a,
            nb::kw_only(),
            "ttype"_a    = nb::type<Tick>(),
            "overflow"_a = "raise",
            nb::sig(
                "def read_midi(path: str | bytes | os.PathLike[str] | os.PathLike[bytes] | object, "
                "*, ttype: type[Tick] | type[Quarter] | type[Second] = Tick, "
                "overflow: str = 'raise') -> Score"
            ),
            "Read a Standard MIDI File from a path or binary stream."
        )
        .def(
            "to_bytes",
            [](const ScoreValue& self) { return encode_py_score_bytes(self); },
            nb::sig("def to_bytes(self) -> bytes"),
            "Encode this score as SYMS bytes."
        )
        .def_static(
            "from_bytes",
            [](nb::handle data, nb::handle ttype) {
                return wrap(decode_py_score_bytes(data, ttype));
            },
            "data"_a,
            nb::kw_only(),
            "ttype"_a = nb::none(),
            nb::sig(
                "def from_bytes(data: object, *, "
                "ttype: type[Tick] | type[Quarter] | type[Second] | None = None) -> Score"
            ),
            "Decode SYMS bytes into a Score."
        )
        .def(
            "to_midi",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) {
                    return python_bytes(ptr->to_core().to_midi());
                });
            },
            "Encode this score as Standard MIDI File bytes."
        )
        .def(
            "write_midi",
            [](const ScoreValue& self, nb::handle path_or_io) {
                write_midi_impl(self, path_or_io);
            },
            "path"_a,
            nb::sig(
                "def write_midi(self, path: str | bytes | os.PathLike[str] | os.PathLike[bytes] | "
                "object) -> None"
            ),
            "Write this score as a Standard MIDI File to a path or binary stream."
        )
        .def(
            "dump_midi",
            [](const ScoreValue& self, nb::handle path_or_io) {
                if (!is_path_like(path_or_io)) {
                    throw nb::type_error("Score.dump_midi() requires a path");
                }
                emit_future_warning(
                    "Score.dump_midi() is deprecated and will be removed in 0.8; "
                    "use Score.write_midi() instead."
                );
                write_midi_impl(self, path_or_io);
            },
            "path"_a,
            nb::sig(
                "def dump_midi(self, path: str | bytes | os.PathLike[str] | os.PathLike[bytes]) -> "
                "None"
            ),
            "Deprecated in 0.7 (removed in 0.8): use Score.write_midi() instead."
        )
        .def_static(
            "from_abc",
            [](nb::handle text, nb::handle ttype, nb::handle tune) {
                return nb::module_::import_("symusic._abc")
                    .attr("from_abc")(text, "ttype"_a = ttype, "tune"_a = tune);
            },
            "text"_a,
            nb::kw_only(),
            "ttype"_a = nb::type<Tick>(),
            "tune"_a  = nb::none(),
            nb::sig(
                "def from_abc(text: str, *, ttype: type[Tick] | type[Quarter] | type[Second] = "
                "Tick, tune: int | None = None) -> Score"
            ),
            "Parse ABC notation text into a Score (requires symusic[abc])."
        )
        .def_static(
            "read_abc",
            [](nb::handle path_or_io, nb::handle ttype, nb::handle tune) {
                return nb::module_::import_("symusic._abc")
                    .attr("read_abc")(path_or_io, "ttype"_a = ttype, "tune"_a = tune);
            },
            "path"_a,
            nb::kw_only(),
            "ttype"_a = nb::type<Tick>(),
            "tune"_a  = nb::none(),
            nb::sig(
                "def read_abc(path: str | bytes | os.PathLike[str] | os.PathLike[bytes] | object, "
                "*, ttype: type[Tick] | type[Quarter] | type[Second] = Tick, "
                "tune: int | None = None) -> Score"
            ),
            "Read ABC notation from a path or UTF-8 text stream (requires symusic[abc])."
        )
        .def(
            "to_abc",
            [](nb::handle py_self) {
                return nb::module_::import_("symusic._abc").attr("to_abc")(py_self);
            },
            nb::sig("def to_abc(self) -> str"),
            "Encode this score as ABC notation text (requires symusic[abc])."
        )
        .def(
            "write_abc",
            [](nb::handle py_self, nb::handle path_or_io) {
                nb::module_::import_("symusic._abc").attr("write_abc")(py_self, path_or_io);
            },
            "path"_a,
            nb::sig(
                "def write_abc(self, path: str | bytes | os.PathLike[str] | os.PathLike[bytes] | "
                "object) -> None"
            ),
            "Write this score as ABC notation to a path or UTF-8 text stream (requires "
            "symusic[abc])."
        )
        .def(
            "dump_abc",
            [](nb::handle py_self, nb::handle path_or_io) {
                if (!is_path_like(path_or_io)) {
                    throw nb::type_error("Score.dump_abc() requires a path");
                }
                emit_future_warning(
                    "Score.dump_abc() is deprecated and will be removed in 0.8; "
                    "use Score.write_abc() instead."
                );
                nb::module_::import_("symusic._abc").attr("write_abc")(py_self, path_or_io);
            },
            "path"_a,
            nb::sig(
                "def dump_abc(self, path: str | bytes | os.PathLike[str] | os.PathLike[bytes]) -> "
                "None"
            ),
            "Deprecated in 0.7 (removed in 0.8): use Score.write_abc() instead."
        )
        .def_prop_ro(
            "tpq",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->tpq; });
            },
            "Read-only ticks per quarter note (>= 1)."
        )
        .def_prop_ro(
            "ticks_per_quarter",
            [](const ScoreValue& self) {
                emit_future_warning(
                    "Score.ticks_per_quarter is deprecated and will be removed in 0.8; "
                    "use Score.tpq instead."
                );
                return self.visit([](const auto& ptr) -> i64 { return ptr->tpq; });
            },
            "Deprecated alias of ``tpq``. Removed in 0.8."
        )
        .def_prop_rw(
            "tracks",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) {
                    return wrap(TrackListValue(ptr->tracks));
                });
            },
            [](const ScoreValue& self, nb::handle value) {
                self.visit([&](const auto& ptr) {
                    using T     = UnitOf<decltype(ptr)>;
                    ptr->tracks = read_track_list_input<T>(value);
                });
            },
            "Tracks in this score."
        )
        .def(
            "start",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) { return TimeNumber(ptr->start()); });
            },
            "Return the earliest event time across the score, or 0 if empty."
        )
        .def(
            "end",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) { return TimeNumber(ptr->end()); });
            },
            "Return the latest event end time across the score, or 0 if empty."
        )
        .def(
            "note_count",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) { return ptr->note_count(); });
            },
            "Return the total number of notes across all tracks."
        )
        .def(
            "track_count",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) { return ptr->track_count(); });
            },
            "Return the number of tracks in this score."
        )
        .def(
            "is_empty",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) { return ptr->is_empty(); });
            },
            "Return True when no event exists anywhere in the score."
        )
        .def(
            "beats",
            [](const ScoreValue& self, nb::handle start) -> nb::object {
                return self.visit([&](const auto& ptr) -> nb::object {
                    using T      = UnitOf<decltype(ptr)>;
                    const auto s = read_time<T>(start, "start");
                    return nb::cast(to_numpy_array(ptr->beats(static_cast<time_input_t<T>>(s))));
                });
            },
            "start"_a = 0,
            nb::sig("def beats(self, start: int | float = 0) -> numpy.ndarray"),
            "Return a 1-D NumPy array of beat positions in ``[start, end())``."
        )
        .def(
            "downbeats",
            [](const ScoreValue& self, nb::handle start) -> nb::object {
                return self.visit([&](const auto& ptr) -> nb::object {
                    using T      = UnitOf<decltype(ptr)>;
                    const auto s = read_time<T>(start, "start");
                    return nb::cast(
                        to_numpy_array(ptr->downbeats(static_cast<time_input_t<T>>(s)))
                    );
                });
            },
            "start"_a = 0,
            nb::sig("def downbeats(self, start: int | float = 0) -> numpy.ndarray"),
            "Return a 1-D NumPy array of downbeat positions in ``[start, end())``."
        )
        .def(
            "sort",
            [](const ScoreValue& self, nb::handle reverse) {
                const bool rev   = read_bool(reverse, "reverse");
                const auto order = rev ? SortOrder::Descending : SortOrder::Ascending;
                self.visit([order](const auto& ptr) { ptr->sort(order); });
            },
            "reverse"_a = false,
            nb::sig("def sort(self, reverse: bool = False) -> None"),
            "Stably sort every unique event list in the score in place, keeping track order."
        )
        .def(
            "shift_time",
            [](const ScoreValue& self, nb::handle offset) {
                self.visit([&](const auto& ptr) {
                    using T          = UnitOf<decltype(ptr)>;
                    const auto delta = read_time<T>(offset, "offset");
                    ptr->shift_time(static_cast<time_input_t<T>>(delta));
                });
            },
            "offset"_a,
            nb::sig("def shift_time(self, offset: int | float) -> None"),
            "Shift every unique reachable event's time by *offset* in place."
        )
        .def(
            "shift_pitch",
            [](const ScoreValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([delta](const auto& ptr) { ptr->shift_pitch(delta); });
            },
            "offset"_a,
            nb::sig("def shift_pitch(self, offset: int) -> None"),
            "Shift every unique note's pitch across all tracks by *offset* in place."
        )
        .def(
            "shift_velocity",
            [](const ScoreValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([delta](const auto& ptr) { ptr->shift_velocity(delta); });
            },
            "offset"_a,
            nb::sig("def shift_velocity(self, offset: int) -> None"),
            "Shift every unique note's velocity across all tracks by *offset* in place."
        )
        .def(
            "clip",
            [](const ScoreValue& self,
               nb::handle        start,
               nb::handle        end,
               std::string_view  head,
               std::string_view  tail) {
                const ClipOptions opts{
                    .head = read_clip_mode(head, "head"),
                    .tail = read_clip_mode(tail, "tail"),
                };
                return self.visit([&](const auto& ptr) {
                    using T      = UnitOf<decltype(ptr)>;
                    const auto s = read_time<T>(start, "start");
                    const auto e = read_time<T>(end, "end");
                    return wrap(ScoreValue(
                        std::make_shared<Score<T>>(ptr->clip(
                            static_cast<time_input_t<T>>(s), static_cast<time_input_t<T>>(e), opts
                        ))
                    ));
                });
            },
            "start"_a,
            "end"_a,
            nb::kw_only(),
            "head"_a = "drop",
            "tail"_a = "keep",
            nb::sig(
                "def clip(self, start: int | float, end: int | float, *, "
                "head: str = 'drop', tail: str = 'keep') -> Score"
            ),
            "Return a new Score clipped to half-open ``[start, end)``."
        )
        .def(
            "adjust_time",
            [](const ScoreValue& self, const nb::iterable& original, const nb::iterable& target) {
                return self.visit([&](const auto& ptr) {
                    using T       = UnitOf<decltype(ptr)>;
                    const auto o  = read_times<T>(original, "original");
                    const auto tg = read_times<T>(target, "target");
                    return wrap(ScoreValue(std::make_shared<Score<T>>(ptr->adjust_time(o, tg))));
                });
            },
            "original"_a,
            "target"_a,
            nb::sig(
                "def adjust_time(self, original: collections.abc.Iterable[int | float], "
                "target: collections.abc.Iterable[int | float]) -> Score"
            ),
            "Return a new Score with times warped piecewise-linearly from *original* to *target*."
        )
        .def(
            "to",
            [](const ScoreValue& self, nb::handle ttype, nb::handle min_duration) {
                return with_unit(ttype, [&](auto target_tag) {
                    using To       = decltype(target_tag);
                    const auto min = read_duration<To>(min_duration);
                    return self.visit([&](const auto& ptr) {
                        return wrap(ScoreValue(
                            std::make_shared<Score<To>>(
                                ptr->template to<To>(static_cast<time_input_t<To>>(min))
                            )
                        ));
                    });
                });
            },
            "ttype"_a,
            "min_duration"_a = 0,
            nb::sig(
                "def to(self, ttype: type[Tick] | type[Quarter] | type[Second], "
                "min_duration: int | float = 0) -> Score"
            ),
            "Convert this score to *ttype* through its tempo map."
        )
        .def(
            "resample",
            [](const ScoreValue& self, nb::handle tpq, nb::handle min_duration) {
                const i64 target_tpq = read_integer(tpq, "tpq");
                const i32 min_dur    = read_duration<Tick>(min_duration);
                return self.visit([&](const auto& ptr) {
                    return wrap(ScoreValue(
                        std::make_shared<Score<Tick>>(
                            ptr->resample(target_tpq, static_cast<i64>(min_dur))
                        )
                    ));
                });
            },
            "tpq"_a,
            "min_duration"_a = 0,
            nb::sig("def resample(self, tpq: int, min_duration: int = 0) -> Score"),
            "Quantize this score to Tick at resolution *tpq* in one rounding step."
        )
        .def(
            "pianoroll",
            [](const ScoreValue&   self,
               const nb::iterable& modes,
               nb::handle          pitch_range,
               nb::handle          encode_velocity) {
                const auto opts = read_pianoroll_options(modes, pitch_range, encode_velocity);
                return self.visit([&](const auto& ptr) -> nb::ndarray<nb::numpy, pianoroll_t> {
                    using T = UnitOf<decltype(ptr)>;
                    if constexpr (!std::same_as<T, Tick>) {
                        throw nb::type_error("pianoroll() is only supported for Tick scores");
                    } else {
                        auto roll                        = ptr->pianoroll(opts);
                        const auto [m_d, tr_d, p_d, t_d] = roll.dims();
                        auto buf                         = std::move(roll).take();
                        return owned_array(
                            std::make_unique<vec<pianoroll_t>>(std::move(buf)),
                            [m_d, tr_d, p_d, t_d](auto& data, const nb::capsule& owner) {
                                static pianoroll_t empty = 0;
                                auto*              p     = data.empty() ? &empty : data.data();
                                return nb::ndarray<nb::numpy, pianoroll_t>(
                                    p, {m_d, tr_d, p_d, t_d}, owner
                                );
                            }
                        );
                    }
                });
            },
            "modes"_a           = nb::make_tuple("frame", "onset"),
            "pitch_range"_a     = nb::make_tuple(0, 128),
            "encode_velocity"_a = false,
            nb::sig(
                "def pianoroll(self, modes: collections.abc.Iterable[str] = ('frame', 'onset'), "
                "pitch_range: tuple[int, int] = (0, 128), encode_velocity: bool = False) "
                "-> numpy.ndarray"
            ),
            "Render a 4-D (mode, track, pitch, time) uint8 pianoroll for a Tick score."
        )
        .def(
            "copy",
            [](const ScoreValue& self) {
                return wrap(deep_copy_model(self, [](const auto& ptr, nb::dict& memo) {
                    return deepcopy_score_handle(ptr, memo);
                }));
            },
            "Return a deep, alias-preserving copy of this score."
        )
        .def(
            "__copy__",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) {
                    using T = UnitOf<decltype(ptr)>;
                    return wrap(ScoreValue(std::make_shared<Score<T>>(*ptr)));
                });
            }
        )
        .def(
            "__deepcopy__",
            [](nb::handle py_self, nb::handle memo) {
                const auto& self = nb::cast<const ScoreValue&>(py_self);
                return deepcopy_score_obj(py_self, self, memo);
            },
            "memo"_a = nb::none()
        )
        .def(
            "__repr__",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) { return score_repr(*ptr); });
            }
        )
        .def(
            "__eq__",
            [](const ScoreValue& self, nb::handle other) -> nb::object {
                if (!nb::isinstance<ScoreValue>(other)) { return nb::borrow(Py_NotImplemented); }
                const auto& rhs = nb::cast<const ScoreValue&>(other);
                const bool  eq  = self.visit([&](const auto& ptr) {
                    const auto* match = rhs.find<UnitOf<decltype(ptr)>>();
                    return match != nullptr && (ptr == *match || *ptr == **match);
                });
                return nb::bool_(eq);
            },
            "other"_a.none()
        )
        .def(
            "__getstate__",
            [](const ScoreValue& self) {
                return self.visit([](const auto& ptr) {
                    using T = UnitOf<decltype(ptr)>;
                    return std::make_tuple(
                        nb::borrow<nb::type_object>(nb::type<T>()),
                        python_bytes(dump_zpp_score(*ptr))
                    );
                });
            }
        )
        .def(
            "__setstate__",
            [](nb::pointer_and_handle<ScoreValue>            self,
               const std::tuple<nb::type_object, nb::bytes>& state) {
                const auto& [marker, data] = state;
                const std::span<const u8> span(
                    reinterpret_cast<const u8*>(data.c_str()), data.size()
                );
                init_wrapper(
                    self, with_unit(marker, [&](auto unit_tag) {
                        using T = decltype(unit_tag);
                        return ScoreValue(std::make_shared<Score<T>>(load_zpp_score<T>(span)));
                    })
                );
            },
            "state"_a
        );

#ifdef SYMUSIC_HAS_C_SCORE
    cls.def(
           "__symusic_c_score__",
           [](const ScoreValue& self) { return export_c_score_capsule(self); },
           "Export a self-contained copying SymusicCScore v1 PyCapsule snapshot."
    )
        .def_static(
            "from_c_score",
            [](nb::handle obj) { return wrap(import_c_score_capsule(obj)); },
            "obj"_a,
            nb::sig("def from_c_score(obj: object) -> Score"),
            "Import a Score from a __symusic_c_score__() object or PyCapsule('symusic_c_score')."
        );
#endif
}

}   // namespace symusic::py
