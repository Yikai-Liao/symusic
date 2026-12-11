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
        // Delegate floats to PyObject_Repr for Python's shortest round-tripping literal.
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
    std::string out = std::string("<Track ttype=") + unit_name<T>();
    out += " name=" + py_repr_str(track.name);
    out += " program=" + field_repr(track.program);
    out += " is_drum=" + field_repr(track.is_drum);
    if (track.channel.has_value()) { out += " channel=" + std::to_string(*track.channel); }
    return out + " notes=" + std::to_string(track.notes->size()) + '>';
}

template<TType T>
[[nodiscard]] inline std::string track_sequence_repr(const PyVec<Track<T>>& list) {
    return sequence_repr(list, [](const auto& track) { return track_repr(track); });
}

template<TType T>
[[nodiscard]] inline std::string score_repr(const Score<T>& score) {
    std::string out = std::string("<Score ttype=") + unit_name<T>();
    out += " tpq=" + std::to_string(score.tpq);
    out += " tracks=" + std::to_string(score.tracks->size());
    return out + " notes=" + std::to_string(score.note_count()) + '>';
}

}   // namespace symusic::py
