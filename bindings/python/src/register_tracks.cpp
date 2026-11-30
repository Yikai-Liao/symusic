#include "binding_registration.h"

#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>
#include <nanobind/stl/tuple.h>

#include "deepcopy.h"
#include "repr.h"
#include "unit_value.h"
#include "zpp_pickle.h"

namespace symusic::py {

void bind_track_type(nb::module_& m) {
    auto cls = unit_class<TrackValue>(
        m,
        "Track",
        "Instrument or drum track holding notes, controls, pitch bends, and lyrics.",
        nullptr,
        nb::is_weak_referenceable()
    );

    cls.def(
           "__init__",
           [](TrackValue* self,
              std::string name,
              nb::handle  program,
              nb::handle  is_drum,
              nb::handle  notes,
              nb::handle  controls,
              nb::handle  pitch_bends,
              nb::handle  lyrics,
              nb::handle  ttype) {
               const i64  prog = read_integer(program, "program");
               const bool drum = read_bool(is_drum, "is_drum");
               new (self) TrackValue(with_unit(ttype, [&](auto unit_tag) {
                   using T = decltype(unit_tag);
                   return TrackValue(
                       std::make_shared<Track<T>>(
                           std::move(name),
                           prog,
                           drum,
                           read_event_list_input<Note<T>>(notes),
                           read_event_list_input<ControlChange<T>>(controls),
                           read_event_list_input<PitchBend<T>>(pitch_bends),
                           read_event_list_input<TextEvent<T>>(lyrics)
                       )
                   );
               }));
           },
           "name"_a        = "",
           "program"_a     = 0,
           "is_drum"_a     = false,
           "notes"_a       = nb::none(),
           "controls"_a    = nb::none(),
           "pitch_bends"_a = nb::none(),
           "lyrics"_a      = nb::none(),
           nb::kw_only(),
           "ttype"_a = nb::type<Tick>(),
           nb::sig(
               "def __init__(self, name: str = '', program: int = 0, is_drum: bool = False, "
               "notes: collections.abc.Iterable[Note] | None = None, "
               "controls: collections.abc.Iterable[ControlChange] | None = None, "
               "pitch_bends: collections.abc.Iterable[PitchBend] | None = None, "
               "lyrics: collections.abc.Iterable[TextEvent] | None = None, *, "
               "ttype: type[Tick] | type[Quarter] | type[Second] = Tick) -> None"
           ),
           "Create a Track."
    )
        .def_prop_rw(
            "name",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return ptr->name; });
            },
            [](const TrackValue& self, std::string value) {
                self.visit([&](const auto& ptr) { ptr->name = std::move(value); });
            },
            "Track name (UTF-8)."
        )
        .def_prop_rw(
            "program",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) -> i64 { return ptr->program; });
            },
            [](const TrackValue& self, nb::handle value) {
                const u8 checked = detail::checked_int_range<u8>(
                    read_integer(value, "program"), 0, 127, "program"
                );
                self.visit([checked](const auto& ptr) { ptr->program = checked; });
            },
            "General MIDI program number in 0..127."
        )
        .def_prop_rw(
            "is_drum",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return ptr->is_drum; });
            },
            [](const TrackValue& self, nb::handle value) {
                const bool drum = read_bool(value, "is_drum");
                self.visit([drum](const auto& ptr) { ptr->is_drum = drum; });
            },
            "True for percussion tracks (MIDI channel 9)."
        )
        .def_prop_rw(
            "notes",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return EventListValue(ptr->notes); });
            },
            [](const TrackValue& self, nb::handle value) {
                self.visit([&](const auto& ptr) {
                    using T    = UnitOf<decltype(ptr)>;
                    ptr->notes = read_event_list_input<Note<T>>(value);
                });
            },
            "Note events in this track."
        )
        .def_prop_rw(
            "controls",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return EventListValue(ptr->controls); });
            },
            [](const TrackValue& self, nb::handle value) {
                self.visit([&](const auto& ptr) {
                    using T       = UnitOf<decltype(ptr)>;
                    ptr->controls = read_event_list_input<ControlChange<T>>(value);
                });
            },
            "Control change events in this track."
        )
        .def_prop_rw(
            "pitch_bends",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return EventListValue(ptr->pitch_bends); });
            },
            [](const TrackValue& self, nb::handle value) {
                self.visit([&](const auto& ptr) {
                    using T          = UnitOf<decltype(ptr)>;
                    ptr->pitch_bends = read_event_list_input<PitchBend<T>>(value);
                });
            },
            "Pitch bend events in this track."
        )
        .def_prop_rw(
            "lyrics",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return EventListValue(ptr->lyrics); });
            },
            [](const TrackValue& self, nb::handle value) {
                self.visit([&](const auto& ptr) {
                    using T     = UnitOf<decltype(ptr)>;
                    ptr->lyrics = read_event_list_input<TextEvent<T>>(value);
                });
            },
            "Lyric text events in this track."
        )
        .def(
            "start",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return TimeNumber(ptr->start()); });
            },
            "Return the earliest event time in the track, or 0 if empty."
        )
        .def(
            "end",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return TimeNumber(ptr->end()); });
            },
            "Return the latest event end time in the track, or 0 if empty."
        )
        .def(
            "is_empty",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return ptr->is_empty(); });
            },
            "Return True when the track contains no events."
        )
        .def(
            "pedals",
            [](const TrackValue& self) -> nb::tuple {
                return self.visit([](const auto& ptr) -> nb::tuple {
                    using T          = UnitOf<decltype(ptr)>;
                    auto     derived = ptr->pedals();
                    nb::list items;
                    for (const Pedal<T>& p : derived) {
                        items.append(PedalValue(pyvec::make_handle<Pedal<T>>(p)));
                    }
                    return nb::tuple(items);
                });
            },
            nb::sig("def pedals(self) -> tuple[Pedal, ...]"),
            "Derive closed sustain pedal regions from CC64 controls."
        )
        .def(
            "sort",
            [](const TrackValue& self, nb::handle reverse) {
                const bool rev   = read_bool(reverse, "reverse");
                const auto order = rev ? SortOrder::Descending : SortOrder::Ascending;
                self.visit([order](const auto& ptr) { ptr->sort(order); });
            },
            "reverse"_a = false,
            nb::sig("def sort(self, reverse: bool = False) -> None"),
            "Stably sort all event lists in this track in place."
        )
        .def(
            "shift_time",
            [](const TrackValue& self, nb::handle offset) {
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
            [](const TrackValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([delta](const auto& ptr) { ptr->shift_pitch(delta); });
            },
            "offset"_a,
            nb::sig("def shift_pitch(self, offset: int) -> None"),
            "Shift every unique note's pitch by *offset* in place."
        )
        .def(
            "shift_velocity",
            [](const TrackValue& self, nb::handle offset) {
                const i64 delta = read_integer(offset, "offset");
                self.visit([delta](const auto& ptr) { ptr->shift_velocity(delta); });
            },
            "offset"_a,
            nb::sig("def shift_velocity(self, offset: int) -> None"),
            "Shift every unique note's velocity by *offset* in place."
        )
        .def(
            "clip",
            [](const TrackValue& self,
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
                    return TrackValue(
                        std::make_shared<Track<T>>(ptr->clip(
                            static_cast<time_input_t<T>>(s), static_cast<time_input_t<T>>(e), opts
                        ))
                    );
                });
            },
            "start"_a,
            "end"_a,
            nb::kw_only(),
            "head"_a = "drop",
            "tail"_a = "keep",
            nb::sig(
                "def clip(self, start: int | float, end: int | float, *, "
                "head: str = 'drop', tail: str = 'keep') -> Track"
            ),
            "Return a new Track clipped to half-open ``[start, end)``."
        )
        .def(
            "adjust_time",
            [](const TrackValue& self, const nb::iterable& original, const nb::iterable& target) {
                return self.visit([&](const auto& ptr) {
                    using T       = UnitOf<decltype(ptr)>;
                    const auto o  = read_times<T>(original, "original");
                    const auto tg = read_times<T>(target, "target");
                    return TrackValue(std::make_shared<Track<T>>(ptr->adjust_time(o, tg)));
                });
            },
            "original"_a,
            "target"_a,
            nb::sig(
                "def adjust_time(self, original: collections.abc.Iterable[int | float], "
                "target: collections.abc.Iterable[int | float]) -> Track"
            ),
            "Return a new Track with times warped piecewise-linearly from *original* to *target*."
        )
        .def(
            "pianoroll",
            [](const TrackValue&   self,
               const nb::iterable& modes,
               nb::handle          pitch_range,
               nb::handle          encode_velocity) {
                const auto opts = read_pianoroll_options(modes, pitch_range, encode_velocity);
                return self.visit([&](const auto& ptr) -> nb::ndarray<nb::numpy, pianoroll_t> {
                    using T = UnitOf<decltype(ptr)>;
                    if constexpr (!std::same_as<T, Tick>) {
                        throw nb::type_error("pianoroll() is only supported for Tick tracks");
                    } else {
                        auto roll                  = ptr->pianoroll(opts);
                        const auto [m_d, p_d, t_d] = roll.dims();
                        auto buf                   = std::move(roll).take();
                        return owned_array(
                            std::make_unique<vec<pianoroll_t>>(std::move(buf)),
                            [m_d, p_d, t_d](auto& data, const nb::capsule& owner) {
                                static pianoroll_t empty = 0;
                                auto*              p     = data.empty() ? &empty : data.data();
                                return nb::ndarray<nb::numpy, pianoroll_t>(
                                    p, {m_d, p_d, t_d}, owner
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
            "Render a 3-D (mode, pitch, time) uint8 pianoroll for a Tick track."
        )
        .def(
            "copy",
            [](const TrackValue& self) { return deep_copy_track(self); },
            "Return a deep, alias-preserving copy of this track."
        )
        .def(
            "__copy__",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) {
                    using T = UnitOf<decltype(ptr)>;
                    return TrackValue(std::make_shared<Track<T>>(*ptr));
                });
            }
        )
        .def(
            "__deepcopy__",
            [](nb::handle py_self, nb::handle memo) {
                const auto& self = nb::cast<const TrackValue&>(py_self);
                return deepcopy_track_obj(py_self, self, memo);
            },
            "memo"_a = nb::none()
        )
        .def(
            "__repr__",
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) { return track_repr(*ptr); });
            }
        )
        .def(
            "__eq__",
            [](const TrackValue& self, nb::handle other) -> nb::object {
                if (!nb::isinstance<TrackValue>(other)) { return nb::borrow(Py_NotImplemented); }
                const auto& rhs = nb::cast<const TrackValue&>(other);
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
            [](const TrackValue& self) {
                return self.visit([](const auto& ptr) {
                    using T = UnitOf<decltype(ptr)>;
                    return std::make_tuple(
                        nb::borrow<nb::type_object>(nb::type<T>()),
                        python_bytes(dump_zpp_track(*ptr))
                    );
                });
            }
        )
        .def(
            "__setstate__",
            [](TrackValue* self, const std::tuple<nb::type_object, nb::bytes>& state) {
                const auto& [marker, data] = state;
                const std::span<const u8> span(
                    reinterpret_cast<const u8*>(data.c_str()), data.size()
                );
                new (self) TrackValue(with_unit(marker, [&](auto unit_tag) {
                    using T = decltype(unit_tag);
                    return TrackValue(std::make_shared<Track<T>>(load_zpp_track<T>(span)));
                }));
            },
            "state"_a
        );
}

}   // namespace symusic::py
