#include "zpp_pickle.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include <zpp_bits.h>

#include "symusic/detail/event_fields.h"

namespace symusic::py {

namespace {

constexpr std::array<u8, 4> kSymzMagic = {'S', 'Y', 'M', 'Z'};

struct SymzHeader {
    std::array<u8, 4> magic   = kSymzMagic;
    u32               version = kSymzSchemaVersion;
};

// Wire-level field-by-field serialization avoids struct padding UB and raw-bool UB
// while staying compact and fast.
template<typename Archive, TType T>
auto archive_event(Archive& ar, Note<T>& e) {
    return ar(e.time, e.duration, e.pitch, e.velocity);
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const Note<T>& e) {
    return ar(e.time, e.duration, e.pitch, e.velocity);
}

template<typename Archive, TType T>
auto archive_event(Archive& ar, Pedal<T>& e) {
    return ar(e.time, e.duration);
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const Pedal<T>& e) {
    return ar(e.time, e.duration);
}

template<typename Archive, TType T>
auto archive_event(Archive& ar, ControlChange<T>& e) {
    return ar(e.time, e.number, e.value);
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const ControlChange<T>& e) {
    return ar(e.time, e.number, e.value);
}

template<typename Archive, TType T>
auto archive_event(Archive& ar, PitchBend<T>& e) {
    return ar(e.time, e.value);
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const PitchBend<T>& e) {
    return ar(e.time, e.value);
}

template<typename Archive, TType T>
auto archive_event(Archive& ar, TimeSignature<T>& e) {
    return ar(e.time, e.numerator, e.denominator);
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const TimeSignature<T>& e) {
    return ar(e.time, e.numerator, e.denominator);
}

template<typename Archive, TType T>
auto archive_event(Archive& ar, KeySignature<T>& e) {
    u8   minor_byte = 0;
    auto rc         = ar(e.time, e.fifths, minor_byte);
    if (zpp::bits::failure(rc)) { return rc; }
    if (minor_byte > 1) {
        throw std::invalid_argument(
            "Invalid SYMZ pickle payload: key signature minor must be 0 or 1"
        );
    }
    e.minor = (minor_byte != 0);
    return rc;
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const KeySignature<T>& e) {
    const u8 minor_byte = e.minor ? 1U : 0U;
    return ar(e.time, e.fifths, minor_byte);
}

template<typename Archive, TType T>
auto archive_event(Archive& ar, Tempo<T>& e) {
    return ar(e.time, e.mspq);
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const Tempo<T>& e) {
    return ar(e.time, e.mspq);
}

template<typename Archive, TType T>
auto archive_event(Archive& ar, TextEvent<T>& e) {
    return ar(e.time, e.text);
}
template<typename Archive, TType T>
auto archive_event(Archive& ar, const TextEvent<T>& e) {
    return ar(e.time, e.text);
}

template<TimeEvent E>
void validate_loaded_event(const E& e) {
    using T = typename E::ttype;
    if constexpr (std::floating_point<typename T::unit>) {
        if (!std::isfinite(e.time)) {
            throw std::invalid_argument("Invalid SYMZ pickle payload: non-finite event time");
        }
    }
    if constexpr (std::same_as<E, Note<T>>) {
        if constexpr (std::floating_point<typename T::unit>) {
            if (!std::isfinite(e.duration)) {
                throw std::invalid_argument(
                    "Invalid SYMZ pickle payload: non-finite note duration"
                );
            }
        }
        if (e.duration < typename T::unit{0}) {
            throw std::invalid_argument("Invalid SYMZ pickle payload: negative note duration");
        }
        static_cast<void>(detail::checked_int_range<i8>(e.pitch, 0, 127, "pitch"));
        static_cast<void>(detail::checked_int_range<i8>(e.velocity, 0, 127, "velocity"));
    } else if constexpr (std::same_as<E, Pedal<T>>) {
        if constexpr (std::floating_point<typename T::unit>) {
            if (!std::isfinite(e.duration)) {
                throw std::invalid_argument(
                    "Invalid SYMZ pickle payload: non-finite pedal duration"
                );
            }
        }
        if (e.duration < typename T::unit{0}) {
            throw std::invalid_argument("Invalid SYMZ pickle payload: negative pedal duration");
        }
    } else if constexpr (std::same_as<E, ControlChange<T>>) {
        static_cast<void>(detail::checked_int_range<u8>(e.number, 0, 127, "number"));
        static_cast<void>(detail::checked_int_range<u8>(e.value, 0, 127, "value"));
    } else if constexpr (std::same_as<E, PitchBend<T>>) {
        static_cast<void>(detail::checked_int_range<i32>(e.value, -8192, 8191, "value"));
    } else if constexpr (std::same_as<E, TimeSignature<T>>) {
        static_cast<void>(detail::checked_int_range<u8>(e.numerator, 1, 255, "numerator"));
        static_cast<void>(detail::checked_time_signature_denominator(e.denominator));
    } else if constexpr (std::same_as<E, KeySignature<T>>) {
        static_cast<void>(detail::checked_int_range<i8>(e.fifths, -7, 7, "fifths"));
    } else if constexpr (std::same_as<E, Tempo<T>>) {
        static_cast<void>(
            detail::checked_int_range<i32>(e.mspq, 1, std::numeric_limits<i32>::max(), "mspq")
        );
    }
}

template<typename Archive, TimeEvent E>
auto write_event_list(Archive& ar, const PyVec<E>& events) {
    const u64 count = static_cast<u64>(events.size());
    if (auto rc = ar(count); zpp::bits::failure(rc)) { return rc; }
    for (const E& e : events) {
        if (auto rc = archive_event(ar, e); zpp::bits::failure(rc)) { return rc; }
    }
    return zpp::bits::errc{};
}

template<typename Archive, TimeEvent E>
auto read_event_list(Archive& ar, vec<E>& out) {
    u64 count = 0;
    if (auto rc = ar(count); zpp::bits::failure(rc)) { return rc; }
    if (count > out.max_size() || count > (1ULL << 30)) {
        throw std::invalid_argument("Invalid SYMZ pickle payload: unreasonable event list size");
    }
    out.clear();
    out.reserve(static_cast<std::size_t>(count));
    for (u64 i = 0; i < count; ++i) {
        E e{};
        if (auto rc = archive_event(ar, e); zpp::bits::failure(rc)) { return rc; }
        validate_loaded_event(e);
        out.push_back(std::move(e));
    }
    return zpp::bits::errc{};
}

template<typename Archive, TType T>
auto write_track(Archive& ar, const Track<T>& track) {
    track.try_flatten();
    const u8 drum_byte = track.is_drum ? 1U : 0U;
    if (auto rc = ar(track.name, track.program, drum_byte); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = write_event_list(ar, *track.notes); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = write_event_list(ar, *track.controls); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = write_event_list(ar, *track.pitch_bends); zpp::bits::failure(rc)) { return rc; }
    return write_event_list(ar, *track.lyrics);
}

template<typename Archive, TType T>
auto read_track(Archive& ar, Track<T>& out) {
    std::string name;
    u8          program   = 0;
    u8          drum_byte = 0;
    if (auto rc = ar(name, program, drum_byte); zpp::bits::failure(rc)) { return rc; }
    if (drum_byte > 1) {
        throw std::invalid_argument("Invalid SYMZ pickle payload: track is_drum must be 0 or 1");
    }
    static_cast<void>(detail::checked_int_range<u8>(program, 0, 127, "program"));

    vec<Note<T>>          notes;
    vec<ControlChange<T>> controls;
    vec<PitchBend<T>>     pitch_bends;
    vec<TextEvent<T>>     lyrics;
    if (auto rc = read_event_list(ar, notes); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = read_event_list(ar, controls); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = read_event_list(ar, pitch_bends); zpp::bits::failure(rc)) { return rc; }
    if (auto rc = read_event_list(ar, lyrics); zpp::bits::failure(rc)) { return rc; }

    out = Track<T>(
        std::move(name),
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
[[nodiscard]] vec<u8> encode_symz(WriteFn&& write_body) {
    vec<u8>    out_bytes;
    auto       out = zpp::bits::out(out_bytes);
    SymzHeader header{};
    if (zpp::bits::failure(out(header.magic, header.version))
        || zpp::bits::failure(write_body(out))) {
        throw std::runtime_error("Failed to encode SYMZ v2 pickle payload");
    }
    return out_bytes;
}

template<typename ReadFn>
void decode_symz(const std::span<const u8> bytes, ReadFn&& read_body) {
    auto       in = zpp::bits::in(bytes);
    SymzHeader header{};
    if (zpp::bits::failure(in(header.magic, header.version)) || header.magic != kSymzMagic) {
        throw std::invalid_argument("Invalid SYMZ pickle payload: missing SYMZ header");
    }
    if (header.version != kSymzSchemaVersion) {
        throw std::invalid_argument(
            "Incompatible SYMZ pickle schema version: expected "
            + std::to_string(kSymzSchemaVersion) + ", got " + std::to_string(header.version)
        );
    }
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
    return encode_symz([&](auto& out) { return write_event_list(out, events); });
}

template<TimeEvent E>
PyVec<E> load_zpp_event_vec(const std::span<const u8> bytes) {
    vec<E> items;
    decode_symz(bytes, [&](auto& in) { return read_event_list(in, items); });
    return PyVec<E>(std::move(items));
}

template<TType T>
vec<u8> dump_zpp_track(const Track<T>& track) {
    return encode_symz([&](auto& out) { return write_track(out, track); });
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
    return encode_symz([&](auto& out) {
        const u64 count = static_cast<u64>(tracks.size());
        if (auto rc = out(count); zpp::bits::failure(rc)) { return rc; }
        for (const Track<T>& t : tracks) {
            if (auto rc = write_track(out, t); zpp::bits::failure(rc)) { return rc; }
        }
        return zpp::bits::errc{};
    });
}

template<TType T>
PyVec<Track<T>> load_zpp_track_vec(const std::span<const u8> bytes) {
    vec<Track<T>> items;
    decode_symz(bytes, [&](auto& in) {
        u64 count = 0;
        if (auto rc = in(count); zpp::bits::failure(rc)) { return rc; }
        if (count > items.max_size() || count > (1ULL << 24)) {
            throw std::invalid_argument("Invalid SYMZ pickle payload: unreasonable track count");
        }
        items.reserve(static_cast<std::size_t>(count));
        for (u64 i = 0; i < count; ++i) {
            Track<T> t;
            if (auto rc = read_track(in, t); zpp::bits::failure(rc)) { return rc; }
            items.push_back(std::move(t));
        }
        return zpp::bits::errc{};
    });
    return PyVec<Track<T>>(std::move(items));
}

template<TType T>
vec<u8> dump_zpp_score(const Score<T>& score) {
    score.try_flatten();
    return encode_symz([&](auto& out) {
        if (auto rc = out(score.tpq); zpp::bits::failure(rc)) { return rc; }
        const u64 track_count = static_cast<u64>(score.tracks->size());
        if (auto rc = out(track_count); zpp::bits::failure(rc)) { return rc; }
        for (const Track<T>& t : *score.tracks) {
            if (auto rc = write_track(out, t); zpp::bits::failure(rc)) { return rc; }
        }
        if (auto rc = write_event_list(out, *score.time_signatures); zpp::bits::failure(rc)) {
            return rc;
        }
        if (auto rc = write_event_list(out, *score.key_signatures); zpp::bits::failure(rc)) {
            return rc;
        }
        if (auto rc = write_event_list(out, *score.tempos); zpp::bits::failure(rc)) { return rc; }
        return write_event_list(out, *score.markers);
    });
}

template<TType T>
Score<T> load_zpp_score(const std::span<const u8> bytes) {
    Score<T> out;
    decode_symz(bytes, [&](auto& in) {
        i32 tpq = 0;
        if (auto rc = in(tpq); zpp::bits::failure(rc)) { return rc; }
        static_cast<void>(
            detail::checked_int_range<i32>(tpq, 1, std::numeric_limits<i32>::max(), "tpq")
        );

        u64 track_count = 0;
        if (auto rc = in(track_count); zpp::bits::failure(rc)) { return rc; }
        if (track_count > (1ULL << 24)) {
            throw std::invalid_argument("Invalid SYMZ pickle payload: unreasonable track count");
        }
        vec<Track<T>> tracks;
        tracks.reserve(static_cast<std::size_t>(track_count));
        for (u64 i = 0; i < track_count; ++i) {
            Track<T> t;
            if (auto rc = read_track(in, t); zpp::bits::failure(rc)) { return rc; }
            tracks.push_back(std::move(t));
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

// Explicit instantiations for all 8 events x 3 units, plus Track and Score x 3 units.
#define SYMUSIC_INST_ZPP_EVENT(E, T)                                \
    template vec<u8>     dump_zpp_event<E<T>>(const E<T>&);         \
    template E<T>        load_zpp_event<E<T>>(std::span<const u8>); \
    template vec<u8>     dump_zpp_event_vec<E<T>>(PyVec<E<T>>&);    \
    template PyVec<E<T>> load_zpp_event_vec<E<T>>(std::span<const u8>);

SYMUSIC_INST_ZPP_EVENT(Note, Tick)
SYMUSIC_INST_ZPP_EVENT(Note, Quarter)
SYMUSIC_INST_ZPP_EVENT(Note, Second)
SYMUSIC_INST_ZPP_EVENT(Pedal, Tick)
SYMUSIC_INST_ZPP_EVENT(Pedal, Quarter)
SYMUSIC_INST_ZPP_EVENT(Pedal, Second)
SYMUSIC_INST_ZPP_EVENT(ControlChange, Tick)
SYMUSIC_INST_ZPP_EVENT(ControlChange, Quarter)
SYMUSIC_INST_ZPP_EVENT(ControlChange, Second)
SYMUSIC_INST_ZPP_EVENT(PitchBend, Tick)
SYMUSIC_INST_ZPP_EVENT(PitchBend, Quarter)
SYMUSIC_INST_ZPP_EVENT(PitchBend, Second)
SYMUSIC_INST_ZPP_EVENT(TimeSignature, Tick)
SYMUSIC_INST_ZPP_EVENT(TimeSignature, Quarter)
SYMUSIC_INST_ZPP_EVENT(TimeSignature, Second)
SYMUSIC_INST_ZPP_EVENT(KeySignature, Tick)
SYMUSIC_INST_ZPP_EVENT(KeySignature, Quarter)
SYMUSIC_INST_ZPP_EVENT(KeySignature, Second)
SYMUSIC_INST_ZPP_EVENT(Tempo, Tick)
SYMUSIC_INST_ZPP_EVENT(Tempo, Quarter)
SYMUSIC_INST_ZPP_EVENT(Tempo, Second)
SYMUSIC_INST_ZPP_EVENT(TextEvent, Tick)
SYMUSIC_INST_ZPP_EVENT(TextEvent, Quarter)
SYMUSIC_INST_ZPP_EVENT(TextEvent, Second)

#undef SYMUSIC_INST_ZPP_EVENT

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
