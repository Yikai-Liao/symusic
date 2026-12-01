#include "binding_registration.h"

#include <new>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include <nanobind/stl/string.h>
#include <nanobind/stl/tuple.h>

#include "deepcopy.h"
#include "repr.h"
#include "symusic/detail/event_fields.h"
#include "unit_value.h"
#include "zpp_pickle.h"

namespace symusic::py {

namespace {

constexpr const char* EVENT_SHIFT_TIME_DOC
    = "Add *offset* to ``time`` in place. Raises ``OverflowError`` or ``ValueError`` if invalid.";
constexpr const char* EVENT_END_DOC
    = "Read-only end time (``time + duration``) in the event's time unit.";
constexpr const char* EVENT_COPY_DOC = "Return an independent copy of this event.";

template<template<class> class Event>
void bind_common_event_ops(nb::class_<UnitValue<Event>>& type) {
    using Value = UnitValue<Event>;

    const auto copy_event = [](const Value& self) {
        return self.visit([](const auto& ptr) {
            using E = typename std::remove_cvref_t<decltype(ptr)>::element_type;
            return wrap(Value(pyvec::make_handle<E>(*ptr)));
        });
    };

    type.def(
            "shift_time",
            [](const Value& self, nb::handle offset) {
                self.visit([&](const auto& ptr) {
                    using T          = UnitOf<decltype(ptr)>;
                    const auto delta = read_time<T>(offset, "offset");
                    symusic::shift_time(*ptr, static_cast<time_input_t<T>>(delta));
                });
            },
            "offset"_a,
            nb::sig("def shift_time(self, offset: int | float) -> None"),
            EVENT_SHIFT_TIME_DOC
    )
        .def("copy", copy_event, EVENT_COPY_DOC)
        .def("__copy__", copy_event)
        .def(
            "__deepcopy__",
            [](nb::handle py_self, nb::handle memo) {
                const auto& self = nb::cast<const Value&>(py_self);
                return deepcopy_event_obj(py_self, self, memo);
            },
            "memo"_a = nb::none()
        )
        .def(
            "__repr__",
            [](const Value& self) {
                return self.visit([](const auto& ptr) { return event_repr(*ptr); });
            }
        )
        .def(
            "__eq__",
            [](const Value& self, nb::handle other) -> nb::object {
                if (!nb::isinstance<Value>(other)) { return nb::borrow(Py_NotImplemented); }
                const auto& rhs = nb::cast<const Value&>(other);
                const bool  eq  = self.visit([&](const auto& ptr) {
                    const auto* match = rhs.template find<UnitOf<decltype(ptr)>>();
                    return match != nullptr && (ptr == *match || *ptr == **match);
                });
                return nb::bool_(eq);
            },
            "other"_a.none()
        )
        .def(
            "__getstate__",
            [](const Value& self) {
                return self.visit([](const auto& ptr) {
                    using T = UnitOf<decltype(ptr)>;
                    return std::make_tuple(
                        nb::borrow<nb::type_object>(nb::type<T>()),
                        python_bytes(dump_zpp_event(*ptr))
                    );
                });
            }
        )
        .def(
            "__setstate__",
            [](nb::pointer_and_handle<Value>                 self,
               const std::tuple<nb::type_object, nb::bytes>& state) {
                const auto& [marker, data] = state;
                const std::span<const u8> span(
                    reinterpret_cast<const u8*>(data.c_str()), data.size()
                );
                init_wrapper(
                    self, with_unit(marker, [&](auto unit_tag) {
                        using T = decltype(unit_tag);
                        return Value(pyvec::make_handle<Event<T>>(load_zpp_event<Event<T>>(span)));
                    })
                );
            },
            "state"_a
        );
}

template<class E, std::size_t I>
auto read_event_field(nb::handle input) {
    using T             = typename E::ttype;
    using Field         = detail::EventField<E, I>;
    constexpr auto name = std::get<I>(detail::event_fields<E>).first;
    if constexpr (I == 0 || name == "duration") {
        return read_time_input<T>(input, name.data());
    } else if constexpr (std::same_as<Field, bool>) {
        return read_bool(input, name.data());
    } else if constexpr (std::same_as<Field, std::string>) {
        if (!nb::isinstance<nb::str>(input)) { throw nb::type_error("text must be a str"); }
        return nb::cast<std::string>(input);
    } else {
        return read_integer(input, name.data());
    }
}

template<template<class> class Event, class... Args>
void construct_event(nb::pointer_and_handle<UnitValue<Event>> self, nb::handle unit, Args... args) {
    init_wrapper(self, with_unit(unit, [&](auto tag) {
                     using E = Event<decltype(tag)>;
                     return [&]<std::size_t... I>(std::index_sequence<I...>) {
                         const auto fields = std::tuple{read_event_field<E, I>(args)...};
                         return UnitValue<Event>(std::apply(
                             [](const auto&... values) { return pyvec::make_handle<E>(values...); },
                             fields
                         ));
                     }(std::index_sequence_for<Args...>{});
                 }));
}

template<std::size_t I, template<class> class Event>
void bind_event_field(
    nb::class_<UnitValue<Event>>& type,
    const char*                   doc,
    const char*                   alias   = nullptr,
    const char*                   warning = nullptr
) {
    using Value         = UnitValue<Event>;
    constexpr auto name = std::get<I>(detail::event_fields<Event<Tick>>).first;
    type.def_prop_rw(
        alias ? alias : name.data(),
        [warning](const Value& self) {
            if (warning) { emit_future_warning(warning); }
            return self.visit([](const auto& ptr) {
                using E           = typename std::remove_cvref_t<decltype(ptr)>::element_type;
                const auto& value = (*ptr).*std::get<I>(detail::event_fields<E>).second;
                if constexpr (I == 0 || std::get<I>(detail::event_fields<E>).first == "duration") {
                    return TimeNumber(value);
                } else {
                    return value;
                }
            });
        },
        [warning](const Value& self, nb::handle input) {
            if (warning) { emit_future_warning(warning); }
            self.visit([&](const auto& ptr) {
                using E     = typename std::remove_cvref_t<decltype(ptr)>::element_type;
                auto& value = (*ptr).*std::get<I>(detail::event_fields<E>).second;
                if constexpr (std::same_as<detail::EventField<E, I>, std::string>) {
                    value = read_event_field<E, I>(input);
                } else {
                    value = detail::checked_event_field<E, I>(read_event_field<E, I>(input));
                }
            });
        },
        doc
    );
}

template<template<class> class Event>
void bind_duration_and_end(nb::class_<UnitValue<Event>>& type) {
    bind_event_field<1>(type, "Non-negative duration in the event's time unit.");
    type.def_prop_ro(
        "end",
        [](const UnitValue<Event>& self) {
            return self.visit([](const auto& ptr) { return TimeNumber(ptr->end()); });
        },
        EVENT_END_DOC
    );
}

void bind_note(nb::module_& m) {
    auto cls = unit_class<NoteValue>(
        m,
        "Note",
        "Musical note event with onset time, duration, pitch (0..127), and velocity (0..127)."
    );
    cls.def(
           "__init__",
           [](nb::pointer_and_handle<NoteValue> self,
              nb::handle                        time,
              nb::handle                        duration,
              nb::handle                        pitch,
              nb::handle                        velocity,
              nb::handle ttype) { construct_event(self, ttype, time, duration, pitch, velocity); },
           "time"_a,
           "duration"_a,
           "pitch"_a,
           "velocity"_a = 64,
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, time: int | float, duration: int | float, pitch: int, "
               "velocity: int = 64, *, ttype: type[Tick] | type[Quarter] | type[Second] = Tick) "
               "-> None"
           ),
           "Create a note event."
    )
        .def(
            "is_silent",
            [](const NoteValue& self) {
                return self.visit([](const auto& ptr) { return ptr->is_silent(); });
            },
            "Return True when duration == 0 or velocity == 0."
        )
        .def(
            "shift_pitch",
            [](const NoteValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([delta](const auto& ptr) { ptr->shift_pitch(delta); });
            },
            "offset"_a,
            nb::sig("def shift_pitch(self, offset: int) -> None"),
            "Add *offset* to ``pitch`` in place. Raises ``ValueError`` outside 0..127."
        )
        .def(
            "shift_velocity",
            [](const NoteValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([delta](const auto& ptr) { ptr->shift_velocity(delta); });
            },
            "offset"_a,
            nb::sig("def shift_velocity(self, offset: int) -> None"),
            "Add *offset* to ``velocity`` in place. Raises ``ValueError`` outside 0..127."
        );
    bind_event_field<2>(cls, "MIDI pitch in 0..127.");
    bind_event_field<3>(cls, "MIDI velocity in 0..127.");
    bind_event_field<0>(
        cls,
        "Deprecated alias of ``time``. Removed in 0.8.",
        "start",
        "Note.start is deprecated and will be removed in 0.8; use Note.time instead."
    );
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_duration_and_end(cls);
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "duration", "pitch", "velocity");
}

void bind_pedal(nb::module_& m) {
    auto cls = unit_class<PedalValue>(
        m, "Pedal", "Sustain pedal span derived from CC64 controls or constructed directly."
    );
    cls.def(
        "__init__",
        [](nb::pointer_and_handle<PedalValue> self,
           nb::handle                         time,
           nb::handle                         duration,
           nb::handle ttype) { construct_event(self, ttype, time, duration); },
        "time"_a,
        "duration"_a,
        nb::kw_only(),
        "ttype"_a = nb::type<Tick>(),
        nb::sig(
            "def __init__(self, time: int | float, duration: int | float, *, "
            "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
        ),
        "Create a sustain pedal event."
    );
    bind_event_field<0>(
        cls,
        "Deprecated alias of ``time``. Removed in 0.8.",
        "start",
        "Pedal.start is deprecated and will be removed in 0.8; use Pedal.time instead."
    );
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_duration_and_end(cls);
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "duration");
}

void bind_control_change(nb::module_& m) {
    auto cls = unit_class<ControlChangeValue>(
        m,
        "ControlChange",
        "MIDI control change event with controller number (0..127) and value (0..127)."
    );
    cls.def(
        "__init__",
        [](nb::pointer_and_handle<ControlChangeValue> self,
           nb::handle                                 time,
           nb::handle                                 number,
           nb::handle                                 value,
           nb::handle ttype) { construct_event(self, ttype, time, number, value); },
        "time"_a,
        "number"_a,
        "value"_a,
        nb::kw_only(),
        "ttype"_a = nb::type<Tick>(),
        nb::sig(
            "def __init__(self, time: int | float, number: int, value: int, *, "
            "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
        ),
        "Create a control change event."
    );
    bind_event_field<1>(cls, "Controller number in 0..127.");
    bind_event_field<2>(cls, "Controller value in 0..127.");
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "number", "value");
}

void bind_pitch_bend(nb::module_& m) {
    auto cls = unit_class<PitchBendValue>(
        m, "PitchBend", "MIDI pitch bend event with value in -8192..8191."
    );
    cls.def(
        "__init__",
        [](nb::pointer_and_handle<PitchBendValue> self,
           nb::handle                             time,
           nb::handle                             value,
           nb::handle ttype) { construct_event(self, ttype, time, value); },
        "time"_a,
        "value"_a,
        nb::kw_only(),
        "ttype"_a = nb::type<Tick>(),
        nb::sig(
            "def __init__(self, time: int | float, value: int, *, "
            "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
        ),
        "Create a pitch bend event."
    );
    bind_event_field<1>(cls, "Signed 14-bit pitch bend value in -8192..8191.");
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "value");
}

void bind_time_signature(nb::module_& m) {
    auto cls = unit_class<TimeSignatureValue>(
        m,
        "TimeSignature",
        "Time signature event with numerator (1..255) and power-of-two denominator (1..128)."
    );
    cls.def(
        "__init__",
        [](nb::pointer_and_handle<TimeSignatureValue> self,
           nb::handle                                 time,
           nb::handle                                 numerator,
           nb::handle                                 denominator,
           nb::handle ttype) { construct_event(self, ttype, time, numerator, denominator); },
        "time"_a,
        "numerator"_a,
        "denominator"_a,
        nb::kw_only(),
        "ttype"_a = nb::type<Tick>(),
        nb::sig(
            "def __init__(self, time: int | float, numerator: int, denominator: int, *, "
            "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
        ),
        "Create a time signature event."
    );
    bind_event_field<1>(cls, "Time signature numerator in 1..255.");
    bind_event_field<2>(cls, "Power-of-two time signature denominator in 1..128.");
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "numerator", "denominator");
}

void bind_key_signature(nb::module_& m) {
    auto cls = unit_class<KeySignatureValue>(
        m, "KeySignature", "Key signature event with fifths (-7..7) and minor flag."
    );
    cls.def(
           "__init__",
           [](nb::pointer_and_handle<KeySignatureValue> self,
              nb::handle                                time,
              nb::handle                                fifths,
              nb::handle                                minor,
              nb::handle ttype) { construct_event(self, ttype, time, fifths, minor); },
           "time"_a,
           "fifths"_a,
           "minor"_a = false,
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, time: int | float, fifths: int, minor: bool = False, *, "
               "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
           ),
           "Create a key signature event."
    )
        .def_prop_ro(
            "tonic",
            [](const KeySignatureValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->tonic(); });
            },
            "Read-only tonic pitch class in 0..11."
        );
    bind_event_field<1>(cls, "Number of sharps (positive) or flats (negative) in -7..7.");
    bind_event_field<2>(cls, "True for minor mode, False for major mode.");
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "fifths", "minor");
}

void bind_tempo(nb::module_& m) {
    auto cls = unit_class<TempoValue>(
        m, "Tempo", "Tempo change event stored as positive microseconds per quarter note (mspq)."
    );
    cls.def(
           "__init__",
           [](nb::pointer_and_handle<TempoValue> self,
              nb::handle                         time,
              nb::handle                         qpm,
              nb::handle                         mspq,
              nb::handle                         ttype) {
               const bool has_qpm  = !qpm.is_none();
               const bool has_mspq = !mspq.is_none();
               if (has_qpm && has_mspq) {
                   throw std::invalid_argument("Specify either qpm or mspq, not both");
               }
               if (!has_qpm && !has_mspq) {
                   throw std::invalid_argument("Specify either qpm or mspq");
               }
               init_wrapper(self, with_unit(ttype, [&](auto unit_tag) {
                                using T      = decltype(unit_tag);
                                const auto t = read_time<T>(time, "time");
                                if (has_qpm) {
                                    const f64 q = read_f64(qpm, "qpm");
                                    return TempoValue(
                                        pyvec::make_handle<Tempo<T>>(
                                            Tempo<T>::from_qpm(static_cast<time_input_t<T>>(t), q)
                                        )
                                    );
                                }
                                const i64 m_val = read_integer(mspq, "mspq");
                                return TempoValue(
                                    pyvec::make_handle<Tempo<T>>(
                                        Tempo<T>::from_mspq(static_cast<time_input_t<T>>(t), m_val)
                                    )
                                );
                            }));
           },
           "time"_a,
           "qpm"_a = nb::none(),
           nb::kw_only(),
           "mspq"_a  = nb::none(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, time: int | float, qpm: float | None = None, *, "
               "mspq: int | None = None, ttype: type[Tick] | type[Quarter] | type[Second] = Tick) "
               "-> None"
           ),
           "Create a tempo event from either *qpm* or *mspq*."
    )
        .def_prop_rw(
            "qpm",
            [](const TempoValue& self) {
                return self.visit([](const auto& ptr) { return ptr->qpm(); });
            },
            [](const TempoValue& self, nb::handle value) {
                const f64 q = read_f64(value, "qpm");
                self.visit([q](const auto& ptr) { ptr->set_qpm(q); });
            },
            "Quarter notes per minute, derived from ``mspq``."
        );
    bind_event_field<1>(cls, "Microseconds per quarter note (>= 1).");
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "qpm");
}

void bind_text_event(nb::module_& m) {
    auto cls = unit_class<TextEventValue>(
        m, "TextEvent", "UTF-8 text event used for lyrics and score markers."
    );
    cls.def(
        "__init__",
        [](nb::pointer_and_handle<TextEventValue> self,
           nb::handle                             time,
           nb::handle                             text,
           nb::handle ttype) { construct_event(self, ttype, time, text); },
        "time"_a,
        "text"_a,
        nb::kw_only(),
        "ttype"_a = nb::type<Tick>(),
        nb::sig(
            "def __init__(self, time: int | float, text: str, *, "
            "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
        ),
        "Create a text event."
    );
    bind_event_field<1>(cls, "UTF-8 text payload.");
    bind_event_field<0>(cls, "Event time in the object's time unit.");
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "text");
}

}   // namespace

void bind_event_types(nb::module_& m) {
    bind_note(m);
    bind_pedal(m);
    bind_control_change(m);
    bind_pitch_bend(m);
    bind_time_signature(m);
    bind_key_signature(m);
    bind_tempo(m);
    bind_text_event(m);
}

}   // namespace symusic::py
