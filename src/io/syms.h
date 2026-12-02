#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "score_impl.h"
#include "symusic/detail/event_fields.h"
#include "symusic/score.h"
#include "utils.h"

// SYMS codec. The layout is specified in docs/design/syms.md: a 24-byte header, then the root
// value written depth-first, every list and string prefixed by its u64 length.
namespace symusic::detail::syms {

inline constexpr std::array<u8, 4> MAGIC{'S', 'Y', 'M', 'S'};
inline constexpr std::size_t       HEADER_SIZE = 24;

enum class WireTType : u8 {
    Tick    = 0,
    Quarter = 1,
    Second  = 2,
};

// Event-list roots follow the order of `EventKinds`, starting at `FIRST_EVENT_ROOT`.
enum class RootKind : u8 {
    Score         = 0,
    Track         = 1,
    TrackList     = 2,
    Note          = 3,
    ControlChange = 4,
    PitchBend     = 5,
    Tempo         = 6,
    TimeSignature = 7,
    KeySignature  = 8,
    Pedal         = 9,
    TextEvent     = 10,
};

inline constexpr u8 FIRST_EVENT_ROOT = 3;
inline constexpr u8 LAST_ROOT        = 10;

template<TType T>
using EventKinds = std::tuple<
    Note<T>,
    ControlChange<T>,
    PitchBend<T>,
    Tempo<T>,
    TimeSignature<T>,
    KeySignature<T>,
    Pedal<T>,
    TextEvent<T>>;

template<RootKind ROOT, TType T>
using RootEvent = std::tuple_element_t<static_cast<u8>(ROOT) - FIRST_EVENT_ROOT, EventKinds<T>>;

template<TimeEvent E>
inline constexpr RootKind EVENT_ROOT = []<std::size_t... I>(std::index_sequence<I...>) {
    using Kinds = EventKinds<typename E::ttype>;
    u8 index    = 0;
    static_cast<void>(
        ((std::same_as<E, std::tuple_element_t<I, Kinds>> && (index = static_cast<u8>(I), true))
         || ...)
    );
    return static_cast<RootKind>(FIRST_EVENT_ROOT + index);
}(std::make_index_sequence<std::tuple_size_v<EventKinds<Tick>>>{});

template<TType T>
inline constexpr WireTType WIRE_TTYPE = []() constexpr {
    if constexpr (std::same_as<T, Tick>) {
        return WireTType::Tick;
    } else if constexpr (std::same_as<T, Quarter>) {
        return WireTType::Quarter;
    } else {
        return WireTType::Second;
    }
}();

template<typename Fn>
[[nodiscard]] decltype(auto) dispatch_ttype(const WireTType ttype, Fn&& fn) {
    switch (ttype) {
    case WireTType::Tick: return fn(Tick{});
    case WireTType::Quarter: return fn(Quarter{});
    case WireTType::Second: return fn(Second{});
    }
    throw std::invalid_argument("SYMS ttype is invalid");
}

/** Call `fn.template operator()<E>()` with the event type of an event-list `root`. */
template<TType T, typename Fn>
[[nodiscard]] decltype(auto) dispatch_event_root(const RootKind root, Fn&& fn) {
    switch (root) {
    case RootKind::Note: return fn.template operator()<Note<T>>();
    case RootKind::ControlChange: return fn.template operator()<ControlChange<T>>();
    case RootKind::PitchBend: return fn.template operator()<PitchBend<T>>();
    case RootKind::Tempo: return fn.template operator()<Tempo<T>>();
    case RootKind::TimeSignature: return fn.template operator()<TimeSignature<T>>();
    case RootKind::KeySignature: return fn.template operator()<KeySignature<T>>();
    case RootKind::Pedal: return fn.template operator()<Pedal<T>>();
    case RootKind::TextEvent: return fn.template operator()<TextEvent<T>>();
    default: throw std::invalid_argument("SYMS root_kind mismatch: expected an event list");
    }
}

template<std::integral Int>
inline void store_le(u8* const dst, const Int value) noexcept {
    using U = std::make_unsigned_t<Int>;
    for (std::size_t i = 0; i < sizeof(Int); ++i) {
        dst[i] = static_cast<u8>(static_cast<U>(value) >> (8 * i));
    }
}

template<std::integral Int>
[[nodiscard]] inline Int load_le(const u8* const src) noexcept {
    using U = std::make_unsigned_t<Int>;
    U value = 0;
    for (std::size_t i = 0; i < sizeof(Int); ++i) {
        value = static_cast<U>(value | static_cast<U>(static_cast<U>(src[i]) << (8 * i)));
    }
    return static_cast<Int>(value);
}

// Wire form of a scalar field: integers as themselves, f32 times and durations as their bits.
template<typename V>
using WireScalar = std::conditional_t<std::floating_point<V>, u32, V>;

/**
 * Encoded size of one `E`, counting a string as its u64 length only. This is the smallest
 * possible record, which `Reader::count` uses to bound a count by the remaining bytes.
 */
template<TimeEvent E>
inline constexpr std::size_t RECORD_SIZE = []<std::size_t... I>(std::index_sequence<I...>) {
    return (
        (std::same_as<EventField<E, I>, std::string> ? sizeof(u64) :
                                                       sizeof(WireScalar<ColumnValue<E, I>>))
        + ...
    );
}(std::make_index_sequence<event_field_count<E>>{});

/** Encoded size of an empty track: name length, program, is_drum, and four list lengths. */
inline constexpr std::size_t MIN_TRACK_SIZE = sizeof(u64) + 2 + 4 * sizeof(u64);

template<typename Container>
struct Traverse {
    static void each(const Container& items, auto&& fn) {
        for (const auto& item : items) { fn(item); }
    }
};

template<typename Container>
void for_each_item(const Container& items, auto&& fn) {
    Traverse<Container>::each(items, fn);
}

// --- Encoder: one traversal, run once with `SizeSink` to size the buffer and once with
// `WriteSink` to fill it.

[[nodiscard]] std::size_t checked_add_size(std::size_t a, std::size_t b);

struct SizeSink {
    static constexpr bool SIZES_ONLY = true;
    std::size_t           size       = 0;

    template<std::integral Int>
    void put(Int /*value*/) {
        size = checked_add_size(size, sizeof(Int));
    }
    void put_string(const std::string_view text, const char* /*field*/) {
        size = checked_add_size(checked_add_size(size, sizeof(u64)), text.size());
    }
    void skip_records(const std::size_t count, const std::size_t record_size) {
        if (count > std::numeric_limits<std::size_t>::max() / record_size) [[unlikely]] {
            throw std::overflow_error("SYMS buffer size overflows size_t");
        }
        size = checked_add_size(size, count * record_size);
    }
};

struct WriteSink {
    static constexpr bool SIZES_ONLY = false;
    u8*                   cursor     = nullptr;

    template<std::integral Int>
    void put(const Int value) noexcept {
        store_le(cursor, value);
        cursor += sizeof(Int);
    }
    void put_string(const std::string_view text, const char* const field) {
        if (!is_valid_utf8(text)) [[unlikely]] {
            throw std::invalid_argument(std::string("SYMS ") + field + " must be valid UTF-8");
        }
        put(static_cast<u64>(text.size()));
        if (!text.empty()) { std::memcpy(cursor, text.data(), text.size()); }
        cursor += text.size();
    }
};

template<TimeEvent E, typename Sink>
void put_event(Sink& sink, const E& event) {
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (
            [&] {
                const auto& value = event.*std::get<I>(event_fields<E>).second;
                if constexpr (std::same_as<EventField<E, I>, std::string>) {
                    sink.put_string(value, "text");
                } else {
                    const auto column
                        = static_cast<ColumnValue<E, I>>(checked_event_field<E, I>(value));
                    sink.put(std::bit_cast<WireScalar<ColumnValue<E, I>>>(column));
                }
            }(),
            ...);
    }(std::make_index_sequence<event_field_count<E>>{});
}

template<TimeEvent E, typename Sink, typename Events>
void put_events(Sink& sink, const Events& events) {
    sink.put(static_cast<u64>(events.size()));
    if constexpr (Sink::SIZES_ONLY && !std::same_as<E, TextEvent<typename E::ttype>>) {
        sink.skip_records(events.size(), RECORD_SIZE<E>);
    } else {
        for_each_item(events, [&](const E& event) { put_event(sink, event); });
    }
}

template<TType T, typename Sink, typename TrackLike>
void put_track(Sink& sink, const TrackLike& track) {
    sink.put_string(track.name, "track name");
    sink.put(checked_program(track.program));
    sink.put(static_cast<u8>(track.is_drum ? 1 : 0));
    put_events<Note<T>>(sink, stored_range(track.notes));
    put_events<ControlChange<T>>(sink, stored_range(track.controls));
    put_events<PitchBend<T>>(sink, stored_range(track.pitch_bends));
    put_events<TextEvent<T>>(sink, stored_range(track.lyrics));
}

template<TType T, typename Sink, typename TrackRange>
void put_tracks(Sink& sink, const TrackRange& tracks) {
    sink.put(static_cast<u64>(tracks.size()));
    for_each_item(tracks, [&](const auto& track) { put_track<T>(sink, track); });
}

template<RootKind ROOT, TType T, typename Sink, typename Value>
void put_root(Sink& sink, const Value& value, const u64 total_size, const i32 tpq) {
    for (const u8 byte : MAGIC) { sink.put(byte); }
    sink.put(SYMS_VERSION);
    sink.put(total_size);
    sink.put(tpq);
    sink.put(static_cast<u8>(WIRE_TTYPE<T>));
    sink.put(static_cast<u8>(ROOT));
    sink.put(u16{0});
    if constexpr (ROOT == RootKind::Score) {
        put_events<Tempo<T>>(sink, stored_range(value.tempos));
        put_events<TimeSignature<T>>(sink, stored_range(value.time_signatures));
        put_events<KeySignature<T>>(sink, stored_range(value.key_signatures));
        put_events<TextEvent<T>>(sink, stored_range(value.markers));
        put_tracks<T>(sink, stored_range(value.tracks));
    } else if constexpr (ROOT == RootKind::Track) {
        put_track<T>(sink, value);
    } else if constexpr (ROOT == RootKind::TrackList) {
        put_tracks<T>(sink, value);
    } else {
        put_events<RootEvent<ROOT, T>>(sink, value);
    }
}

/**
 * Return the encoded size of `value` as root `ROOT` in unit `T`.
 *
 * Throws
 * ------
 * std::overflow_error
 *     If the size overflows `size_t`.
 */
template<RootKind ROOT, TType T, typename Value>
[[nodiscard]] std::size_t encoded_size(const Value& value) {
    SizeSink sink;
    put_root<ROOT, T>(sink, value, 0, 0);
    return sink.size;
}

/**
 * Encode `value` as root `ROOT` in unit `T` into `dst`, which holds exactly
 * `encoded_size<ROOT, T>(value)` bytes. `tpq` is the score's resolution, 0 for other roots.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If a field violates its domain or a string is not valid UTF-8; `dst` is then partly
 *     written.
 */
template<RootKind ROOT, TType T, typename Value>
void encode_into(const Value& value, const std::span<u8> dst, const i32 tpq = 0) {
    WriteSink sink{dst.data()};
    put_root<ROOT, T>(sink, value, static_cast<u64>(dst.size()), tpq);
}

template<RootKind ROOT, TType T, typename Value>
[[nodiscard]] vec<u8> encode(const Value& value, const i32 tpq = 0) {
    vec<u8> out(encoded_size<ROOT, T>(value));
    encode_into<ROOT, T>(value, out, tpq);
    return out;
}

// --- Decoder

struct Header {
    i32       tpq   = 0;
    WireTType ttype = WireTType::Tick;
    RootKind  root  = RootKind::Score;
};

/**
 * Validate the header of `bytes`, and its root kind against `expected_root` if given.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If the buffer is shorter than a header, or any header field is invalid.
 */
[[nodiscard]] Header parse_header(
    std::span<const u8> bytes, std::optional<RootKind> expected_root = std::nullopt
);

// Bounds-checked read cursor over the body of a buffer.
class Reader {
public:
    explicit Reader(const std::span<const u8> bytes) :
        cursor_(bytes.data() + HEADER_SIZE), end_(bytes.data() + bytes.size()) {}

    template<typename V>
    [[nodiscard]] V get(const char* const field) {
        using Wire = WireScalar<V>;
        return std::bit_cast<V>(load_le<Wire>(take(sizeof(Wire), field)));
    }

    // Read a u64 count of items that each occupy at least `min_item_size` bytes. Rejecting a
    // count the remaining bytes cannot hold bounds every allocation by the buffer size.
    [[nodiscard]] std::size_t count(std::size_t min_item_size, const char* field);

    [[nodiscard]] std::string string(const char* field);

    void finish() const;

private:
    [[nodiscard]] std::size_t remaining() const noexcept {
        return static_cast<std::size_t>(end_ - cursor_);
    }
    [[nodiscard]] const u8* take(std::size_t size, const char* field);

    const u8* cursor_;
    const u8* end_;
};

template<TimeEvent E, std::size_t I>
[[nodiscard]] EventField<E, I> get_field(Reader& reader) {
    const char* const name = std::get<I>(event_fields<E>).first.data();
    if constexpr (std::same_as<EventField<E, I>, std::string>) {
        return reader.string(name);
    } else {
        return checked_event_field<E, I>(reader.template get<ColumnValue<E, I>>(name));
    }
}

template<TimeEvent E>
[[nodiscard]] E get_event(Reader& reader) {
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
        // Braced initialization reads the fields in order.
        std::tuple<EventField<E, I>...> fields{get_field<E, I>(reader)...};
        return make_event_from_validated<E>(std::move(std::get<I>(fields))...);
    }(std::make_index_sequence<event_field_count<E>>{});
}

template<TimeEvent E>
[[nodiscard]] vec<E> get_events(Reader& reader, const char* const field) {
    const std::size_t count = reader.count(RECORD_SIZE<E>, field);
    vec<E>            events;
    events.reserve(count);
    for (std::size_t i = 0; i < count; ++i) { events.push_back(get_event<E>(reader)); }
    return events;
}

template<TType T>
[[nodiscard]] Track<T> get_track(Reader& reader) {
    auto     name    = reader.string("track name");
    const u8 program = reader.get<u8>("track program");
    const u8 is_drum = reader.get<u8>("track is_drum");
    if (is_drum > 1) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS track is_drum must be 0 or 1, got " + std::to_string(is_drum)
        );
    }
    auto notes       = get_events<Note<T>>(reader, "notes");
    auto controls    = get_events<ControlChange<T>>(reader, "controls");
    auto pitch_bends = get_events<PitchBend<T>>(reader, "pitch_bends");
    auto lyrics      = get_events<TextEvent<T>>(reader, "lyrics");
    return Track<T>(
        std::move(name),
        program,
        is_drum != 0,
        std::move(notes),
        std::move(controls),
        std::move(pitch_bends),
        std::move(lyrics)
    );
}

template<TType T>
[[nodiscard]] vec<Track<T>> get_tracks(Reader& reader) {
    const std::size_t count = reader.count(MIN_TRACK_SIZE, "tracks");
    vec<Track<T>>     tracks;
    tracks.reserve(count);
    for (std::size_t i = 0; i < count; ++i) { tracks.push_back(get_track<T>(reader)); }
    return tracks;
}

template<RootKind ROOT, TType T>
[[nodiscard]] auto decode_body(const std::span<const u8> bytes, const Header& header) {
    Reader reader(bytes);
    auto   value = [&] {
        if constexpr (ROOT == RootKind::Score) {
            auto tempos          = get_events<Tempo<T>>(reader, "tempos");
            auto time_signatures = get_events<TimeSignature<T>>(reader, "time_signatures");
            auto key_signatures  = get_events<KeySignature<T>>(reader, "key_signatures");
            auto markers         = get_events<TextEvent<T>>(reader, "markers");
            auto tracks          = get_tracks<T>(reader);
            return Score<T>(
                header.tpq,
                std::move(tracks),
                std::move(time_signatures),
                std::move(key_signatures),
                std::move(tempos),
                std::move(markers)
            );
        } else if constexpr (ROOT == RootKind::Track) {
            return get_track<T>(reader);
        } else if constexpr (ROOT == RootKind::TrackList) {
            return get_tracks<T>(reader);
        } else {
            return get_events<RootEvent<ROOT, T>>(reader, "events");
        }
    }();
    reader.finish();
    return value;
}

/**
 * Decode a buffer whose root kind is `ROOT` and whose unit is `T`.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     If the header names another root or unit, or the buffer is malformed.
 */
template<RootKind ROOT, TType T>
[[nodiscard]] auto decode(const std::span<const u8> bytes) {
    const Header header = parse_header(bytes, ROOT);
    if (header.ttype != WIRE_TTYPE<T>) [[unlikely]] {
        throw std::invalid_argument("SYMS ttype mismatch");
    }
    return decode_body<ROOT, T>(bytes, header);
}

/** Decode a `ROOT` buffer in the unit it stores and return `fn(value)`. */
template<RootKind ROOT, typename Fn>
[[nodiscard]] decltype(auto) decode_in_stored_unit(const std::span<const u8> bytes, Fn&& fn) {
    const Header header = parse_header(bytes, ROOT);
    return dispatch_ttype(header.ttype, [&](auto unit) -> decltype(auto) {
        return fn(decode_body<ROOT, decltype(unit)>(bytes, header));
    });
}

/** Decode an event-list buffer of any event kind in the unit it stores and return `fn(events)`. */
template<typename Fn>
[[nodiscard]] decltype(auto) decode_event_list_in_stored_unit(
    const std::span<const u8> bytes, Fn&& fn
) {
    const Header header = parse_header(bytes);
    return dispatch_ttype(header.ttype, [&](auto unit) -> decltype(auto) {
        using T = decltype(unit);
        return dispatch_event_root<T>(header.root, [&]<typename E>() -> decltype(auto) {
            return fn(decode_body<EVENT_ROOT<E>, T>(bytes, header));
        });
    });
}

}   // namespace symusic::detail::syms
