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

template<class Field>
[[nodiscard]] inline std::string field_repr(const Field& value) {
    if constexpr (std::same_as<Field, std::string>) {
        return py_repr_str(value);
    } else if constexpr (std::same_as<Field, bool>) {
        return value ? "True" : "False";
    } else {
        return py_repr_time(value);
    }
}

template<TimeEvent E>
[[nodiscard]] inline std::string event_repr(const E& event) {
    std::string out(symusic::detail::event_name<E>);
    out += '(';
    symusic::detail::for_event_field<E>([&](std::string_view name, auto member) {
        out += name;
        out += '=';
        out += field_repr(event.*member);
        out += ", ";
    });
    out += "ttype=";
    out += unit_name<typename E::ttype>();
    return out + ')';
}

inline std::string sequence_repr(const auto& range, auto format) {
    std::string out   = "[";
    bool        first = true;
    for (const auto& item : range) {
        if (!first) { out += ", "; }
        first = false;
        out += format(item);
    }
    return out + ']';
}

inline std::string event_sequence_repr(const auto& list) {
    return sequence_repr(list, [](const auto& event) { return event_repr(event); });
}

template<TType T>
[[nodiscard]] inline std::string track_repr(const Track<T>& track) {
    std::string out = "Track(name=" + py_repr_str(track.name);
    out += ", program=" + field_repr(track.program);
    out += ", is_drum=" + field_repr(track.is_drum);
    out += ", notes=" + event_sequence_repr(std::as_const(*track.notes));
    out += ", controls=" + event_sequence_repr(std::as_const(*track.controls));
    out += ", pitch_bends=" + event_sequence_repr(std::as_const(*track.pitch_bends));
    out += ", lyrics=" + event_sequence_repr(std::as_const(*track.lyrics));
    out += ", ttype=";
    out += unit_name<T>();
    return out + ')';
}

template<TType T>
[[nodiscard]] inline std::string track_sequence_repr(const PyVec<Track<T>>& list) {
    return sequence_repr(list, [](const auto& track) { return track_repr(track); });
}

template<TType T>
[[nodiscard]] inline std::string score_repr(const Score<T>& score) {
    std::string out = "Score(tpq=" + std::to_string(score.tpq) + ", ttype=" + unit_name<T>();
    out += ", tracks=" + track_sequence_repr(std::as_const(*score.tracks));
    out += ", tempos=" + event_sequence_repr(std::as_const(*score.tempos));
    out += ", time_signatures=" + event_sequence_repr(std::as_const(*score.time_signatures));
    out += ", key_signatures=" + event_sequence_repr(std::as_const(*score.key_signatures));
    out += ", markers=" + event_sequence_repr(std::as_const(*score.markers));
    return out + ')';
}

template<TimeEvent E>
[[nodiscard]] inline std::string event_list_repr(const PyVec<E>& list) {
    return "EventList(" + std::string(symusic::detail::event_name<E>) + ", "
           + event_sequence_repr(list) + ", ttype=" + unit_name<typename E::ttype>() + ')';
}

template<TType T>
[[nodiscard]] inline std::string track_list_repr(const PyVec<Track<T>>& list) {
    return "TrackList(" + track_sequence_repr(list) + ", ttype=" + unit_name<T>() + ')';
}

}   // namespace symusic::py
