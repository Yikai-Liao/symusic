#pragma once

#include <span>

#include "py_model.h"

namespace symusic::py {

inline constexpr u32 SYMZ_SCHEMA_VERSION = 2U;

// Private SYMZ v2 binary pickle codec (bindings/python/ only; never exposed in C++ core).
// Serializes events, event lists, Track, TrackList, and Score field-by-field after an 8-byte
// "SYMZ" + v2 header, with full validation on load (rejecting version mismatches, NaN/Inf, and
// out-of-range fields with std::invalid_argument -> Python ValueError).

template<TimeEvent E>
[[nodiscard]] vec<u8> dump_zpp_event(const E& event);

template<TimeEvent E>
[[nodiscard]] E load_zpp_event(std::span<const u8> bytes);

template<TimeEvent E>
[[nodiscard]] vec<u8> dump_zpp_event_vec(PyVec<E>& events);

template<TimeEvent E>
[[nodiscard]] PyVec<E> load_zpp_event_vec(std::span<const u8> bytes);

template<TType T>
[[nodiscard]] vec<u8> dump_zpp_track(const Track<T>& track);

template<TType T>
[[nodiscard]] Track<T> load_zpp_track(std::span<const u8> bytes);

template<TType T>
[[nodiscard]] vec<u8> dump_zpp_track_vec(PyVec<Track<T>>& tracks);

template<TType T>
[[nodiscard]] PyVec<Track<T>> load_zpp_track_vec(std::span<const u8> bytes);

template<TType T>
[[nodiscard]] vec<u8> dump_zpp_score(const Score<T>& score);

template<TType T>
[[nodiscard]] Score<T> load_zpp_score(std::span<const u8> bytes);

}   // namespace symusic::py
