#pragma once

#include <cstdint>
#include <utility>

#include "unit_value.h"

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

template<TimeEvent E>
[[nodiscard]] inline shared<E> deepcopy_event_handle(const shared<E>& src, nb::dict& memo) {
    const nb::tuple key = memo_key("__symusic_ev", src.get());
    if (memo.contains(key)) {
        const auto& cached = nb::cast<const WrapperForT<E>&>(memo[key]);
        return cached.template get<typename E::ttype>();
    }
    // Use an independent control block on the promoted-graph slow path so try_flatten()
    // can prove uniqueness without unrelated TLS PinPage neighbors blocking compaction.
    shared<E>  copied  = std::make_shared<E>(*src);
    nb::object wrapped = nb::cast(WrapperForT<E>(copied));
    memo[key]          = wrapped;
    return copied;
}

template<template<class> class Event>
[[nodiscard]] inline nb::object deepcopy_event_obj(
    nb::handle py_self, const UnitValue<Event>& self, nb::handle memo_in
) {
    nb::dict memo = ensure_memo(memo_in);
    return self.visit([&](const auto& ptr) -> nb::object {
        using E             = typename std::remove_cvref_t<decltype(ptr)>::element_type;
        const nb::tuple key = memo_key("__symusic_ev", ptr.get());
        if (memo.contains(key)) { return nb::borrow(memo[key]); }
        shared<E>  copied  = std::make_shared<E>(*ptr);
        nb::object wrapped = nb::cast(UnitValue<Event>(copied));
        memo[key]          = wrapped;
        memo[nb::int_(reinterpret_cast<std::uintptr_t>(py_self.ptr()))] = wrapped;
        return wrapped;
    });
}

template<TimeEvent E>
[[nodiscard]] inline shared<PyVec<E>> deepcopy_event_vec_handle(
    const shared<PyVec<E>>& src, nb::dict& memo
) {
    const nb::tuple key = memo_key("__symusic_el", src.get());
    if (memo.contains(key)) {
        const auto& cached = nb::cast<const EventListValue&>(memo[key]);
        return cached.template get<E>();
    }

    // If the source list is flat (or can be flattened because no external handles exist and no
    // internal duplicates exist), no element address can appear in `memo`, so a direct flat copy
    // is both O(N) and stays flat.
    if (src->try_flatten()) {
        auto       copied  = std::make_shared<PyVec<E>>(*src);
        nb::object wrapped = nb::cast(EventListValue(copied));
        memo[key]          = wrapped;
        return copied;
    }

    // Promoted with at least one shared/external handle: copy via handles and deduplicate in memo.
    auto copied = make_empty_pyvec<E>();
    copied->reserve(src->size());
    nb::object wrapped = nb::cast(EventListValue(copied));
    memo[key]          = wrapped;

    vec<shared<E>> out_handles;
    out_handles.reserve(src->size());
    for (shared<E> h : src->handles()) { out_handles.push_back(deepcopy_event_handle<E>(h, memo)); }
    copied->extend_shared(std::span<const shared<E>>(out_handles));
    return copied;
}

[[nodiscard]] inline nb::object deepcopy_event_list_obj(
    nb::handle py_self, const EventListValue& self, nb::handle memo_in
) {
    nb::dict memo = ensure_memo(memo_in);
    return self.visit([&](const auto& ptr) -> nb::object {
        using E             = ElementOf<decltype(ptr)>;
        const nb::tuple key = memo_key("__symusic_el", ptr.get());
        if (memo.contains(key)) { return nb::borrow(memo[key]); }
        auto       copied  = deepcopy_event_vec_handle<E>(ptr, memo);
        nb::object wrapped = nb::borrow(memo[key]);
        memo[nb::int_(reinterpret_cast<std::uintptr_t>(py_self.ptr()))] = wrapped;
        return wrapped;
    });
}

template<TType T>
[[nodiscard]] inline shared<Track<T>> deepcopy_track_handle(
    const shared<Track<T>>& src, nb::dict& memo
) {
    const nb::tuple key = memo_key("__symusic_tr", src.get());
    if (memo.contains(key)) {
        const auto& cached = nb::cast<const TrackValue&>(memo[key]);
        return cached.template get<T>();
    }
    auto copied
        = std::make_shared<Track<T>>(src->name, static_cast<i64>(src->program), src->is_drum);
    nb::object wrapped = nb::cast(TrackValue(copied));
    memo[key]          = wrapped;

    copied->notes       = deepcopy_event_vec_handle<Note<T>>(src->notes, memo);
    copied->controls    = deepcopy_event_vec_handle<ControlChange<T>>(src->controls, memo);
    copied->pitch_bends = deepcopy_event_vec_handle<PitchBend<T>>(src->pitch_bends, memo);
    copied->lyrics      = deepcopy_event_vec_handle<TextEvent<T>>(src->lyrics, memo);
    return copied;
}

[[nodiscard]] inline nb::object deepcopy_track_obj(
    nb::handle py_self, const TrackValue& self, nb::handle memo_in
) {
    nb::dict memo = ensure_memo(memo_in);
    return self.visit([&](const auto& ptr) -> nb::object {
        using T             = UnitOf<decltype(ptr)>;
        const nb::tuple key = memo_key("__symusic_tr", ptr.get());
        if (memo.contains(key)) { return nb::borrow(memo[key]); }
        static_cast<void>(deepcopy_track_handle<T>(ptr, memo));
        nb::object wrapped                                              = nb::borrow(memo[key]);
        memo[nb::int_(reinterpret_cast<std::uintptr_t>(py_self.ptr()))] = wrapped;
        return wrapped;
    });
}

template<TType T>
[[nodiscard]] inline shared<PyVec<Track<T>>> deepcopy_track_vec_handle(
    const shared<PyVec<Track<T>>>& src, nb::dict& memo
) {
    const nb::tuple key = memo_key("__symusic_tl", src.get());
    if (memo.contains(key)) {
        const auto& cached = nb::cast<const TrackListValue&>(memo[key]);
        return cached.template get<T>();
    }

    auto       copied  = make_empty_pyvec<Track<T>>();
    nb::object wrapped = nb::cast(TrackListValue(copied));
    memo[key]          = wrapped;

    // Even if `tracks` itself is flat, two tracks inside it could still share an EventList.
    // Copying each track via `memo` preserves any shared EventLists, and afterwards a flat
    // TrackList with no aliased tracks stays flat!
    if (src->try_flatten()) {
        vec<Track<T>> out_tracks;
        out_tracks.reserve(src->size());
        for (const Track<T>& t : *src) {
            Track<T> copy_t(t.name, static_cast<i64>(t.program), t.is_drum);
            copy_t.notes       = deepcopy_event_vec_handle<Note<T>>(t.notes, memo);
            copy_t.controls    = deepcopy_event_vec_handle<ControlChange<T>>(t.controls, memo);
            copy_t.pitch_bends = deepcopy_event_vec_handle<PitchBend<T>>(t.pitch_bends, memo);
            copy_t.lyrics      = deepcopy_event_vec_handle<TextEvent<T>>(t.lyrics, memo);
            out_tracks.push_back(std::move(copy_t));
        }
        *copied = PyVec<Track<T>>(std::move(out_tracks));
        return copied;
    }

    vec<shared<Track<T>>> out_handles;
    out_handles.reserve(src->size());
    for (shared<Track<T>> h : src->handles()) {
        out_handles.push_back(deepcopy_track_handle<T>(h, memo));
    }
    copied->extend_shared(std::span<const shared<Track<T>>>(out_handles));
    return copied;
}

[[nodiscard]] inline nb::object deepcopy_track_list_obj(
    nb::handle py_self, const TrackListValue& self, nb::handle memo_in
) {
    nb::dict memo = ensure_memo(memo_in);
    return self.visit([&](const auto& ptr) -> nb::object {
        using T             = UnitOf<decltype(ptr)>;
        const nb::tuple key = memo_key("__symusic_tl", ptr.get());
        if (memo.contains(key)) { return nb::borrow(memo[key]); }
        static_cast<void>(deepcopy_track_vec_handle<T>(ptr, memo));
        nb::object wrapped                                              = nb::borrow(memo[key]);
        memo[nb::int_(reinterpret_cast<std::uintptr_t>(py_self.ptr()))] = wrapped;
        return wrapped;
    });
}

template<TType T>
[[nodiscard]] inline shared<Score<T>> deepcopy_score_handle(
    const shared<Score<T>>& src, nb::dict& memo
) {
    const nb::tuple key = memo_key("__symusic_sc", src.get());
    if (memo.contains(key)) {
        const auto& cached = nb::cast<const ScoreValue&>(memo[key]);
        return cached.template get<T>();
    }
    auto       copied  = std::make_shared<Score<T>>(static_cast<i64>(src->tpq));
    nb::object wrapped = nb::cast(ScoreValue(copied));
    memo[key]          = wrapped;

    copied->tracks = deepcopy_track_vec_handle<T>(src->tracks, memo);
    copied->time_signatures
        = deepcopy_event_vec_handle<TimeSignature<T>>(src->time_signatures, memo);
    copied->key_signatures = deepcopy_event_vec_handle<KeySignature<T>>(src->key_signatures, memo);
    copied->tempos         = deepcopy_event_vec_handle<Tempo<T>>(src->tempos, memo);
    copied->markers        = deepcopy_event_vec_handle<TextEvent<T>>(src->markers, memo);
    return copied;
}

[[nodiscard]] inline nb::object deepcopy_score_obj(
    nb::handle py_self, const ScoreValue& self, nb::handle memo_in
) {
    nb::dict memo = ensure_memo(memo_in);
    return self.visit([&](const auto& ptr) -> nb::object {
        using T             = UnitOf<decltype(ptr)>;
        const nb::tuple key = memo_key("__symusic_sc", ptr.get());
        if (memo.contains(key)) { return nb::borrow(memo[key]); }
        static_cast<void>(deepcopy_score_handle<T>(ptr, memo));
        nb::object wrapped                                              = nb::borrow(memo[key]);
        memo[nb::int_(reinterpret_cast<std::uintptr_t>(py_self.ptr()))] = wrapped;
        return wrapped;
    });
}

// Standalone `.copy()` for Track and Score: deep and alias-preserving, then drops temporary memo
// handles and flattens any unshared lists so fresh copies start flat when no internal aliasing
// exists.
[[nodiscard]] inline TrackValue deep_copy_track(const TrackValue& self) {
    return self.visit([](const auto& ptr) {
        using T = UnitOf<decltype(ptr)>;
        shared<Track<T>> copied;
        {
            nb::dict memo;
            copied = deepcopy_track_handle<T>(ptr, memo);
        }
        copied->try_flatten();
        return TrackValue(std::move(copied));
    });
}

[[nodiscard]] inline ScoreValue deep_copy_score(const ScoreValue& self) {
    return self.visit([](const auto& ptr) {
        using T = UnitOf<decltype(ptr)>;
        shared<Score<T>> copied;
        {
            nb::dict memo;
            copied = deepcopy_score_handle<T>(ptr, memo);
        }
        copied->try_flatten();
        return ScoreValue(std::move(copied));
    });
}

}   // namespace symusic::py
