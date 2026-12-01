#include "zpp_pickle.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include <zpp_bits.h>

#include "symusic/detail/event_fields.h"

namespace symusic::py {

namespace {

constexpr std::array<u8, 4> SYMZ_MAGIC = {'S', 'Y', 'M', 'Z'};

struct SymzHeader {
    std::array<u8, 4> magic   = SYMZ_MAGIC;
    u32               version = SYMZ_SCHEMA_VERSION;
};

constexpr std::size_t SYMZ_HEADER_WIRE_SIZE  = SYMZ_MAGIC.size() + sizeof(SymzHeader::version);
constexpr std::size_t TRACK_HEADER_WIRE_SIZE = sizeof(u32) + 2 * sizeof(u8);

// The wire uses one byte for bool so malformed bool representations are checked before assignment.
template<typename Archive, typename E>
auto archive_event(Archive& ar, E& event) {
    using Event = std::remove_const_t<E>;
    return std::apply(
        [&](const auto&... field) {
            if constexpr (std::same_as<Event, KeySignature<typename Event::ttype>>) {
                u8   minor  = event.minor ? 1 : 0;
                auto status = ar(event.time, event.fifths, minor);
                if constexpr (!std::is_const_v<E>) {
                    if (!zpp::bits::failure(status)) {
                        event.minor = detail::checked_event_field<Event, 2>(minor);
                    }
                }
                return status;
            } else if constexpr (
                !std::is_const_v<E> && std::same_as<Event, TextEvent<typename Event::ttype>>
            ) {
                // Decode strings via a borrowed span first so corrupt huge lengths fail bounds
                // checks before allocating a std::string.
                std::span<const u8> text;
                auto                status = ar(event.time, text);
                if (!zpp::bits::failure(status)) { event.text.assign(text.begin(), text.end()); }
                return status;
            } else {
                return ar((event.*field.second)...);
            }
        },
        detail::event_fields<Event>
    );
}

template<TimeEvent E>
void validate_loaded_event(const E& event) {
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (
            [&]() {
                using Field = detail::EventField<E, I>;
                if constexpr (!std::same_as<Field, std::string> && !std::same_as<Field, bool>) {
                    static_cast<void>(detail::checked_event_field<E, I>(
                        event.*std::get<I>(detail::event_fields<E>).second
                    ));
                }
            }(),
            ...);
    }(std::make_index_sequence<detail::event_field_count<E>>{});
}

template<class E>
constexpr std::size_t event_wire_minimum() {
    return std::apply(
        [](const auto&... field) {
            return (
                ([]<class V>(V E::*) {
                    if constexpr (std::same_as<V, std::string>) {
                        return sizeof(u32);
                    } else if constexpr (std::same_as<V, bool>) {
                        return sizeof(u8);
                    } else {
                        return sizeof(V);
                    }
                }(field.second))
                + ...
            );
        },
        detail::event_fields<E>
    );
}

// An empty track still has its name length, program, drum flag and four event counts.
constexpr std::size_t TRACK_WIRE_MINIMUM = TRACK_HEADER_WIRE_SIZE + 4 * sizeof(u64);

[[nodiscard]] std::size_t wire_size_sum(std::initializer_list<std::size_t> sizes) {
    constexpr auto MAX_SIZE = std::numeric_limits<std::size_t>::max();
    std::size_t    total    = 0;
    for (const auto size : sizes) {
        if (size > MAX_SIZE - total) { return MAX_SIZE; }
        total += size;
    }
    return total;
}

template<TimeEvent E>
[[nodiscard]] std::size_t event_list_wire_size(const PyVec<E>& events) {
    constexpr auto ITEM_SIZE = event_wire_minimum<E>();
    constexpr auto MAX_SIZE  = std::numeric_limits<std::size_t>::max();
    const auto     count     = events.size();
    if (count > (MAX_SIZE - sizeof(u64)) / ITEM_SIZE) { return MAX_SIZE; }

    auto size = sizeof(u64) + count * ITEM_SIZE;
    if constexpr (std::same_as<E, TextEvent<typename E::ttype>>) {
        events.for_each([&](const E& event) { size = wire_size_sum({size, event.text.size()}); });
    }
    return size;
}

template<TType T>
[[nodiscard]] std::size_t track_wire_size(const Track<T>& track) {
    return wire_size_sum({
        TRACK_HEADER_WIRE_SIZE,
        track.name.size(),
        event_list_wire_size(*track.notes),
        event_list_wire_size(*track.controls),
        event_list_wire_size(*track.pitch_bends),
        event_list_wire_size(*track.lyrics),
    });
}

template<TType T>
[[nodiscard]] std::size_t track_list_wire_size(const PyVec<Track<T>>& tracks) {
    std::size_t size = sizeof(u64);
    tracks.for_each([&](const Track<T>& track) {
        size = wire_size_sum({size, track_wire_size(track)});
    });
    return size;
}

template<class Archive, class E>
auto read_items(Archive& in, vec<E>& items, std::size_t minimum_size, auto&& decode) {
    u64 count = 0;
    if (auto rc = in(count); zpp::bits::failure(rc)) { return rc; }
    // Bound count by remaining payload bytes before reserve() to block crafted OOM counts.
    if (count > items.max_size() || count > in.remaining_data().size() / minimum_size) {
        throw std::invalid_argument("Invalid SYMZ pickle payload: count exceeds remaining data");
    }
    items.reserve(static_cast<std::size_t>(count));
    for (u64 i = 0; i < count; ++i) {
        E item{};
        if (auto rc = decode(in, item); zpp::bits::failure(rc)) { return rc; }
        items.push_back(std::move(item));
    }
    return zpp::bits::errc{};
}

template<class Archive, class E>
auto write_items(Archive& out, const PyVec<E>& items, auto&& encode) {
    const u64 count = static_cast<u64>(items.size());
    if (auto rc = out(count); zpp::bits::failure(rc)) { return rc; }
    zpp::bits::errc rc{};
    items.for_each([&](const E& item) {
        if (!zpp::bits::failure(rc)) { rc = encode(out, item); }
    });
    return rc;
}

template<typename Archive, TimeEvent E>
auto write_event_list(Archive& ar, const PyVec<E>& events) {
    return write_items(ar, events, archive_event<Archive, const E>);
}

template<typename Archive, TimeEvent E>
auto read_event_list(Archive& ar, vec<E>& out) {
    return read_items(ar, out, event_wire_minimum<E>(), [](auto& in, E& e) {
        auto rc = archive_event(in, e);
        if (!zpp::bits::failure(rc)) { validate_loaded_event(e); }
        return rc;
    });
}

template<typename Archive, TType T>
auto write_track(Archive& ar, const Track<T>& track) {
    const u8 drum_byte = track.is_drum ? 1U : 0U;
    if (auto rc = ar(track.name, track.program, drum_byte); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = write_event_list(ar, *track.notes); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = write_event_list(ar, *track.controls); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = write_event_list(ar, *track.pitch_bends); zpp::bits::failure(rc)) { return rc; }
    return write_event_list(ar, *track.lyrics);
}

template<typename Archive, TType T>
auto read_track(Archive& ar, Track<T>& out) {
    std::span<const u8> name;
    u8                  program   = 0;
    u8                  drum_byte = 0;
    if (auto rc = ar(name, program, drum_byte); zpp::bits::failure(rc)) { return rc; }
    if (drum_byte > 1) {
        throw std::invalid_argument("Invalid SYMZ pickle payload: track is_drum must be 0 or 1");
    }
    static_cast<void>(detail::checked_program(program));

    vec<Note<T>>          notes;
    vec<ControlChange<T>> controls;
    vec<PitchBend<T>>     pitch_bends;
    vec<TextEvent<T>>     lyrics;
    if (auto rc = read_event_list(ar, notes); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = read_event_list(ar, controls); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = read_event_list(ar, pitch_bends); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = read_event_list(ar, lyrics); zpp::bits::failure(rc)) { return rc; }

    out = Track<T>(
        std::string(name.begin(), name.end()),
        static_cast<i64>(program),
        drum_byte != 0,
        make_pyvec_from_vec(std::move(notes)),
        make_pyvec_from_vec(std::move(controls)),
        make_pyvec_from_vec(std::move(pitch_bends)),
        make_pyvec_from_vec(std::move(lyrics))
    );
    return zpp::bits::errc{};
}

template<typename WriteFn>
[[nodiscard]] vec<u8> encode_symz(WriteFn&& write_body, std::size_t reserve_bytes = 0) {
    vec<u8> out_bytes;
    if (reserve_bytes > 0 && reserve_bytes < std::numeric_limits<std::size_t>::max()) {
        out_bytes.resize(reserve_bytes);
    }
    auto       out = zpp::bits::out(out_bytes, zpp::bits::no_fit_size{});
    SymzHeader header{};
    if (zpp::bits::failure(out(header.magic, header.version))
        || zpp::bits::failure(write_body(out))) {
        throw std::runtime_error("Failed to encode SYMZ v2 pickle payload");
    }
    out_bytes.resize(out.position());
    return out_bytes;
}

template<typename ReadFn>
void decode_symz(const std::span<const u8> bytes, ReadFn&& read_body) {
    auto       in = zpp::bits::in(bytes);
    SymzHeader header{};
    if (zpp::bits::failure(in(header.magic, header.version)) || header.magic != SYMZ_MAGIC) {
        throw std::invalid_argument("Invalid SYMZ pickle payload: missing SYMZ header");
    }
    if (header.version != SYMZ_SCHEMA_VERSION) {
        throw std::invalid_argument(
            "Incompatible SYMZ pickle schema version: expected "
            + std::to_string(SYMZ_SCHEMA_VERSION) + ", got " + std::to_string(header.version)
        );
    }
    // Reject trailing garbage bytes as well as truncated payloads.
    if (zpp::bits::failure(read_body(in)) || in.position() != bytes.size()) {
        throw std::invalid_argument("Invalid SYMZ pickle payload: truncated or trailing data");
    }
}

}   // namespace

template<TimeEvent E>
vec<u8> dump_zpp_event(const E& event) {
    return encode_symz([&](auto& out) { return archive_event(out, event); });
}

template<TimeEvent E>
E load_zpp_event(const std::span<const u8> bytes) {
    E out{};
    decode_symz(bytes, [&](auto& in) { return archive_event(in, out); });
    validate_loaded_event(out);
    return out;
}

template<TimeEvent E>
vec<u8> dump_zpp_event_vec(PyVec<E>& events) {
    static_cast<void>(events.try_flatten());
    const auto reserve_bytes = wire_size_sum({SYMZ_HEADER_WIRE_SIZE, event_list_wire_size(events)});
    return encode_symz([&](auto& out) { return write_event_list(out, events); }, reserve_bytes);
}

template<TimeEvent E>
PyVec<E> load_zpp_event_vec(const std::span<const u8> bytes) {
    vec<E> items;
    decode_symz(bytes, [&](auto& in) { return read_event_list(in, items); });
    return PyVec<E>(std::move(items));
}

template<TType T>
vec<u8> dump_zpp_track(const Track<T>& track) {
    track.try_flatten();
    const auto reserve_bytes = wire_size_sum({SYMZ_HEADER_WIRE_SIZE, track_wire_size(track)});
    return encode_symz([&](auto& out) { return write_track(out, track); }, reserve_bytes);
}

template<TType T>
Track<T> load_zpp_track(const std::span<const u8> bytes) {
    Track<T> out;
    decode_symz(bytes, [&](auto& in) { return read_track(in, out); });
    return out;
}

template<TType T>
vec<u8> dump_zpp_track_vec(PyVec<Track<T>>& tracks) {
    static_cast<void>(tracks.try_flatten());
    std::as_const(tracks).for_each([](const Track<T>& track) { track.try_flatten(); });
    const auto reserve_bytes = wire_size_sum({SYMZ_HEADER_WIRE_SIZE, track_list_wire_size(tracks)});
    return encode_symz(
        [&](auto& out) {
            return write_items(out, tracks, [](auto& ar, const auto& track) {
                return write_track(ar, track);
            });
        },
        reserve_bytes
    );
}

template<TType T>
PyVec<Track<T>> load_zpp_track_vec(const std::span<const u8> bytes) {
    vec<Track<T>> items;
    decode_symz(bytes, [&](auto& in) {
        return read_items(in, items, TRACK_WIRE_MINIMUM, [](auto& ar, Track<T>& track) {
            return read_track(ar, track);
        });
    });
    return PyVec<Track<T>>(std::move(items));
}

template<TType T>
vec<u8> dump_zpp_score(const Score<T>& score) {
    score.try_flatten();
    const auto reserve_bytes = wire_size_sum({
        SYMZ_HEADER_WIRE_SIZE,
        sizeof(score.tpq),
        track_list_wire_size(*score.tracks),
        event_list_wire_size(*score.time_signatures),
        event_list_wire_size(*score.key_signatures),
        event_list_wire_size(*score.tempos),
        event_list_wire_size(*score.markers),
    });

    const auto write_score = [&](auto& out) {
        if (auto rc = out(score.tpq); zpp::bits::failure(rc)) { return rc; }
        if (auto rc = write_items(
                out,
                *score.tracks,
                [](auto& ar, const auto& track) { return write_track(ar, track); }
            );
            zpp::bits::failure(rc)) {
            return rc;
        }
        if (auto rc = write_event_list(out, *score.time_signatures); zpp::bits::failure(rc)) {
            return rc;
        }
        if (auto rc = write_event_list(out, *score.key_signatures); zpp::bits::failure(rc)) {
            return rc;
        }
        if (auto rc = write_event_list(out, *score.tempos); zpp::bits::failure(rc)) { return rc; }
        return write_event_list(out, *score.markers);
    };
    return encode_symz(write_score, reserve_bytes);
}

template<TType T>
Score<T> load_zpp_score(const std::span<const u8> bytes) {
    Score<T> out;
    decode_symz(bytes, [&](auto& in) {
        i32 tpq = 0;
        if (auto rc = in(tpq); zpp::bits::failure(rc)) { return rc; }
        static_cast<void>(detail::checked_tpq(tpq));

        vec<Track<T>> tracks;
        if (auto rc = read_items(
                in,
                tracks,
                TRACK_WIRE_MINIMUM,
                [](auto& ar, Track<T>& track) { return read_track(ar, track); }
            );
            zpp::bits::failure(rc)) {
            return rc;
        }

        vec<TimeSignature<T>> time_signatures;
        vec<KeySignature<T>>  key_signatures;
        vec<Tempo<T>>         tempos;
        vec<TextEvent<T>>     markers;
        if (auto rc = read_event_list(in, time_signatures); zpp::bits::failure(rc)) { return rc; }
        if (auto rc = read_event_list(in, key_signatures); zpp::bits::failure(rc)) { return rc; }
        if (auto rc = read_event_list(in, tempos); zpp::bits::failure(rc)) { return rc; }
        if (auto rc = read_event_list(in, markers); zpp::bits::failure(rc)) { return rc; }

        out = Score<T>(
            static_cast<i64>(tpq),
            make_pyvec_from_vec(std::move(tracks)),
            make_pyvec_from_vec(std::move(time_signatures)),
            make_pyvec_from_vec(std::move(key_signatures)),
            make_pyvec_from_vec(std::move(tempos)),
            make_pyvec_from_vec(std::move(markers))
        );
        return zpp::bits::errc{};
    });
    return out;
}

// Event types instantiated for SYMZ pickle helpers: X(EventType).
#define SYMUSIC_ZPP_EVENTS(X, T) \
    X(Note<T>)                   \
    X(Pedal<T>)                  \
    X(ControlChange<T>)          \
    X(PitchBend<T>)              \
    X(TimeSignature<T>)          \
    X(KeySignature<T>)           \
    X(Tempo<T>)                  \
    X(TextEvent<T>)

#define SYMUSIC_ZPP_INSTANTIATE(E)                            \
    template vec<u8>  dump_zpp_event<E>(const E&);            \
    template E        load_zpp_event<E>(std::span<const u8>); \
    template vec<u8>  dump_zpp_event_vec<E>(PyVec<E>&);       \
    template PyVec<E> load_zpp_event_vec<E>(std::span<const u8>);
SYMUSIC_ZPP_EVENTS(SYMUSIC_ZPP_INSTANTIATE, Tick)
SYMUSIC_ZPP_EVENTS(SYMUSIC_ZPP_INSTANTIATE, Quarter)
SYMUSIC_ZPP_EVENTS(SYMUSIC_ZPP_INSTANTIATE, Second)
#undef SYMUSIC_ZPP_INSTANTIATE
#undef SYMUSIC_ZPP_EVENTS

template vec<u8>               dump_zpp_track<Tick>(const Track<Tick>&);
template vec<u8>               dump_zpp_track<Quarter>(const Track<Quarter>&);
template vec<u8>               dump_zpp_track<Second>(const Track<Second>&);
template Track<Tick>           load_zpp_track<Tick>(std::span<const u8>);
template Track<Quarter>        load_zpp_track<Quarter>(std::span<const u8>);
template Track<Second>         load_zpp_track<Second>(std::span<const u8>);
template vec<u8>               dump_zpp_track_vec<Tick>(PyVec<Track<Tick>>&);
template vec<u8>               dump_zpp_track_vec<Quarter>(PyVec<Track<Quarter>>&);
template vec<u8>               dump_zpp_track_vec<Second>(PyVec<Track<Second>>&);
template PyVec<Track<Tick>>    load_zpp_track_vec<Tick>(std::span<const u8>);
template PyVec<Track<Quarter>> load_zpp_track_vec<Quarter>(std::span<const u8>);
template PyVec<Track<Second>>  load_zpp_track_vec<Second>(std::span<const u8>);

template vec<u8>        dump_zpp_score<Tick>(const Score<Tick>&);
template vec<u8>        dump_zpp_score<Quarter>(const Score<Quarter>&);
template vec<u8>        dump_zpp_score<Second>(const Score<Second>&);
template Score<Tick>    load_zpp_score<Tick>(std::span<const u8>);
template Score<Quarter> load_zpp_score<Quarter>(std::span<const u8>);
template Score<Second>  load_zpp_score<Second>(std::span<const u8>);

}   // namespace symusic::py
