#pragma once

#include <concepts>
#include <cstddef>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "symusic/detail/event_fields.h"
#include "symusic/event.h"

namespace symusic {

// Numeric events only (excludes TextEvent). ColumnValue<KeySignature<T>, 2> is u8 so
// std::vector<bool> never appears.
template<typename E>
concept ColumnEvent = TimeEvent<E> && !std::same_as<E, TextEvent<typename E::ttype>>;

namespace detail {

template<ColumnEvent E, typename Seq>
struct ColumnTupleImpl;

template<ColumnEvent E, std::size_t... I>
struct ColumnTupleImpl<E, std::index_sequence<I...>> {
    using type = std::tuple<vec<ColumnValue<E, I>>...>;
};

template<ColumnEvent E>
using ColumnTuple =
    typename ColumnTupleImpl<E, std::make_index_sequence<event_field_count<E>>>::type;

template<ColumnEvent E, std::size_t I, typename SpanValue>
inline constexpr bool valid_column_span_type = std::same_as<SpanValue, ColumnValue<E, I>>
                                               || (std::same_as<E, KeySignature<typename E::ttype>>
                                                   && I == 2 && std::same_as<SpanValue, bool>);

template<ColumnEvent E, typename... T>
inline constexpr bool valid_column_spans = []() constexpr {
    if constexpr (sizeof...(T) != event_field_count<E>) {
        return false;
    } else {
        return []<std::size_t... I>(std::index_sequence<I...>) constexpr {
            return (valid_column_span_type<E, I, T> && ...);
        }(std::make_index_sequence<sizeof...(T)>{});
    }
}();

template<ColumnEvent E, std::ranges::input_range R>
    requires std::ranges::sized_range<const R>
             && std::same_as<std::ranges::range_reference_t<const R>, const E&>
[[nodiscard]] ColumnTuple<E> extract_event_columns(const R& events) {
    ColumnTuple<E> columns;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (std::get<I>(columns).reserve(std::ranges::size(events)), ...);
        for (const E& event : events) {
            (std::get<I>(columns).push_back(
                 static_cast<ColumnValue<E, I>>(event.*std::get<I>(event_fields<E>).second)
             ),
             ...);
        }
    }(std::make_index_sequence<event_field_count<E>>{});
    return columns;
}

}   // namespace detail

template<ColumnEvent E, typename... T>
    requires detail::valid_column_spans<E, T...>
[[nodiscard]] vec<E> events_from_columns(std::span<const T>... columns) {
    const std::size_t count    = std::get<0>(std::forward_as_tuple(columns...)).size();
    const bool        same_len = ((columns.size() == count) && ...);
    if (!same_len) { throw std::invalid_argument("all event columns must have the same length"); }

    auto spans = std::forward_as_tuple(columns...);
    // Validate every row before constructing any event (semantics.md#numeric-input).
    for (std::size_t row = 0; row < count; ++row) {
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            ((void)detail::checked_event_field<E, I>(std::get<I>(spans)[row]), ...);
        }(std::make_index_sequence<sizeof...(T)>{});
    }

    vec<E> result;
    result.reserve(count);
    for (std::size_t row = 0; row < count; ++row) {
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            result.push_back(detail::make_event_from_validated<E>(std::get<I>(spans)[row]...));
        }(std::make_index_sequence<sizeof...(T)>{});
    }
    return result;
}

template<ColumnEvent E>
class EventColumns {
public:
    EventColumns() = default;

    explicit EventColumns(std::span<const E> events) :
        columns_(detail::extract_event_columns<E>(events)) {}

    [[nodiscard]] std::size_t size() const noexcept { return std::get<0>(columns_).size(); }

    template<std::size_t I>
    [[nodiscard]] auto& column() noexcept {
        return std::get<I>(columns_);
    }

    template<std::size_t I>
    [[nodiscard]] const auto& column() const noexcept {
        return std::get<I>(columns_);
    }

    void for_each(auto&& visit) {
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (visit(std::get<I>(detail::event_fields<E>).first, std::get<I>(columns_)), ...);
        }(std::make_index_sequence<detail::event_field_count<E>>{});
    }

    void for_each(auto&& visit) const {
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (visit(std::get<I>(detail::event_fields<E>).first, std::get<I>(columns_)), ...);
        }(std::make_index_sequence<detail::event_field_count<E>>{});
    }

    [[nodiscard]] vec<E> to_events() const {
        return [&]<std::size_t... I>(std::index_sequence<I...>) {
            return events_from_columns<E>(
                std::span<const detail::ColumnValue<E, I>>(std::get<I>(columns_))...
            );
        }(std::make_index_sequence<detail::event_field_count<E>>{});
    }

private:
    detail::ColumnTuple<E> columns_{};
};

}   // namespace symusic
