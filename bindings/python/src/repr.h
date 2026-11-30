#pragma once

#include <string>

#include "unit_value.h"

namespace symusic::py {

// Escaped, round-trippable Python repr helpers.
inline std::string py_repr_str(const std::string& text) {
    nb::str    py_s(text.data(), text.size());
    nb::object r = nb::steal<nb::object>(PyObject_Repr(py_s.ptr()));
    if (!r.is_valid()) { nb::raise_python_error(); }
    return nb::cast<std::string>(r);
}

template<typename U>
inline std::string py_repr_time(const U value) {
    if constexpr (std::floating_point<U>) {
        nb::object f = nb::steal<nb::object>(PyFloat_FromDouble(static_cast<double>(value)));
        if (!f.is_valid()) { nb::raise_python_error(); }
        nb::object r = nb::steal<nb::object>(PyObject_Repr(f.ptr()));
        if (!r.is_valid()) { nb::raise_python_error(); }
        return nb::cast<std::string>(r);
    } else {
        return std::to_string(value);
    }
}

template<TimeEvent E>
[[nodiscard]] inline std::string event_repr(const E& event) {
    using T = typename E::ttype;
    std::string out(detail::event_name<E>);
    out += "(time=";
    out += py_repr_time(event.time);
    if constexpr (std::same_as<E, Note<T>>) {
        out += ", duration=" + py_repr_time(event.duration);
        out += ", pitch=" + std::to_string(static_cast<int>(event.pitch));
        out += ", velocity=" + std::to_string(static_cast<int>(event.velocity));
    } else if constexpr (std::same_as<E, Pedal<T>>) {
        out += ", duration=" + py_repr_time(event.duration);
    } else if constexpr (std::same_as<E, ControlChange<T>>) {
        out += ", number=" + std::to_string(static_cast<unsigned>(event.number));
        out += ", value=" + std::to_string(static_cast<unsigned>(event.value));
    } else if constexpr (std::same_as<E, PitchBend<T>>) {
        out += ", value=" + std::to_string(event.value);
    } else if constexpr (std::same_as<E, TimeSignature<T>>) {
        out += ", numerator=" + std::to_string(static_cast<unsigned>(event.numerator));
        out += ", denominator=" + std::to_string(static_cast<unsigned>(event.denominator));
    } else if constexpr (std::same_as<E, KeySignature<T>>) {
        out += ", fifths=" + std::to_string(static_cast<int>(event.fifths));
        out += std::string(", minor=") + (event.minor ? "True" : "False");
    } else if constexpr (std::same_as<E, Tempo<T>>) {
        out += ", mspq=" + std::to_string(event.mspq);
    } else if constexpr (std::same_as<E, TextEvent<T>>) {
        out += ", text=" + py_repr_str(event.text);
    }
    out += ", ttype=";
    out += unit_name<T>();
    out += ")";
    return out;
}

template<TType T>
[[nodiscard]] inline std::string track_repr(const Track<T>& track) {
    std::string out = "Track(name=";
    out += py_repr_str(track.name);
    out += ", program=" + std::to_string(static_cast<unsigned>(track.program));
    out += std::string(", is_drum=") + (track.is_drum ? "True" : "False");
    out += ", notes=" + std::to_string(track.notes->size());
    out += ", controls=" + std::to_string(track.controls->size());
    out += ", pitch_bends=" + std::to_string(track.pitch_bends->size());
    out += ", lyrics=" + std::to_string(track.lyrics->size());
    out += ", ttype=";
    out += unit_name<T>();
    out += ")";
    return out;
}

template<TType T>
[[nodiscard]] inline std::string score_repr(const Score<T>& score) {
    std::string out = "Score(tpq=";
    out += std::to_string(score.tpq);
    out += ", ttype=";
    out += unit_name<T>();
    out += ", tracks=" + std::to_string(score.tracks->size());
    out += ", notes=" + std::to_string(score.note_count());
    out += ", tempos=" + std::to_string(score.tempos->size());
    out += ", time_signatures=" + std::to_string(score.time_signatures->size());
    out += ", key_signatures=" + std::to_string(score.key_signatures->size());
    out += ", markers=" + std::to_string(score.markers->size());
    out += ")";
    return out;
}

template<TimeEvent E>
[[nodiscard]] inline std::string event_list_repr(const PyVec<E>& list) {
    using T         = typename E::ttype;
    std::string out = "EventList(";
    out += detail::event_name<E>;
    out += ", [";
    constexpr std::size_t kPreview = 6;
    const std::size_t     n        = list.size();
    const std::size_t     shown    = n <= kPreview ? n : kPreview;
    for (std::size_t i = 0; i < shown; ++i) {
        if (i > 0) { out += ", "; }
        out += event_repr(list[i]);
    }
    if (n > kPreview) { out += ", ... (" + std::to_string(n) + " total)"; }
    out += "], ttype=";
    out += unit_name<T>();
    out += ")";
    return out;
}

template<TType T>
[[nodiscard]] inline std::string track_list_repr(const PyVec<Track<T>>& list) {
    std::string           out      = "TrackList([";
    constexpr std::size_t kPreview = 6;
    const std::size_t     n        = list.size();
    const std::size_t     shown    = n <= kPreview ? n : kPreview;
    for (std::size_t i = 0; i < shown; ++i) {
        if (i > 0) { out += ", "; }
        out += track_repr(list[i]);
    }
    if (n > kPreview) { out += ", ... (" + std::to_string(n) + " total)"; }
    out += "], ttype=";
    out += unit_name<T>();
    out += ")";
    return out;
}

}   // namespace symusic::py
