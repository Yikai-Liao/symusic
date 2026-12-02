#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include <nanobind/ndarray.h>

#include "symusic/detail/event_fields.h"
#include "symusic/soa.h"
#include "unit_value.h"

namespace symusic::py {

// Converts a numeric EventList to a dict of fresh 1-D NumPy arrays named after
// detail::event_fields. Calls try_flatten() first so unshared promoted lists take the contiguous
// fast path.
[[nodiscard]] inline nb::dict event_list_to_numpy(const EventListValue& self) {
    return self.visit([](const auto& ptr) -> nb::dict {
        using E = ElementOf<decltype(ptr)>;
        if constexpr (!ColumnEvent<E>) {
            throw nb::type_error("TextEvent lists do not support to_numpy()");
        } else {
            static_cast<void>(ptr->try_flatten());
            auto     cols = symusic::detail::extract_event_columns<E>(std::as_const(*ptr));
            nb::dict out;
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (
                    [&]() {
                        const auto name = std::get<I>(symusic::detail::event_fields<E>).first;
                        nb::str    key(name.data(), name.size());
                        auto       array = nb::cast(to_numpy_array(std::move(std::get<I>(cols))));
                        if constexpr (std::same_as<symusic::detail::EventField<E, I>, bool>) {
                            // extract_event_columns stores bools as u8 (0/1) to avoid vector<bool>
                            // bit-packing; reinterpret zero-copy as np.bool_.
                            auto np  = nb::module_::import_("numpy");
                            out[key] = array.attr("view")(np.attr("bool_"));
                        } else {
                            out[key] = std::move(array);
                        }
                    }(),
                    ...);
            }(std::make_index_sequence<symusic::detail::event_field_count<E>>{});
            return out;
        }
    });
}

namespace detail {

// Normalize any 1-D ArrayLike into a NumPy ndarray and validate dimensionality.
inline nb::object as_1d_ndarray(nb::handle input, const std::string_view col_name) {
    nb::object np = nb::module_::import_("numpy");
    // Keep scalar types in Python sequences until the field validator sees them.
    nb::object arr  = nb::isinstance(input, np.attr("ndarray")) ?
                          nb::borrow(input) :
                          np.attr("asarray")(input, "dtype"_a = np.attr("object_"));
    const auto ndim = nb::cast<i64>(arr.attr("ndim"));
    if (ndim != 1) {
        throw std::invalid_argument(
            "from_numpy column '" + std::string(col_name) + "' must be 1-D, got "
            + std::to_string(ndim) + "-D"
        );
    }
    return arr;
}

template<class T>
auto contiguous_column(nb::handle np, nb::handle arr, const char* dtype) {
    auto contiguous = np.attr("ascontiguousarray")(arr, "dtype"_a = np.attr(dtype));
    return nb::cast<nb::ndarray<const T, nb::ndim<1>, nb::c_contig>>(contiguous);
}

inline vec<u8> normalize_bool_column(const bool* data, std::size_t size) {
    vec<u8> out;
    out.reserve(size);
    for (std::size_t i = 0; i < size; ++i) {
        // NumPy bool buffers can hold bytes other than 0 and 1, which a C++ bool cannot.
        u8 byte;
        std::memcpy(&byte, data + i, 1);
        out.push_back(byte != 0);
    }
    return out;
}

// Extract and validate a single column into vec<ColumnValue<E, I>> per semantics.md#numeric-input.
// Handles contiguous, strided, and non-native dtypes cleanly without silent narrowing.
template<ColumnEvent E, std::size_t I>
[[nodiscard]] inline vec<symusic::detail::ColumnValue<E, I>> extract_validated_column(
    nb::handle raw_input, nb::handle arr_obj, const std::string_view col_name
) {
    using Field                  = symusic::detail::EventField<E, I>;
    using ColVal                 = symusic::detail::ColumnValue<E, I>;
    const auto        dtype_kind = nb::cast<std::string>(arr_obj.attr("dtype").attr("kind"));
    const char        kind       = dtype_kind.empty() ? '?' : dtype_kind[0];
    const std::size_t n          = nb::cast<std::size_t>(arr_obj.attr("shape")[0]);
    nb::object        np         = nb::module_::import_("numpy");

    // Plain empty Python sequences (e.g. `[]`) carry no numeric dtype (normalized to object),
    // so accept them for any column while still rejecting typed wrong-dtype empty ndarrays.
    if (n == 0 && !nb::isinstance(raw_input, np.attr("ndarray"))) { return {}; }

    vec<ColVal> out;
    out.reserve(n);

    if constexpr (std::same_as<Field, bool>) {
        // Strictly bool column (e.g. KeySignature.minor); strided inputs normalize below.
        if (kind == 'b') {
            const auto view = contiguous_column<bool>(np, arr_obj, "bool_");
            return normalize_bool_column(view.data(), n);
        }
        if (kind == 'O') {
            auto              numpy_bool = np.attr("bool_");
            const std::string name(col_name);
            for (nb::handle item : arr_obj) {
                const bool value = nb::isinstance(item, numpy_bool) ?
                                       nb::cast<bool>(item.attr("item")()) :
                                       read_bool(item, name.c_str());
                out.push_back(value ? u8{1} : u8{0});
            }
            return out;
        }
        throw nb::type_error(
            ("from_numpy column '" + std::string(col_name) + "' must have bool dtype").c_str()
        );
    } else if constexpr (std::integral<Field>) {
        // Tick time/duration or musical integer: reject bool ('b'), float ('f'), and complex ('c').
        if (kind == 'b' || kind == 'f' || kind == 'c') {
            throw nb::type_error(("from_numpy column '" + std::string(col_name)
                                  + "' must have integer dtype, not bool or float")
                                     .c_str());
        }
        constexpr bool is_time_col = (I == 0) || (HasDuration<E> && I == 1);
        if (kind == 'i') {
            const auto view = contiguous_column<i64>(np, arr_obj, "int64");
            const i64* data = view.data();
            for (std::size_t r = 0; r < n; ++r) {
                out.push_back(
                    static_cast<ColVal>(symusic::detail::checked_event_field<E, I>(data[r]))
                );
            }
            return out;
        }
        if (kind == 'u') {
            const auto view = contiguous_column<u64>(np, arr_obj, "uint64");
            const u64* data = view.data();
            for (std::size_t r = 0; r < n; ++r) {
                if (data[r] > static_cast<u64>(std::numeric_limits<i64>::max())) {
                    if (is_time_col) {
                        throw std::overflow_error(
                            std::string(col_name) + " must fit in 32-bit Tick range"
                        );
                    }
                    throw std::invalid_argument(std::string(col_name) + " is out of range");
                }
                out.push_back(
                    static_cast<ColVal>(
                        symusic::detail::checked_event_field<E, I>(static_cast<i64>(data[r]))
                    )
                );
            }
            return out;
        }
        if (kind == 'O') {
            const auto        numpy_bool = np.attr("bool_");
            const std::string name_str(col_name);
            for (nb::handle item : arr_obj) {
                if (nb::isinstance(item, numpy_bool)) {
                    throw nb::type_error("Expected integer, got bool");
                }
                if constexpr (std::same_as<typename E::ttype, Tick> && is_time_col) {
                    if (I == 0) {
                        out.push_back(static_cast<ColVal>(read_time<Tick>(item, name_str.c_str())));
                        continue;
                    }
                    if constexpr (HasDuration<E>) {
                        if (I == 1) {
                            out.push_back(static_cast<ColVal>(read_duration<Tick>(item)));
                            continue;
                        }
                    }
                }
                const i64 v = read_integer(item, name_str.c_str());
                out.push_back(static_cast<ColVal>(symusic::detail::checked_event_field<E, I>(v)));
            }
            return out;
        }
        throw nb::type_error(
            ("from_numpy column '" + std::string(col_name) + "' must have integer dtype").c_str()
        );
    } else {
        // Floating-point Quarter/Second time or duration: accept 'f', 'i', 'u'; reject 'b' and 'c'.
        if (kind == 'b' || kind == 'c') {
            throw nb::type_error(("from_numpy column '" + std::string(col_name)
                                  + "' must have numeric dtype, not bool")
                                     .c_str());
        }
        if (kind == 'f' || kind == 'i' || kind == 'u') {
            const auto view = contiguous_column<f64>(np, arr_obj, "float64");
            const f64* data = view.data();
            for (std::size_t r = 0; r < n; ++r) {
                out.push_back(
                    static_cast<ColVal>(symusic::detail::checked_event_field<E, I>(data[r]))
                );
            }
            return out;
        }
        if (kind == 'O') {
            const auto        numpy_bool = np.attr("bool_");
            const std::string name_str(col_name);
            for (nb::handle item : arr_obj) {
                if (nb::isinstance(item, numpy_bool)) {
                    throw nb::type_error("Expected number, got bool");
                }
                const f64 v = read_f64(item, name_str.c_str());
                out.push_back(static_cast<ColVal>(symusic::detail::checked_event_field<E, I>(v)));
            }
            return out;
        }
        throw nb::type_error(
            ("from_numpy column '" + std::string(col_name) + "' must have numeric dtype").c_str()
        );
    }
}

template<ColumnEvent E, std::size_t I>
[[nodiscard]] inline bool try_native_contiguous_view(
    nb::handle arr,
    nb::handle ndarray_type,
    nb::ndarray<
        const symusic::detail::EventField<E, I>,
        nb::ndim<1>,
        nb::c_contig,
        nb::device::cpu>& out
) {
    using Field = symusic::detail::EventField<E, I>;
    if (!arr.type().is(ndarray_type)) { return false; }

    constexpr const char* KIND = [] {
        if constexpr (std::same_as<Field, bool>) { return "b"; }
        if constexpr (std::floating_point<Field>) { return "f"; }
        if constexpr (std::signed_integral<Field>) { return "i"; }
        return "u";
    }();
    const nb::object dtype = arr.attr("dtype");
    const nb::object flags = arr.attr("flags");
    if (nb::cast<std::string>(dtype.attr("kind")) != KIND
        || nb::cast<std::size_t>(dtype.attr("itemsize")) != sizeof(Field)
        || !nb::cast<bool>(dtype.attr("isnative")) || !nb::cast<bool>(flags.attr("c_contiguous"))
        || !nb::cast<bool>(flags.attr("aligned"))) {
        return false;
    }

    return nb::try_cast(arr, out, false);
}

template<ColumnEvent E>
[[nodiscard]] inline EventListValue build_event_list_from_numpy(const nb::kwargs& columns) {
    constexpr std::size_t FIELDS = symusic::detail::event_field_count<E>;

    // Validate exact set of required column keyword arguments (no missing, no extra).
    std::array<nb::object, FIELDS> raw_inputs;
    std::array<nb::object, FIELDS> arrays;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (
            [&]() {
                const std::string_view name = std::get<I>(symusic::detail::event_fields<E>).first;
                nb::str                key(name.data(), name.size());
                if (!columns.contains(key)) {
                    throw nb::type_error(
                        ("EventList.from_numpy(" + std::string(symusic::detail::event_name<E>)
                         + ") missing required keyword argument '" + std::string(name) + "'")
                            .c_str()
                    );
                }
                raw_inputs[I] = nb::borrow(columns[key]);
                arrays[I]     = as_1d_ndarray(raw_inputs[I], name);
            }(),
            ...);
    }(std::make_index_sequence<FIELDS>{});

    if (columns.size() != FIELDS) {
        throw nb::type_error(("EventList.from_numpy(" + std::string(symusic::detail::event_name<E>)
                              + ") received unexpected keyword argument(s)")
                                 .c_str());
    }

    // Validate equal length across all columns before extracting/validating rows.
    const std::size_t count = nb::cast<std::size_t>(arrays[0].attr("shape")[0]);
    for (std::size_t i = 1; i < FIELDS; ++i) {
        if (nb::cast<std::size_t>(arrays[i].attr("shape")[0]) != count) {
            throw std::invalid_argument("from_numpy: all columns must have the same length");
        }
    }

    const nb::object ndarray_type = nb::module_::import_("numpy").attr("ndarray");
    auto             native = [&]<std::size_t... I>(std::index_sequence<I...>) -> shared<PyVec<E>> {
        std::tuple<nb::ndarray<
            const symusic::detail::EventField<E, I>,
            nb::ndim<1>,
            nb::c_contig,
            nb::device::cpu>...>
            views;
        if (!(try_native_contiguous_view<E, I>(arrays[I], ndarray_type, std::get<I>(views))
              && ...)) {
            return {};
        }
        vec<u8>    normalized_bool;
        const auto column = [&]<std::size_t J>() {
            using Field      = symusic::detail::EventField<E, J>;
            const auto& view = std::get<J>(views);
            if constexpr (std::same_as<Field, bool>) {
                normalized_bool = normalize_bool_column(view.data(), view.shape(0));
                return std::span<const u8>(normalized_bool);
            } else {
                return std::span<const Field>(view.data(), view.shape(0));
            }
        };
        return make_pyvec_from_vec(events_from_columns<E>(column.template operator()<I>()...));
    }(std::make_index_sequence<FIELDS>{});
    if (native) { return EventListValue(std::move(native)); }

    // Validate every column before constructing events so failures never leave partial state,
    // then move the built vector into a flat PyVec in O(1).
    auto validated = [&]<std::size_t... I>(std::index_sequence<I...>) {
        return std::make_tuple(
            extract_validated_column<E, I>(
                raw_inputs[I], arrays[I], std::get<I>(symusic::detail::event_fields<E>).first
            )...
        );
    }(std::make_index_sequence<FIELDS>{});

    return std::apply(
        [](const auto&... column) {
            return EventListValue(
                make_pyvec_from_vec(events_from_columns<E>(std::span(column)...))
            );
        },
        validated
    );
}

}   // namespace detail

[[nodiscard]] inline EventListValue event_list_from_numpy(
    nb::handle event_cls, nb::handle ttype, const nb::kwargs& columns
) {
    return with_event_type(event_cls, [&](auto event_tag) -> EventListValue {
        return with_unit(ttype, [&](auto unit_tag) -> EventListValue {
            using T = decltype(unit_tag);
            using E = typename decltype(event_tag)::template type<T>;
            if constexpr (!ColumnEvent<E>) {
                throw nb::type_error("TextEvent does not support EventList.from_numpy()");
            } else {
                return detail::build_event_list_from_numpy<E>(columns);
            }
        });
    });
}

}   // namespace symusic::py
