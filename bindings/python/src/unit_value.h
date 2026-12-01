#pragma once

#include <cerrno>
#include <concepts>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <variant>

#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/variant.h>

#include "py_model.h"

namespace symusic::py {

namespace nb = nanobind;
using namespace nb::literals;

// Single-class-per-concept wrapper holding a std::variant over Tick, Quarter, and Second handles.
template<template<class> class Data>
class UnitValue {
    using Storage = std::variant<shared<Data<Tick>>, shared<Data<Quarter>>, shared<Data<Second>>>;
    Storage value_;

public:
    template<class Pointer>
    explicit UnitValue(Pointer ptr) : value_(std::move(ptr)) {}

    template<class Function>
    decltype(auto) visit(Function&& function) const {
        return std::visit(std::forward<Function>(function), value_);
    }

    template<TType T>
    [[nodiscard]] const shared<Data<T>>* find() const noexcept {
        return std::get_if<shared<Data<T>>>(&value_);
    }

    template<TType T>
    [[nodiscard]] const shared<Data<T>>& get() const {
        if (const auto* ptr = find<T>()) { return *ptr; }
        throw nb::type_error("Time units must match");
    }

    [[nodiscard]] const void* raw_ptr() const noexcept {
        return std::visit([](const auto& ptr) -> const void* { return ptr.get(); }, value_);
    }
};

// Wrapper types for all 8 events, Track, Score, and TrackList.
using NoteValue          = UnitValue<Note>;
using PedalValue         = UnitValue<Pedal>;
using ControlChangeValue = UnitValue<ControlChange>;
using PitchBendValue     = UnitValue<PitchBend>;
using TimeSignatureValue = UnitValue<TimeSignature>;
using KeySignatureValue  = UnitValue<KeySignature>;
using TempoValue         = UnitValue<Tempo>;
using TextEventValue     = UnitValue<TextEvent>;
using TrackValue         = UnitValue<Track>;
using ScoreValue         = UnitValue<Score>;

template<TType T>
using TrackPyVec     = PyVec<Track<T>>;
using TrackListValue = UnitValue<TrackPyVec>;

template<template<class> class Event>
struct EventTag {
    using wrapper = UnitValue<Event>;

    template<TType T>
    using type = Event<T>;
};

using EventTags = std::tuple<
    EventTag<Note>,
    EventTag<Pedal>,
    EventTag<ControlChange>,
    EventTag<PitchBend>,
    EventTag<TimeSignature>,
    EventTag<KeySignature>,
    EventTag<Tempo>,
    EventTag<TextEvent>>;

template<class Tag, TType... Units>
auto event_list_types(std::tuple<Units...>)
    -> std::tuple<shared<PyVec<typename Tag::template type<Units>>>...>;

using Units = std::tuple<Tick, Quarter, Second>;

template<class... Tags>
auto all_event_list_types(std::tuple<Tags...>)
    -> decltype(std::tuple_cat(event_list_types<Tags>(Units{})...));

template<class... Pointers>
auto event_list_variant(std::tuple<Pointers...>*) -> std::variant<Pointers...>;

using EventListStorage = decltype(event_list_variant(
    static_cast<decltype(all_event_list_types(EventTags{}))*>(nullptr)
));

class EventListValue {
    EventListStorage value_;

public:
    template<TimeEvent E>
    explicit EventListValue(shared<PyVec<E>> ptr) : value_(std::move(ptr)) {}

    template<class Function>
    decltype(auto) visit(Function&& function) const {
        return std::visit(std::forward<Function>(function), value_);
    }

    template<TimeEvent E>
    [[nodiscard]] const shared<PyVec<E>>* find() const noexcept {
        return std::get_if<shared<PyVec<E>>>(&value_);
    }

    template<TimeEvent E>
    [[nodiscard]] const shared<PyVec<E>>& get() const {
        if (const auto* ptr = find<E>()) { return *ptr; }
        throw nb::type_error("EventList event type and time unit must match");
    }

    [[nodiscard]] const void* raw_ptr() const noexcept {
        return std::visit([](const auto& ptr) -> const void* { return ptr.get(); }, value_);
    }
};

// Maps a concrete C++ event or Track type back to its Python wrapper class.
template<typename Native>
struct WrapperFor;

template<template<class> class Concept, TType T>
struct WrapperFor<Concept<T>> {
    using type = UnitValue<Concept>;
};

template<typename Native>
using WrapperForT = typename WrapperFor<std::remove_cvref_t<Native>>::type;

template<typename Native>
struct NativeUnit {
    using type = typename Native::ttype;
};
template<typename E>
struct NativeUnit<PyVec<E>> : NativeUnit<E> {};

template<typename Pointer>
using UnitOf = typename NativeUnit<typename std::remove_cvref_t<Pointer>::element_type>::type;

template<typename Pointer>
using ElementOf = typename std::remove_cvref_t<Pointer>::element_type::value_type;

template<TType T>
[[nodiscard]] inline constexpr const char* unit_name() noexcept {
    if constexpr (std::same_as<T, Tick>) {
        return "Tick";
    } else if constexpr (std::same_as<T, Quarter>) {
        return "Quarter";
    } else {
        return "Second";
    }
}

template<class Result, class Map, class Function, class First, class... Rest>
Result with_marker(
    nb::handle marker, const char* error, Map map, Function& function, std::tuple<First, Rest...>
) {
    if (marker.is(map(First{}))) { return function(First{}); }
    if constexpr (sizeof...(Rest) > 0) {
        return with_marker<Result>(marker, error, map, function, std::tuple<Rest...>{});
    } else {
        throw nb::type_error(error);
    }
}

template<class Function>
decltype(auto) with_unit(nb::handle marker, Function&& function) {
    return with_marker<decltype(function(Tick{}))>(
        marker,
        "ttype must be Tick, Quarter, or Second",
        [](auto unit) { return nb::type<decltype(unit)>(); },
        function,
        Units{}
    );
}

template<class Function>
decltype(auto) with_event_type(nb::handle event_cls, Function&& function) {
    return with_marker<decltype(function(EventTag<Note>{}))>(
        event_cls,
        "event_type must be Note, Pedal, ControlChange, PitchBend, TimeSignature, KeySignature, "
        "Tempo, or TextEvent",
        [](auto tag) { return nb::type<typename decltype(tag)::wrapper>(); },
        function,
        EventTags{}
    );
}

// Strict numeric input helpers per semantics.md#numeric-input.
inline i64 read_index(nb::handle input, const char* const field_name, auto overflow_error) {
    if (PyBool_Check(input.ptr())) {
        throw nb::type_error((std::string(field_name) + " must be an integer, not bool").c_str());
    }
    auto index = nb::steal<nb::object>(PyNumber_Index(input.ptr()));
    if (!index.is_valid()) { nb::raise_python_error(); }
    int        overflow = 0;
    const auto value    = PyLong_AsLongLongAndOverflow(index.ptr(), &overflow);
    if (PyErr_Occurred()) { nb::raise_python_error(); }
    if (overflow != 0) { throw overflow_error(field_name); }
    return static_cast<i64>(value);
}

inline i64 read_integer(nb::handle input, const char* const field_name) {
    return read_index(input, field_name, [](const char* name) {
        return std::invalid_argument(std::string(name) + " is out of range");
    });
}

inline bool read_bool(nb::handle input, const char* const field_name) {
    if (!PyBool_Check(input.ptr())) {
        throw nb::type_error((std::string(field_name) + " must be a bool").c_str());
    }
    return input.ptr() == Py_True;
}

inline f64 read_f64(nb::handle input, const char* const field_name) {
    if (PyBool_Check(input.ptr())) {
        throw nb::type_error((std::string(field_name) + " must be numeric, not bool").c_str());
    }
    const double value = PyFloat_AsDouble(input.ptr());
    if (value == -1.0 && PyErr_Occurred()) { nb::raise_python_error(); }
    return value;
}

template<TType T>
[[nodiscard]] inline time_input_t<T> read_time_input(nb::handle input, const char* field_name) {
    if constexpr (std::same_as<T, Tick>) {
        return read_index(input, field_name, [](const char* name) {
            return std::overflow_error(std::string(name) + " must fit in 32-bit Tick range");
        });
    } else {
        return read_f64(input, field_name);
    }
}

template<TType T>
[[nodiscard]] inline typename T::unit read_time(
    nb::handle input, const char* const field_name = "time"
) {
    return detail::checked_time_input<T>(read_time_input<T>(input, field_name), field_name);
}

template<TType T>
[[nodiscard]] inline typename T::unit read_duration(nb::handle input) {
    return detail::checked_duration_input<T>(read_time_input<T>(input, "duration"));
}

template<TType T>
[[nodiscard]] inline vec<typename T::unit> read_times(
    const nb::iterable& times, const char* const field_name
) {
    vec<typename T::unit> result;
    for (nb::handle item : times) { result.push_back(read_time<T>(item, field_name)); }
    return result;
}

using TimeNumber = std::variant<i32, f32>;

inline ClipMode read_clip_mode(const std::string_view value, const char* const param_name) {
    if (value == "drop") { return ClipMode::Drop; }
    if (value == "cut") { return ClipMode::Cut; }
    if (value == "keep") { return ClipMode::Keep; }
    throw std::invalid_argument(
        std::string(param_name) + " must be 'drop', 'cut', or 'keep', got '" + std::string(value)
        + "'"
    );
}

inline ByteOverflow read_byte_overflow(const std::string_view value) {
    if (value == "raise") { return ByteOverflow::Raise; }
    if (value == "clamp") { return ByteOverflow::Clamp; }
    throw std::invalid_argument(
        "overflow must be 'raise' or 'clamp', got '" + std::string(value) + "'"
    );
}

inline PianorollMode read_pianoroll_mode(const std::string_view value) {
    if (value == "onset") { return PianorollMode::Onset; }
    if (value == "frame") { return PianorollMode::Frame; }
    if (value == "offset") { return PianorollMode::Offset; }
    throw std::invalid_argument(
        "pianoroll mode must be 'onset', 'frame', or 'offset', got '" + std::string(value) + "'"
    );
}

inline PianorollOptions read_pianoroll_options(
    const nb::iterable& modes_in, nb::handle pitch_range_in, nb::handle encode_velocity_in
) {
    PianorollOptions opts;
    opts.modes.clear();
    for (nb::handle item : modes_in) {
        if (!nb::isinstance<nb::str>(item)) {
            throw nb::type_error("pianoroll modes must be strings");
        }
        opts.modes.push_back(read_pianoroll_mode(nb::cast<std::string_view>(item)));
    }
    nb::tuple range_tuple;
    if (!nb::try_cast(pitch_range_in, range_tuple) || range_tuple.size() != 2) {
        throw nb::type_error("pitch_range must be a 2-tuple of integers");
    }
    const i64 low  = read_integer(range_tuple[0], "pitch_range[0]");
    const i64 high = read_integer(range_tuple[1], "pitch_range[1]");
    if (low < 0 || high > 128 || low >= high) {
        throw std::invalid_argument(
            "pitch_range must satisfy 0 <= low < high <= 128, got (" + std::to_string(low) + ", "
            + std::to_string(high) + ")"
        );
    }
    opts.pitch_range     = {static_cast<u8>(low), static_cast<u8>(high)};
    opts.encode_velocity = read_bool(encode_velocity_in, "encode_velocity");
    return opts;
}

inline nb::bytes python_bytes(const std::span<const u8> bytes) {
    return nb::bytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

inline void emit_future_warning(const char* const message) {
    if (PyErr_WarnEx(PyExc_FutureWarning, message, 1) < 0) { nb::raise_python_error(); }
}

[[nodiscard]] inline bool is_path_like(nb::handle obj) {
    return nb::isinstance<nb::str>(obj) || nb::isinstance<nb::bytes>(obj)
           || nb::hasattr(obj, "__fspath__");
}

template<class Owner>
auto owned_array(std::unique_ptr<Owner> owner, auto make_array) {
    nb::capsule capsule(owner.get(), [](void* ptr) noexcept { delete static_cast<Owner*>(ptr); });
    auto*       data = owner.release();
    return make_array(*data, capsule);
}

template<class Scalar>
auto to_numpy_array(vec<Scalar> values) {
    return owned_array(
        std::make_unique<vec<Scalar>>(std::move(values)), [](auto& data, const nb::capsule& owner) {
            static Scalar empty{};
            auto*         ptr = data.empty() ? &empty : data.data();
            return nb::ndarray<nb::numpy, Scalar>(ptr, {data.size()}, owner);
        }
    );
}

// Reentrancy guard for container callbacks (sort(key=...), is_sorted(key=...), filtered(pred)).
// GIL is always held while executing Python callbacks on CPython, so a thread-local set of active
// container addresses blocks structural mutation cleanly without mutating PyVec itself.
class ReentrancyRegistry {
public:
    static auto& active() { return active_list_callbacks(); }
    static void  check_not_locked(const void* ptr) { check_list_mutation(ptr); }
};

class ReentrancyGuard {
    const void* ptr_;

public:
    explicit ReentrancyGuard(const void* ptr) : ptr_(ptr) {
        if (!ReentrancyRegistry::active().insert(ptr_).second) {
            throw std::invalid_argument("Re-entrant operation on list during callback");
        }
    }

    ReentrancyGuard(const ReentrancyGuard&)            = delete;
    ReentrancyGuard& operator=(const ReentrancyGuard&) = delete;

    ~ReentrancyGuard() noexcept { ReentrancyRegistry::active().erase(ptr_); }
};

// Non-callable GenericAlias subclass so Score[Second]() raises TypeError per python-api.md §1
// while typing.get_origin / get_args / isinstance(..., Score[Tick]) behave identically to PEP 585.
inline nb::object make_non_callable_generic_alias(nb::handle origin, nb::handle args) {
    nb::object types_mod = nb::module_::import_("types");
    nb::object base_cls  = types_mod.attr("GenericAlias");
    // Retrieve or create the lightweight subclass on the types module? No, keep it on symusic._core
    // via a local module attribute set once in NB_MODULE(_core, m) to avoid any C++ static
    // nb::object!
    nb::object core_mod  = nb::module_::import_("symusic._core");
    nb::object alias_cls = core_mod.attr("_GenericAlias");
    return alias_cls(origin, args);
}

inline void register_generic_alias_type(nb::module_& m) {
    // Define a tiny non-callable types.GenericAlias subclass in Python with zero C++ static state.
    nb::dict ns;
    nb::module_::import_("builtins")
        .attr("exec")(
            "import types\n"
            "class _GenericAlias(types.GenericAlias):\n"
            "    def __call__(self, *args, **kwargs):\n"
            "        raise TypeError(\n"
            "            f'Cannot instantiate parameterized generic {self!r}; '\n"
            "            f'pass ttype=... to {self.__origin__.__name__}(...) instead'\n"
            "        )\n",
            ns
        );
    m.attr("_GenericAlias") = ns["_GenericAlias"];
}

// Helper for defining a final generic class whose __class_getitem__ returns _GenericAlias
// (non-callable at runtime) and whose __hash__ is None.
template<class Value, class... Extra>
auto bind_final_generic(
    nb::module_& module,
    const char*  name,
    const char*  doc,
    const char*  base = nullptr,
    const Extra&... extra
) {
    const auto signature
        = std::string("class ") + name + "(" + (base ? base : "typing.Generic[_Unit]") + ")";
    auto type = nb::class_<Value>(
        module, name, nb::is_final(), nb::sig(signature.c_str()), doc, extra...
    );
    type.def_static(
        "__class_getitem__",
        [name](nb::handle item) {
            nb::handle cls = nb::type<Value>();
            return make_non_callable_generic_alias(cls, item);
        },
        nb::sig("def __class_getitem__(cls, item: object, /) -> object")
    );
    type.attr("__hash__") = nb::none();
    return type;
}

template<class Value, class... Extra>
auto unit_class(
    nb::module_& module,
    const char*  name,
    const char*  doc,
    const char*  base = nullptr,
    const Extra&... extra
) {
    auto type = bind_final_generic<Value>(module, name, doc, base, extra...);
    type.def_prop_ro(
        "ttype",
        [](const Value& self) {
            return self.visit([](const auto& ptr) {
                return nb::borrow<nb::type_object>(nb::type<UnitOf<decltype(ptr)>>());
            });
        },
        nb::sig("def ttype(self, /) -> type[Tick] | type[Quarter] | type[Second]"),
        "The marker class for this object's time unit."
    );
    return type;
}

// Translates std::filesystem::filesystem_error into the matching OSError subclass by errno.
inline nb::str decode_path(const std::filesystem::path& path) {
    const auto& native = path.native();
    const auto  length = static_cast<Py_ssize_t>(native.size());
#ifdef _WIN32
    return nb::steal<nb::str>(PyUnicode_FromWideChar(native.data(), length));
#else
    return nb::steal<nb::str>(PyUnicode_DecodeFSDefaultAndSize(native.data(), length));
#endif
}

inline void register_filesystem_error_translator() {
    nb::register_exception_translator([](const std::exception_ptr& exception, void*) {
        try {
            std::rethrow_exception(exception);
        } catch (const std::filesystem::filesystem_error& error) {
            nb::object filename;
            if (!error.path1().empty()) {
                filename = decode_path(error.path1());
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

// Convert a Python str or os.PathLike[str] (or bytes/PathLike[bytes]) to std::filesystem::path.
inline std::filesystem::path read_path(nb::handle obj) {
    nb::object os_mod = nb::module_::import_("os");
    nb::object fspath = os_mod.attr("fspath")(obj);
    if (nb::isinstance<nb::str>(fspath)) {
        auto s = nb::cast<std::string>(fspath);
        return std::filesystem::path(
            std::u8string_view(reinterpret_cast<const char8_t*>(s.data()), s.size())
        );
    }
    if (nb::isinstance<nb::bytes>(fspath)) {
        auto b = nb::cast<nb::bytes>(fspath);
        return std::filesystem::path(std::string_view(b.c_str(), b.size()));
    }
    throw nb::type_error("Expected str, bytes, or os.PathLike");
}

}   // namespace symusic::py
