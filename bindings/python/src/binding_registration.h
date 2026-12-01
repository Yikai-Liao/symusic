#pragma once

#include <nanobind/nanobind.h>

#include "unit_value.h"
#include "wrapper_cache.h"

namespace symusic::py {

void bind_event_types(nb::module_& m);
void bind_list_types(nb::module_& m);
void bind_track_type(nb::module_& m);
void bind_score_type(nb::module_& m);

// Shared container-assignment semantics per python-api.md §2:
// - Existing EventList of matching (E, T): share underlying PyVec with zero copy.
// - Plain iterable of matching items: create a new PyVec sharing each item's underlying handle.
// - None: create an empty flat PyVec.
template<TimeEvent E>
[[nodiscard]] inline shared<PyVec<E>> read_event_list_input(nb::handle source) {
    if (!source.is_valid() || source.is_none()) { return make_empty_pyvec<E>(); }
    if (nb::isinstance<EventListValue>(source)) {
        return nb::cast<const EventListValue&>(source).template get<E>();
    }
    using Item = WrapperForT<E>;
    using T    = typename E::ttype;
    vec<shared<E>> handles;
    for (nb::handle item : nb::cast<nb::iterable>(source)) {
        if (!nb::isinstance<Item>(item)) {
            throw nb::type_error("Invalid item type for event list");
        }
        handles.push_back(nb::cast<const Item&>(item).template get<T>());
    }
    auto result = make_empty_pyvec<E>();
    if (!handles.empty()) { result->extend_shared(std::span<const shared<E>>(handles)); }
    return result;
}

template<TType T>
[[nodiscard]] inline shared<PyVec<Track<T>>> read_track_list_input(nb::handle source) {
    if (!source.is_valid() || source.is_none()) { return make_empty_pyvec<Track<T>>(); }
    if (nb::isinstance<TrackListValue>(source)) {
        return nb::cast<const TrackListValue&>(source).template get<T>();
    }
    vec<shared<Track<T>>> handles;
    for (nb::handle item : nb::cast<nb::iterable>(source)) {
        if (!nb::isinstance<TrackValue>(item)) {
            throw nb::type_error("Invalid item type for TrackList");
        }
        handles.push_back(nb::cast<const TrackValue&>(item).template get<T>());
    }
    auto result = make_empty_pyvec<Track<T>>();
    if (!handles.empty()) { result->extend_shared(std::span<const shared<Track<T>>>(handles)); }
    return result;
}

template<class Owner, class Member>
void bind_event_list_property(
    nb::class_<Owner>& cls, const char* name, Member member, const char* doc
) {
    cls.def_prop_rw(
        name,
        [member](const Owner& self) {
            return self.visit([&](const auto& ptr) { return wrap(EventListValue(member(*ptr))); });
        },
        [member](const Owner& self, nb::handle value) {
            self.visit([&](const auto& ptr) {
                auto& field = member(*ptr);
                using E     = ElementOf<decltype(field)>;
                field       = read_event_list_input<E>(value);
            });
        },
        doc
    );
}

}   // namespace symusic::py
