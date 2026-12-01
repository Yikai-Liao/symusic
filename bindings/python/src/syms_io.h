#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>

#include <nanobind/nanobind.h>

#include "py_model.h"
#include "io/syms.h"
#include "unit_value.h"

namespace symusic::detail::syms {

template<typename E>
struct Traverse<py::PyVec<E>> {
    static void each(const py::PyVec<E>& items, auto&& fn) {
        if constexpr (pyvec::detail::PagedValues<E>::is_direct_array) {
            items.for_each_segment([&](std::span<const E> segment) {
                for (const auto& item : segment) { fn(item); }
            });
        } else {
            items.for_each(fn);
        }
    }
};

}   // namespace symusic::detail::syms

namespace symusic::py {

namespace nb = nanobind;

// Allocate a PyBytes object of exact `size` and fill it in place via `write_fn` (zero intermediate
// std::vector). Limited-API (`abi3`) compliant via PyBytes_FromStringAndSize + PyBytes_AsString.
template<typename WriteFn>
[[nodiscard]] inline nb::bytes make_pybytes_with(const std::size_t size, WriteFn&& write_fn) {
    if (size > static_cast<std::size_t>(std::numeric_limits<Py_ssize_t>::max())) [[unlikely]] {
        throw std::overflow_error("SYMS buffer exceeds Py_ssize_t");
    }
    PyObject* raw = PyBytes_FromStringAndSize(nullptr, static_cast<Py_ssize_t>(size));
    if (raw == nullptr) { nb::raise_python_error(); }
    nb::bytes out = nb::steal<nb::bytes>(raw);
    if (size > 0) {
        char* const buf = PyBytes_AsString(out.ptr());
        if (buf == nullptr) { nb::raise_python_error(); }
        write_fn(std::span<u8>(reinterpret_cast<u8*>(buf), size));
    }
    return out;
}

// Borrow read-only bytes from any Python buffer-protocol object and pass a span to `fn`.
template<typename Fn>
inline decltype(auto) with_buffer_bytes(nb::handle data, Fn&& fn) {
    if (nb::isinstance<nb::bytes>(data)) {
        auto        b = nb::cast<nb::bytes>(data);
        const auto* p = reinterpret_cast<const u8*>(b.c_str());
        return fn(std::span<const u8>(p, b.size()));
    }
    struct BufferGuard {
        Py_buffer view{};
        bool      active = false;
        ~BufferGuard() {
            if (active) { PyBuffer_Release(&view); }
        }
    } guard;
    if (PyObject_GetBuffer(data.ptr(), &guard.view, PyBUF_SIMPLE) != 0) {
        nb::raise_python_error();
    }
    guard.active  = true;
    const auto* p = static_cast<const u8*>(guard.view.buf);
    return fn(std::span<const u8>(p, static_cast<std::size_t>(guard.view.len)));
}

inline nb::handle pickle_bytes(nb::handle state) {
    if (nb::isinstance<nb::tuple>(state)) {
        throw std::invalid_argument("incompatible SYMS pickle state");
    }
    return state;
}

[[nodiscard]] inline nb::bytes encode_py_score_bytes(const ScoreValue& self) {
    namespace sf = symusic::detail::syms;
    return self.visit([](const auto& ptr) -> nb::bytes {
        using T           = UnitOf<decltype(ptr)>;
        const auto layout = sf::plan_score<T>(*ptr);
        return make_pybytes_with(layout.total_size, [&](const std::span<u8> dst) {
            sf::write_score<T>(*ptr, ptr->tpq, layout, dst);
        });
    });
}

[[nodiscard]] inline ScoreValue decode_py_score_bytes(nb::handle data, nb::handle ttype) {
    namespace sf = symusic::detail::syms;
    return with_buffer_bytes(data, [&](const std::span<const u8> span) -> ScoreValue {
        if (ttype.is_none()) {
            return sf::decode_score_in_stored_unit(span, [](auto score) -> ScoreValue {
                using T = typename decltype(score)::ttype;
                return ScoreValue(
                    std::make_shared<Score<T>>(Score<T>::from_core(std::move(score)))
                );
            });
        }
        return with_unit(ttype, [&](auto unit_tag) -> ScoreValue {
            using TargetT = decltype(unit_tag);
            return ScoreValue(
                std::make_shared<Score<TargetT>>(
                    Score<TargetT>::from_core(symusic::Score<TargetT>::from_bytes(span))
                )
            );
        });
    });
}

[[nodiscard]] inline nb::bytes encode_py_track_bytes(const TrackValue& self) {
    namespace sf = symusic::detail::syms;
    return self.visit([](const auto& ptr) -> nb::bytes {
        using T           = UnitOf<decltype(ptr)>;
        const auto layout = sf::plan_track<T>(*ptr);
        return make_pybytes_with(layout.total_size, [&](const std::span<u8> dst) {
            sf::write_track<T>(*ptr, layout, dst);
        });
    });
}

[[nodiscard]] inline TrackValue decode_py_track_bytes(nb::handle data) {
    namespace sf = symusic::detail::syms;
    return with_buffer_bytes(data, [&](const std::span<const u8> span) -> TrackValue {
        const auto hdr = sf::parse_header(span, sf::RootKind::Track);
        return sf::dispatch_wire_ttype(hdr, [&](auto unit_tag) -> TrackValue {
            using T = decltype(unit_tag);
            return TrackValue(
                std::make_shared<Track<T>>(Track<T>::from_core(
                    std::move(sf::decode_track_range_native<T>(span, hdr).front())
                ))
            );
        });
    });
}

[[nodiscard]] inline nb::bytes encode_py_track_list_bytes(const TrackListValue& self) {
    namespace sf = symusic::detail::syms;
    return self.visit([](const auto& ptr) -> nb::bytes {
        using T           = UnitOf<decltype(ptr)>;
        const auto layout = sf::plan_track_range<T>(*ptr);
        return make_pybytes_with(layout.total_size, [&](const std::span<u8> dst) {
            sf::write_track_range<T>(*ptr, sf::RootKind::TrackList, layout, dst);
        });
    });
}

[[nodiscard]] inline TrackListValue decode_py_track_list_bytes(nb::handle data) {
    namespace sf = symusic::detail::syms;
    return with_buffer_bytes(data, [&](const std::span<const u8> span) -> TrackListValue {
        const auto hdr = sf::parse_header(span, sf::RootKind::TrackList);
        return sf::dispatch_wire_ttype(hdr, [&](auto unit_tag) -> TrackListValue {
            using T                   = decltype(unit_tag);
            auto          core_tracks = sf::decode_track_range_native<T>(span, hdr);
            vec<Track<T>> out;
            out.reserve(core_tracks.size());
            for (auto& tr : core_tracks) { out.push_back(Track<T>::from_core(std::move(tr))); }
            return TrackListValue(make_pyvec_from_vec(std::move(out)));
        });
    });
}

[[nodiscard]] inline nb::bytes encode_py_event_list_bytes(const EventListValue& self) {
    namespace sf = symusic::detail::syms;
    return self.visit([](const auto& ptr) -> nb::bytes {
        using E = ElementOf<decltype(ptr)>;
        using T = typename E::ttype;
        if constexpr (std::same_as<E, TextEvent<T>>) {
            const auto layout = sf::plan_text_event_list<T>(*ptr);
            return make_pybytes_with(layout.total_size, [&](const std::span<u8> dst) {
                sf::write_text_event_list<T>(*ptr, layout, dst);
            });
        } else {
            const auto layout = sf::plan_numeric_event_list<E>(*ptr);
            return make_pybytes_with(layout.total_size, [&](const std::span<u8> dst) {
                sf::write_numeric_event_list<E>(*ptr, layout, dst);
            });
        }
    });
}

[[nodiscard]] inline EventListValue decode_py_event_list_bytes(nb::handle data) {
    namespace sf = symusic::detail::syms;
    return with_buffer_bytes(data, [&](const std::span<const u8> span) -> EventListValue {
        const auto hdr = sf::parse_header(span);
        return sf::dispatch_wire_ttype(hdr, [&](auto unit_tag) -> EventListValue {
            using T = decltype(unit_tag);
            if (hdr.root_kind == sf::RootKind::TextEventList) {
                return EventListValue(
                    make_pyvec_from_vec(sf::decode_text_event_list_native<T>(span))
                );
            }
            if (hdr.root_kind != sf::RootKind::NumericEventList) {
                throw std::invalid_argument("SYMS root_kind mismatch: expected EventList");
            }
            return sf::dispatch_numeric_event_list<T>(
                sf::inspect_numeric_list_kind(span), [&]<typename E>() {
                    return EventListValue(
                        make_pyvec_from_vec(sf::decode_numeric_event_list_native<E>(span))
                    );
                }
            );
        });
    });
}

}   // namespace symusic::py
