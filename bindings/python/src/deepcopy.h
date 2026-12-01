#pragma once

#include <cstdint>
#include <utility>

#include "unit_value.h"
#include "wrapper_cache.h"

namespace symusic::py {

// Alias-preserving deep copy using Python's `memo` dict.
// Keys are `(tag_str, uintptr_t(cpp_ptr))` tuples so they never collide with Python `id(obj)` ints
// in `copy.deepcopy`'s memo dict, while keeping `[score, score.tracks[0]]`, `[n, n]`, and shared
// EventLists linked across the copied graph.
// Lists stay flat unless an element is actually shared within the copied graph or referenced via
// `memo`.

inline nb::dict ensure_memo(nb::handle memo) {
    if (memo.is_valid() && !memo.is_none()) {
        if (!nb::isinstance<nb::dict>(memo)) {
            throw nb::type_error("memo must be a dict or None");
        }
        return nb::borrow<nb::dict>(memo);
    }
    return nb::dict();
}

inline nb::tuple memo_key(const char* tag, const void* ptr) {
    return nb::make_tuple(
        nb::str(tag), static_cast<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(ptr))
    );
}

template<class Value>
nb::object deepcopy_obj(
    nb::handle py_self, const Value& self, nb::handle memo_in, const char* tag, auto copy_handle
) {
    nb::dict memo = ensure_memo(memo_in);
    return self.visit([&](const auto& ptr) {
        const auto key = memo_key(tag, ptr.get());
        if (!memo.contains(key)) { static_cast<void>(copy_handle(ptr, memo)); }
        nb::object result                                               = nb::borrow(memo[key]);
        memo[nb::int_(reinterpret_cast<std::uintptr_t>(py_self.ptr()))] = result;
        return result;
    });
}

template<class Wrapper, class E>
shared<E> deepcopy_memoized(
    const shared<E>& src, nb::dict& memo, const char* tag, auto get, auto copy
) {
    const auto key = memo_key(tag, src.get());
    if (memo.contains(key)) { return get(nb::cast<const Wrapper&>(memo[key])); }
    auto result = copy();
    memo[key]   = wrap(Wrapper(result));
    return result;
}

template<TimeEvent E>
[[nodiscard]] inline shared<E> deepcopy_event_handle(const shared<E>& src, nb::dict& memo) {
    return deepcopy_memoized<WrapperForT<E>>(
        src,
        memo,
        "__symusic_ev",
        [](const auto& value) { return value.template get<typename E::ttype>(); },
        [&] { return std::make_shared<E>(*src); }
    );
}

template<template<class> class Event>
[[nodiscard]] inline nb::object deepcopy_event_obj(
    nb::handle py_self, const UnitValue<Event>& self, nb::handle memo_in
) {
    return deepcopy_obj(
        py_self, self, memo_in, "__symusic_ev", [](const auto& ptr, nb::dict& memo) {
            return deepcopy_event_handle(ptr, memo);
        }
    );
}

template<TimeEvent E>
[[nodiscard]] inline shared<PyVec<E>> deepcopy_event_vec_handle(
    const shared<PyVec<E>>& src, nb::dict& memo
) {
    return deepcopy_memoized<EventListValue>(
        src,
        memo,
        "__symusic_el",
        [](const auto& value) { return value.template get<E>(); },
        [&] {
            if (src->try_flatten()) { return std::make_shared<PyVec<E>>(*src); }
            auto           copied = make_empty_pyvec<E>();
            vec<shared<E>> handles;
            handles.reserve(src->size());
            for (auto handle : src->handles()) {
                handles.push_back(deepcopy_event_handle(handle, memo));
            }
            copied->extend_shared(handles);
            return copied;
        }
    );
}

[[nodiscard]] inline nb::object deepcopy_event_list_obj(
    nb::handle py_self, const EventListValue& self, nb::handle memo_in
) {
    return deepcopy_obj(
        py_self, self, memo_in, "__symusic_el", [](const auto& ptr, nb::dict& memo) {
            return deepcopy_event_vec_handle(ptr, memo);
        }
    );
}

template<TType T>
Track<T> deepcopy_track(const Track<T>& src, nb::dict& memo) {
    return Track<T>(
        src.name,
        src.program,
        src.is_drum,
        deepcopy_event_vec_handle(src.notes, memo),
        deepcopy_event_vec_handle(src.controls, memo),
        deepcopy_event_vec_handle(src.pitch_bends, memo),
        deepcopy_event_vec_handle(src.lyrics, memo)
    );
}

template<TType T>
[[nodiscard]] inline shared<Track<T>> deepcopy_track_handle(
    const shared<Track<T>>& src, nb::dict& memo
) {
    return deepcopy_memoized<TrackValue>(
        src,
        memo,
        "__symusic_tr",
        [](const auto& value) { return value.template get<T>(); },
        [&] { return std::make_shared<Track<T>>(deepcopy_track(*src, memo)); }
    );
}

[[nodiscard]] inline nb::object deepcopy_track_obj(
    nb::handle py_self, const TrackValue& self, nb::handle memo_in
) {
    return deepcopy_obj(
        py_self, self, memo_in, "__symusic_tr", [](const auto& ptr, nb::dict& memo) {
            return deepcopy_track_handle(ptr, memo);
        }
    );
}

template<TType T>
[[nodiscard]] inline shared<PyVec<Track<T>>> deepcopy_track_vec_handle(
    const shared<PyVec<Track<T>>>& src, nb::dict& memo
) {
    return deepcopy_memoized<TrackListValue>(
        src,
        memo,
        "__symusic_tl",
        [](const auto& value) { return value.template get<T>(); },
        [&] {
            // Flat tracks can still share their lists with one another.
            if (src->try_flatten()) {
                vec<Track<T>> tracks;
                tracks.reserve(src->size());
                for (const auto& track : std::as_const(*src)) {
                    tracks.push_back(deepcopy_track(track, memo));
                }
                return make_pyvec_from_vec(std::move(tracks));
            }
            vec<shared<Track<T>>> handles;
            handles.reserve(src->size());
            for (auto handle : src->handles()) {
                handles.push_back(deepcopy_track_handle(handle, memo));
            }
            auto copied = make_empty_pyvec<Track<T>>();
            copied->extend_shared(handles);
            return copied;
        }
    );
}

[[nodiscard]] inline nb::object deepcopy_track_list_obj(
    nb::handle py_self, const TrackListValue& self, nb::handle memo_in
) {
    return deepcopy_obj(
        py_self, self, memo_in, "__symusic_tl", [](const auto& ptr, nb::dict& memo) {
            return deepcopy_track_vec_handle(ptr, memo);
        }
    );
}

template<TType T>
[[nodiscard]] inline shared<Score<T>> deepcopy_score_handle(
    const shared<Score<T>>& src, nb::dict& memo
) {
    return deepcopy_memoized<ScoreValue>(
        src,
        memo,
        "__symusic_sc",
        [](const auto& value) { return value.template get<T>(); },
        [&] {
            auto copied             = std::make_shared<Score<T>>(src->tpq);
            copied->tracks          = deepcopy_track_vec_handle(src->tracks, memo);
            copied->time_signatures = deepcopy_event_vec_handle(src->time_signatures, memo);
            copied->key_signatures  = deepcopy_event_vec_handle(src->key_signatures, memo);
            copied->tempos          = deepcopy_event_vec_handle(src->tempos, memo);
            copied->markers         = deepcopy_event_vec_handle(src->markers, memo);
            return copied;
        }
    );
}

[[nodiscard]] inline nb::object deepcopy_score_obj(
    nb::handle py_self, const ScoreValue& self, nb::handle memo_in
) {
    return deepcopy_obj(
        py_self, self, memo_in, "__symusic_sc", [](const auto& ptr, nb::dict& memo) {
            return deepcopy_score_handle(ptr, memo);
        }
    );
}

template<class Value>
Value deep_copy_model(const Value& self, auto copy_handle) {
    return self.visit([&](const auto& ptr) {
        auto copied = [&] {
            nb::dict memo;
            return copy_handle(ptr, memo);
        }();
        copied->try_flatten();
        return Value(std::move(copied));
    });
}

[[nodiscard]] inline TrackValue deep_copy_track(const TrackValue& self) {
    return deep_copy_model(self, [](const auto& ptr, nb::dict& memo) {
        return deepcopy_track_handle(ptr, memo);
    });
}

[[nodiscard]] inline ScoreValue deep_copy_score(const ScoreValue& self) {
    return deep_copy_model(self, [](const auto& ptr, nb::dict& memo) {
        return deepcopy_score_handle(ptr, memo);
    });
}

}   // namespace symusic::py
