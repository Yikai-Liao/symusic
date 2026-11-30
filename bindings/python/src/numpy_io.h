#pragma once

#include <cstddef>
#include <cstdint>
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
            nb::dict out;
            if (const auto flat = ptr->flat_span()) {
                EventColumns<E> cols(*flat);
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    (
                        [&]() {
                            const std::string_view name
                                = std::get<I>(detail::event_fields<E>).first;
                            nb::str key(name.data(), name.size());
                            auto&   col = cols.template column<I>();
                            if constexpr (std::same_as<detail::EventField<E, I>, bool>) {
                                auto       arr = to_numpy_array<u8>(std::move(col));
                                nb::object np  = nb::module_::import_("numpy");
                                out[key]       = nb::cast(arr).attr("view")(np.attr("bool_"));
                            } else {
                                out[key] = nb::cast(to_numpy_array(std::move(col)));
                            }
                        }(),
                        ...);
                }(std::make_index_sequence<detail::event_field_count<E>>{});
            } else {
                const std::size_t n = ptr->size();
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    (
                        [&]() {
                            const auto [name, member] = std::get<I>(detail::event_fields<E>);
                            using ColVal              = detail::ColumnValue<E, I>;
                            vec<ColVal> col;
                            col.reserve(n);
                            for (const E& ev : *ptr) {
                                col.push_back(static_cast<ColVal>(ev.*member));
                            }
                            nb::str key(name.data(), name.size());
                            if constexpr (std::same_as<detail::EventField<E, I>, bool>) {
                                auto       arr = to_numpy_array<u8>(std::move(col));
                                nb::object np  = nb::module_::import_("numpy");
                                out[key]       = nb::cast(arr).attr("view")(np.attr("bool_"));
                            } else {
                                out[key] = nb::cast(to_numpy_array(std::move(col)));
                            }
                        }(),
                        ...);
                }(std::make_index_sequence<detail::event_field_count<E>>{});
            }
            return out;
        }
    });
}

namespace detail_np {

// Normalize any 1-D ArrayLike into a NumPy ndarray and validate dimensionality.
inline nb::object as_1d_ndarray(nb::handle input, const std::string_view col_name) {
    nb::object np   = nb::module_::import_("numpy");
    nb::object arr  = np.attr("asarray")(input);
    const auto ndim = nb::cast<i64>(arr.attr("ndim"));
    if (ndim != 1) {
        throw std::invalid_argument(
            "from_numpy column '" + std::string(col_name) + "' must be 1-D, got "
            + std::to_string(ndim) + "-D"
        );
    }
    return arr;
}

inline char dtype_kind(nb::handle arr) {
    const auto kind = nb::cast<std::string>(arr.attr("dtype").attr("kind"));
    return kind.empty() ? '?' : kind[0];
}

// Extract and validate a single column into vec<ColumnValue<E, I>> per semantics.md#numeric-input.
// Handles contiguous, strided, and non-native dtypes cleanly without silent narrowing.
template<ColumnEvent E, std::size_t I>
[[nodiscard]] inline vec<detail::ColumnValue<E, I>> extract_validated_column(
    nb::handle raw_input, nb::handle arr_obj, const std::string_view col_name
) {
    using Field            = detail::EventField<E, I>;
    using ColVal           = detail::ColumnValue<E, I>;
    const char        kind = dtype_kind(arr_obj);
    const std::size_t n    = nb::cast<std::size_t>(arr_obj.attr("shape")[0]);
    nb::object        np   = nb::module_::import_("numpy");

    // Plain empty Python sequences (e.g. `[]`) default to float64 in np.asarray; allow them
    // for any column type while still rejecting explicitly typed wrong-dtype empty ndarrays.
    if (n == 0 && !nb::isinstance(raw_input, np.attr("ndarray"))) { return {}; }

    vec<ColVal> out;
    out.reserve(n);

    if constexpr (std::same_as<Field, bool>) {
        // KeySignature.minor: strictly bool column (handles strided bool arrays too!).
        if (kind == 'b') {
            nb::object contig
                = np.attr("ascontiguousarray")(arr_obj, nb::arg("dtype") = np.attr("bool_"));
            auto        view = nb::cast<nb::ndarray<const bool, nb::ndim<1>, nb::c_contig>>(contig);
            const bool* data = view.data();
            for (std::size_t r = 0; r < n; ++r) { out.push_back(data[r] ? u8{1} : u8{0}); }
            return out;
        }
        if (kind == 'O') {
            for (nb::handle item : arr_obj) {
                out.push_back(read_bool(item, std::string(col_name).c_str()) ? u8{1} : u8{0});
            }
            return out;
        }
        throw nb::type_error(
            ("from_numpy column '" + std::string(col_name) + "' must have bool dtype").c_str()
        );
    } else if constexpr (std::integral<Field>) {
        // Tick time/duration or musical integer: reject bool ('b') and float ('f')!
        if (kind == 'b' || kind == 'f' || kind == 'c') {
            throw nb::type_error(("from_numpy column '" + std::string(col_name)
                                  + "' must have integer dtype, not bool or float")
                                     .c_str());
        }
        const bool is_time_col = (I == 0) || (HasDuration<E> && I == 1);
        if (kind == 'i') {
            nb::object contig
                = np.attr("ascontiguousarray")(arr_obj, nb::arg("dtype") = np.attr("int64"));
            auto       view = nb::cast<nb::ndarray<const i64, nb::ndim<1>, nb::c_contig>>(contig);
            const i64* data = view.data();
            for (std::size_t r = 0; r < n; ++r) {
                out.push_back(static_cast<ColVal>(detail::checked_event_field<E, I>(data[r])));
            }
            return out;
        }
        if (kind == 'u') {
            nb::object contig
                = np.attr("ascontiguousarray")(arr_obj, nb::arg("dtype") = np.attr("uint64"));
            auto       view = nb::cast<nb::ndarray<const u64, nb::ndim<1>, nb::c_contig>>(contig);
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
                        detail::checked_event_field<E, I>(static_cast<i64>(data[r]))
                    )
                );
            }
            return out;
        }
        if (kind == 'O') {
            const std::string name_str(col_name);
            for (nb::handle item : arr_obj) {
                if constexpr (std::same_as<typename E::ttype, Tick>) {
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
                out.push_back(static_cast<ColVal>(detail::checked_event_field<E, I>(v)));
            }
            return out;
        }
        throw nb::type_error(
            ("from_numpy column '" + std::string(col_name) + "' must have integer dtype").c_str()
        );
    } else {
        // Floating-point Quarter/Second time or duration: accept 'f', 'i', 'u'; reject 'b'!
        if (kind == 'b' || kind == 'c') {
            throw nb::type_error(("from_numpy column '" + std::string(col_name)
                                  + "' must have numeric dtype, not bool")
                                     .c_str());
        }
        if (kind == 'f' || kind == 'i' || kind == 'u') {
            nb::object contig
                = np.attr("ascontiguousarray")(arr_obj, nb::arg("dtype") = np.attr("float64"));
            auto       view = nb::cast<nb::ndarray<const f64, nb::ndim<1>, nb::c_contig>>(contig);
            const f64* data = view.data();
            for (std::size_t r = 0; r < n; ++r) {
                out.push_back(static_cast<ColVal>(detail::checked_event_field<E, I>(data[r])));
            }
            return out;
        }
        if (kind == 'O') {
            const std::string name_str(col_name);
            for (nb::handle item : arr_obj) {
                const f64 v = read_f64(item, name_str.c_str());
                out.push_back(static_cast<ColVal>(detail::checked_event_field<E, I>(v)));
            }
            return out;
        }
        throw nb::type_error(
            ("from_numpy column '" + std::string(col_name) + "' must have numeric dtype").c_str()
        );
    }
}

template<ColumnEvent E>
[[nodiscard]] inline EventListValue build_event_list_from_numpy(const nb::kwargs& columns) {
    constexpr std::size_t kFields = detail::event_field_count<E>;

    // Validate exact set of required column keyword arguments (no missing, no extra).
    std::array<nb::object, kFields> raw_inputs;
    std::array<nb::object, kFields> arrays;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (
            [&]() {
                const std::string_view name = std::get<I>(detail::event_fields<E>).first;
                nb::str                key(name.data(), name.size());
                if (!columns.contains(key)) {
                    throw nb::type_error(
                        ("EventList.from_numpy(" + std::string(detail::event_name<E>)
                         + ") missing required keyword argument '" + std::string(name) + "'")
                            .c_str()
                    );
                }
                raw_inputs[I] = nb::borrow(columns[key]);
                arrays[I]     = as_1d_ndarray(raw_inputs[I], name);
            }(),
            ...);
    }(std::make_index_sequence<kFields>{});

    if (columns.size() != kFields) {
        throw nb::type_error(("EventList.from_numpy(" + std::string(detail::event_name<E>)
                              + ") received unexpected keyword argument(s)")
                                 .c_str());
    }

    // Validate equal length across all columns before extracting/validating rows.
    const std::size_t count = nb::cast<std::size_t>(arrays[0].attr("shape")[0]);
    for (std::size_t i = 1; i < kFields; ++i) {
        if (nb::cast<std::size_t>(arrays[i].attr("shape")[0]) != count) {
            throw std::invalid_argument("from_numpy: all columns must have the same length");
        }
    }

    // Extract & validate every column before constructing any event, then move vec O(1) to flat
    // PyVec.
    auto validated = [&]<std::size_t... I>(std::index_sequence<I...>) {
        return std::make_tuple(
            extract_validated_column<E, I>(
                raw_inputs[I], arrays[I], std::get<I>(detail::event_fields<E>).first
            )...
        );
    }(std::make_index_sequence<kFields>{});

    vec<E> events = [&]<std::size_t... I>(std::index_sequence<I...>) {
        return events_from_columns<E>(
            std::span<const detail::ColumnValue<E, I>>(std::get<I>(validated))...
        );
    }(std::make_index_sequence<kFields>{});

    return EventListValue(make_pyvec_from_vec(std::move(events)));
}

}   // namespace detail_np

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
                return detail_np::build_event_list_from_numpy<E>(columns);
            }
        });
    });
}

}   // namespace symusic::py
