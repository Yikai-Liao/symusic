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

constexpr const char* kEventShiftTimeDoc
    = "Add *offset* to ``time`` in place. Raises ``OverflowError`` or ``ValueError`` if invalid.";
constexpr const char* kEventEndDoc
    = "Read-only end time (``time + duration``) in the event's time unit.";
constexpr const char* kEventCopyDoc = "Return an independent copy of this event.";

// Fast native Py_tp_getset descriptor for Note.time and Note.duration (salvaged from 7d3ed33
// and upgraded with strict 0.7 numeric validation).
template<std::size_t I>
struct NoteTimeField {
    static PyObject* get(PyObject* self, void*) noexcept {
        const auto* note = ready_note(self);
        if (!note) { return nullptr; }
        return note->visit([](const auto& ptr) -> PyObject* {
            using T          = UnitOf<decltype(ptr)>;
            const auto value = (*ptr).*std::get<I>(detail::event_fields<Note<T>>).second;
            if constexpr (std::same_as<T, Tick>) {
                return PyLong_FromLong(value);
            } else {
                return PyFloat_FromDouble(static_cast<double>(value));
            }
        });
    }

    static int set(PyObject* self, PyObject* value, void*) noexcept {
        const auto* note = ready_note(self);
        if (!note) { return -1; }
        if (!value) {
            PyErr_SetString(PyExc_AttributeError, "Cannot delete a note time field");
            return -1;
        }
        try {
            note->visit([&](const auto& ptr) {
                using T = UnitOf<decltype(ptr)>;
                if constexpr (I == 0) {
                    ptr->time = read_time<T>(value, "time");
                } else {
                    ptr->duration = read_duration<T>(value);
                }
            });
            return 0;
        } catch (nb::python_error& error) {
            error.restore();
        } catch (const nb::builtin_exception& error) {
            PyErr_SetString(builtin_exception_type(error.type()), error.what());
        } catch (const std::invalid_argument& error) {
            PyErr_SetString(PyExc_ValueError, error.what());
        } catch (const std::overflow_error& error) {
            PyErr_SetString(PyExc_OverflowError, error.what());
        } catch (const std::bad_alloc&) { PyErr_NoMemory(); } catch (const std::exception& error) {
            PyErr_SetString(PyExc_RuntimeError, error.what());
        } catch (...) { PyErr_SetString(PyExc_RuntimeError, "Unexpected C++ exception"); }
        return -1;
    }

private:
    static PyObject* builtin_exception_type(const nb::exception_type kind) noexcept {
        switch (kind) {
        case nb::exception_type::type_error: return PyExc_TypeError;
        case nb::exception_type::value_error: return PyExc_ValueError;
        case nb::exception_type::index_error: return PyExc_IndexError;
        case nb::exception_type::key_error: return PyExc_KeyError;
        case nb::exception_type::attribute_error: return PyExc_AttributeError;
        default: return PyExc_RuntimeError;
        }
    }

    static const NoteValue* ready_note(PyObject* self) noexcept {
        if (!nb::inst_ready(self)) {
            PyErr_SetString(PyExc_TypeError, "Note object is not initialized");
            return nullptr;
        }
        return nb::inst_ptr<NoteValue>(self);
    }
};

constexpr PyGetSetDef kNoteTimeGetSet[] = {
    {"time",
     &NoteTimeField<0>::get,
     &NoteTimeField<0>::set,
     "Event onset time in the note's time unit.",
     nullptr},
    {"duration",
     &NoteTimeField<1>::get,
     &NoteTimeField<1>::set,
     "Non-negative duration in the note's time unit.",
     nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr},
};

constexpr PyType_Slot kNoteSlots[] = {
    {Py_tp_getset, const_cast<PyGetSetDef*>(kNoteTimeGetSet)},
    {0, nullptr},
};

template<template<class> class Event>
void bind_common_event_ops(nb::class_<UnitValue<Event>>& type) {
    using Value = UnitValue<Event>;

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
            kEventShiftTimeDoc
    )
        .def(
            "copy",
            [](const Value& self) {
                return self.visit([](const auto& ptr) {
                    using E = typename std::remove_cvref_t<decltype(ptr)>::element_type;
                    return Value(pyvec::make_handle<E>(*ptr));
                });
            },
            kEventCopyDoc
        )
        .def(
            "__copy__",
            [](const Value& self) {
                return self.visit([](const auto& ptr) {
                    using E = typename std::remove_cvref_t<decltype(ptr)>::element_type;
                    return Value(pyvec::make_handle<E>(*ptr));
                });
            }
        )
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
            [](Value* self, const std::tuple<nb::type_object, nb::bytes>& state) {
                const auto& [marker, data] = state;
                const std::span<const u8> span(
                    reinterpret_cast<const u8*>(data.c_str()), data.size()
                );
                new (self) Value(with_unit(marker, [&](auto unit_tag) {
                    using T = decltype(unit_tag);
                    return Value(pyvec::make_handle<Event<T>>(load_zpp_event<Event<T>>(span)));
                }));
            },
            "state"_a
        );
}

template<template<class> class Event>
void bind_time_property(nb::class_<UnitValue<Event>>& type) {
    using Value = UnitValue<Event>;
    type.def_prop_rw(
        "time",
        [](const Value& self) {
            return self.visit([](const auto& ptr) { return TimeNumber(ptr->time); });
        },
        [](const Value& self, nb::handle value) {
            self.visit([&](const auto& ptr) {
                using T   = UnitOf<decltype(ptr)>;
                ptr->time = read_time<T>(value, "time");
            });
        },
        "Event time in the object's time unit."
    );
}

template<template<class> class Event>
void bind_duration_and_end(nb::class_<UnitValue<Event>>& type, const bool bind_duration) {
    using Value = UnitValue<Event>;
    if (bind_duration) {
        type.def_prop_rw(
            "duration",
            [](const Value& self) {
                return self.visit([](const auto& ptr) { return TimeNumber(ptr->duration); });
            },
            [](const Value& self, nb::handle value) {
                self.visit([&](const auto& ptr) {
                    using T       = UnitOf<decltype(ptr)>;
                    ptr->duration = read_duration<T>(value);
                });
            },
            "Non-negative duration in the event's time unit."
        );
    }
    type.def_prop_ro(
        "end",
        [](const Value& self) {
            return self.visit([](const auto& ptr) { return TimeNumber(ptr->end()); });
        },
        kEventEndDoc
    );
}

void bind_note(nb::module_& m) {
    auto cls = unit_class<NoteValue>(
        m,
        "Note",
        "Musical note event with onset time, duration, pitch (0..127), and velocity (0..127).",
        nullptr,
        nb::type_slots(kNoteSlots)
    );
    cls.def(
           "__init__",
           [](NoteValue* self,
              nb::handle time,
              nb::handle duration,
              nb::handle pitch,
              nb::handle velocity,
              nb::handle ttype) {
               const i64 p = read_integer(pitch, "pitch");
               const i64 v = read_integer(velocity, "velocity");
               new (self) NoteValue(with_unit(ttype, [&](auto unit_tag) {
                   using T      = decltype(unit_tag);
                   const auto t = read_time<T>(time, "time");
                   const auto d = read_duration<T>(duration);
                   return NoteValue(
                       pyvec::make_handle<Note<T>>(
                           static_cast<time_input_t<T>>(t), static_cast<time_input_t<T>>(d), p, v
                       )
                   );
               }));
           },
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
        .def_prop_rw(
            "pitch",
            [](const NoteValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->pitch; });
            },
            [](const NoteValue& self, nb::handle value) {
                const i8 checked
                    = detail::checked_int_range<i8>(read_integer(value, "pitch"), 0, 127, "pitch");
                self.visit([checked](const auto& ptr) { ptr->pitch = checked; });
            },
            "MIDI pitch in 0..127."
        )
        .def_prop_rw(
            "velocity",
            [](const NoteValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->velocity; });
            },
            [](const NoteValue& self, nb::handle value) {
                const i8 checked = detail::checked_int_range<i8>(
                    read_integer(value, "velocity"), 0, 127, "velocity"
                );
                self.visit([checked](const auto& ptr) { ptr->velocity = checked; });
            },
            "MIDI velocity in 0..127."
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
        )
        .def_prop_rw(
            "start",
            [](const NoteValue& self) {
                emit_future_warning(
                    "Note.start is deprecated and will be removed in 0.8; use Note.time instead."
                );
                return self.visit([](const auto& ptr) { return TimeNumber(ptr->time); });
            },
            [](const NoteValue& self, nb::handle value) {
                emit_future_warning(
                    "Note.start is deprecated and will be removed in 0.8; use Note.time instead."
                );
                self.visit([&](const auto& ptr) {
                    using T   = UnitOf<decltype(ptr)>;
                    ptr->time = read_time<T>(value, "time");
                });
            },
            "Deprecated alias of ``time``. Removed in 0.8."
        );
    bind_duration_and_end(cls, false);
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "duration", "pitch", "velocity");
}

void bind_pedal(nb::module_& m) {
    auto cls = unit_class<PedalValue>(
        m, "Pedal", "Sustain pedal span derived from CC64 controls or constructed directly."
    );
    cls.def(
           "__init__",
           [](PedalValue* self, nb::handle time, nb::handle duration, nb::handle ttype) {
               new (self) PedalValue(with_unit(ttype, [&](auto unit_tag) {
                   using T      = decltype(unit_tag);
                   const auto t = read_time<T>(time, "time");
                   const auto d = read_duration<T>(duration);
                   return PedalValue(
                       pyvec::make_handle<Pedal<T>>(
                           static_cast<time_input_t<T>>(t), static_cast<time_input_t<T>>(d)
                       )
                   );
               }));
           },
           "time"_a,
           "duration"_a,
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, time: int | float, duration: int | float, *, "
               "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
           ),
           "Create a sustain pedal event."
    )
        .def_prop_rw(
            "start",
            [](const PedalValue& self) {
                emit_future_warning(
                    "Pedal.start is deprecated and will be removed in 0.8; use Pedal.time instead."
                );
                return self.visit([](const auto& ptr) { return TimeNumber(ptr->time); });
            },
            [](const PedalValue& self, nb::handle value) {
                emit_future_warning(
                    "Pedal.start is deprecated and will be removed in 0.8; use Pedal.time instead."
                );
                self.visit([&](const auto& ptr) {
                    using T   = UnitOf<decltype(ptr)>;
                    ptr->time = read_time<T>(value, "time");
                });
            },
            "Deprecated alias of ``time``. Removed in 0.8."
        );
    bind_time_property(cls);
    bind_duration_and_end(cls, true);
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
           [](ControlChangeValue* self,
              nb::handle          time,
              nb::handle          number,
              nb::handle          value,
              nb::handle          ttype) {
               const i64 num = read_integer(number, "number");
               const i64 val = read_integer(value, "value");
               new (self) ControlChangeValue(with_unit(ttype, [&](auto unit_tag) {
                   using T      = decltype(unit_tag);
                   const auto t = read_time<T>(time, "time");
                   return ControlChangeValue(
                       pyvec::make_handle<ControlChange<T>>(
                           static_cast<time_input_t<T>>(t), num, val
                       )
                   );
               }));
           },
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
    )
        .def_prop_rw(
            "number",
            [](const ControlChangeValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->number; });
            },
            [](const ControlChangeValue& self, nb::handle value) {
                const u8 checked = detail::checked_int_range<u8>(
                    read_integer(value, "number"), 0, 127, "number"
                );
                self.visit([checked](const auto& ptr) { ptr->number = checked; });
            },
            "Controller number in 0..127."
        )
        .def_prop_rw(
            "value",
            [](const ControlChangeValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->value; });
            },
            [](const ControlChangeValue& self, nb::handle value) {
                const u8 checked
                    = detail::checked_int_range<u8>(read_integer(value, "value"), 0, 127, "value");
                self.visit([checked](const auto& ptr) { ptr->value = checked; });
            },
            "Controller value in 0..127."
        );
    bind_time_property(cls);
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "number", "value");
}

void bind_pitch_bend(nb::module_& m) {
    auto cls = unit_class<PitchBendValue>(
        m, "PitchBend", "MIDI pitch bend event with value in -8192..8191."
    );
    cls.def(
           "__init__",
           [](PitchBendValue* self, nb::handle time, nb::handle value, nb::handle ttype) {
               const i64 val = read_integer(value, "value");
               new (self) PitchBendValue(with_unit(ttype, [&](auto unit_tag) {
                   using T      = decltype(unit_tag);
                   const auto t = read_time<T>(time, "time");
                   return PitchBendValue(
                       pyvec::make_handle<PitchBend<T>>(static_cast<time_input_t<T>>(t), val)
                   );
               }));
           },
           "time"_a,
           "value"_a,
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, time: int | float, value: int, *, "
               "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
           ),
           "Create a pitch bend event."
    )
        .def_prop_rw(
            "value",
            [](const PitchBendValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->value; });
            },
            [](const PitchBendValue& self, nb::handle value) {
                const i32 checked = detail::checked_int_range<i32>(
                    read_integer(value, "value"), -8192, 8191, "value"
                );
                self.visit([checked](const auto& ptr) { ptr->value = checked; });
            },
            "Signed 14-bit pitch bend value in -8192..8191."
        );
    bind_time_property(cls);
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
           [](TimeSignatureValue* self,
              nb::handle          time,
              nb::handle          numerator,
              nb::handle          denominator,
              nb::handle          ttype) {
               const i64 num = read_integer(numerator, "numerator");
               const i64 den = read_integer(denominator, "denominator");
               new (self) TimeSignatureValue(with_unit(ttype, [&](auto unit_tag) {
                   using T      = decltype(unit_tag);
                   const auto t = read_time<T>(time, "time");
                   return TimeSignatureValue(
                       pyvec::make_handle<TimeSignature<T>>(
                           static_cast<time_input_t<T>>(t), num, den
                       )
                   );
               }));
           },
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
    )
        .def_prop_rw(
            "numerator",
            [](const TimeSignatureValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->numerator; });
            },
            [](const TimeSignatureValue& self, nb::handle value) {
                const u8 checked = detail::checked_int_range<u8>(
                    read_integer(value, "numerator"), 1, 255, "numerator"
                );
                self.visit([checked](const auto& ptr) { ptr->numerator = checked; });
            },
            "Time signature numerator in 1..255."
        )
        .def_prop_rw(
            "denominator",
            [](const TimeSignatureValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->denominator; });
            },
            [](const TimeSignatureValue& self, nb::handle value) {
                const u8 checked = detail::checked_time_signature_denominator(
                    read_integer(value, "denominator")
                );
                self.visit([checked](const auto& ptr) { ptr->denominator = checked; });
            },
            "Power-of-two time signature denominator in 1..128."
        );
    bind_time_property(cls);
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "numerator", "denominator");
}

void bind_key_signature(nb::module_& m) {
    auto cls = unit_class<KeySignatureValue>(
        m, "KeySignature", "Key signature event with fifths (-7..7) and minor flag."
    );
    cls.def(
           "__init__",
           [](KeySignatureValue* self,
              nb::handle         time,
              nb::handle         fifths,
              nb::handle         minor,
              nb::handle         ttype) {
               const i64  f  = read_integer(fifths, "fifths");
               const bool mi = read_bool(minor, "minor");
               new (self) KeySignatureValue(with_unit(ttype, [&](auto unit_tag) {
                   using T      = decltype(unit_tag);
                   const auto t = read_time<T>(time, "time");
                   return KeySignatureValue(
                       pyvec::make_handle<KeySignature<T>>(static_cast<time_input_t<T>>(t), f, mi)
                   );
               }));
           },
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
        .def_prop_rw(
            "fifths",
            [](const KeySignatureValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->fifths; });
            },
            [](const KeySignatureValue& self, nb::handle value) {
                const i8 checked
                    = detail::checked_int_range<i8>(read_integer(value, "fifths"), -7, 7, "fifths");
                self.visit([checked](const auto& ptr) { ptr->fifths = checked; });
            },
            "Number of sharps (positive) or flats (negative) in -7..7."
        )
        .def_prop_rw(
            "minor",
            [](const KeySignatureValue& self) {
                return self.visit([](const auto& ptr) { return ptr->minor; });
            },
            [](const KeySignatureValue& self, nb::handle value) {
                const bool checked = read_bool(value, "minor");
                self.visit([checked](const auto& ptr) { ptr->minor = checked; });
            },
            "True for minor mode, False for major mode."
        )
        .def_prop_ro(
            "tonic",
            [](const KeySignatureValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->tonic(); });
            },
            "Read-only tonic pitch class in 0..11."
        );
    bind_time_property(cls);
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "fifths", "minor");
}

void bind_tempo(nb::module_& m) {
    auto cls = unit_class<TempoValue>(
        m, "Tempo", "Tempo change event stored as positive microseconds per quarter note (mspq)."
    );
    cls.def(
           "__init__",
           [](
               TempoValue* self, nb::handle time, nb::handle qpm, nb::handle mspq, nb::handle ttype
           ) {
               const bool has_qpm  = !qpm.is_none();
               const bool has_mspq = !mspq.is_none();
               if (has_qpm && has_mspq) {
                   throw std::invalid_argument("Specify either qpm or mspq, not both");
               }
               if (!has_qpm && !has_mspq) {
                   throw std::invalid_argument("Specify either qpm or mspq");
               }
               new (self) TempoValue(with_unit(ttype, [&](auto unit_tag) {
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
        )
        .def_prop_rw(
            "mspq",
            [](const TempoValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->mspq; });
            },
            [](const TempoValue& self, nb::handle value) {
                const i32 checked = detail::checked_int_range<i32>(
                    read_integer(value, "mspq"), 1, std::numeric_limits<i32>::max(), "mspq"
                );
                self.visit([checked](const auto& ptr) { ptr->mspq = checked; });
            },
            "Microseconds per quarter note (>= 1)."
        );
    bind_time_property(cls);
    bind_common_event_ops(cls);
    cls.attr("__match_args__") = nb::make_tuple("time", "qpm");
}

void bind_text_event(nb::module_& m) {
    auto cls = unit_class<TextEventValue>(
        m, "TextEvent", "UTF-8 text event used for lyrics and score markers."
    );
    cls.def(
           "__init__",
           [](TextEventValue* self, nb::handle time, std::string text, nb::handle ttype) {
               new (self) TextEventValue(with_unit(ttype, [&](auto unit_tag) {
                   using T      = decltype(unit_tag);
                   const auto t = read_time<T>(time, "time");
                   return TextEventValue(
                       pyvec::make_handle<TextEvent<T>>(
                           static_cast<time_input_t<T>>(t), std::move(text)
                       )
                   );
               }));
           },
           "time"_a,
           "text"_a,
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, time: int | float, text: str, *, "
               "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
           ),
           "Create a text event."
    )
        .def_prop_rw(
            "text",
            [](const TextEventValue& self) {
                return self.visit([](const auto& ptr) { return ptr->text; });
            },
            [](const TextEventValue& self, std::string text) {
                self.visit([&](const auto& ptr) { ptr->text = std::move(text); });
            },
            "UTF-8 text payload."
        );
    bind_time_property(cls);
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
