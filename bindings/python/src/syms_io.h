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

[[nodiscard]] inline nb::bytes encode_py_score_bytes(const ScoreValue& self) {
    namespace sf = symusic::detail::syms;
    return self.visit([](const auto& ptr) -> nb::bytes {
        using T         = UnitOf<decltype(ptr)>;
        const auto size = sf::encoded_size<sf::RootKind::Score, T>(*ptr);
        return make_pybytes_with(size, [&](const std::span<u8> dst) {
            sf::encode_into<sf::RootKind::Score, T>(*ptr, dst, ptr->tpq);
        });
    });
}

[[nodiscard]] inline ScoreValue decode_py_score_bytes(nb::handle data, nb::handle ttype) {
    namespace sf = symusic::detail::syms;
    return with_buffer_bytes(data, [&](const std::span<const u8> span) -> ScoreValue {
        if (ttype.is_none()) {
            return sf::decode_in_stored_unit<sf::RootKind::Score>(
                span, [](auto score) -> ScoreValue {
                    using T = typename decltype(score)::ttype;
                    return ScoreValue(
                        std::make_shared<Score<T>>(Score<T>::from_core(std::move(score)))
                    );
                }
            );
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

}   // namespace symusic::py
