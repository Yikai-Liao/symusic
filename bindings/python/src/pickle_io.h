#pragma once

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include <nanobind/nanobind.h>

#include "py_model.h"
#include "unit_value.h"
#include "utils.h"

namespace symusic::py {

namespace detail_pickle {

// Private in-memory Python pickle envelope (same-version multiprocessing/cache use only).
inline constexpr std::array<u8, 4> MAGIC{0x89, 'S', 'P', 'K'};
inline constexpr u8                FORMAT_VERSION   = 1;
inline constexpr u8                FIRST_EVENT_KIND = 3;

enum class WireUnit : u8 { Tick = 0, Quarter = 1, Second = 2 };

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

template<TType T>
inline constexpr WireUnit WIRE_UNIT = std::same_as<T, Tick> ?
                                          WireUnit::Tick :
                                          (std::same_as<T, Quarter> ? WireUnit::Quarter : WireUnit::Second);

template<TimeEvent E>
inline constexpr RootKind EVENT_KIND = []<std::size_t... I>(std::index_sequence<I...>) {
    using Kinds = EventKinds<typename E::ttype>;
    u8 idx      = 0;
    static_cast<void>(
        ((std::same_as<E, std::tuple_element_t<I, Kinds>> && (idx = static_cast<u8>(I), true)) || ...)
    );
    return static_cast<RootKind>(FIRST_EVENT_KIND + idx);
}(std::make_index_sequence<std::tuple_size_v<EventKinds<Tick>>>{});

struct Writer {
    vec<u8> buf;

    Writer(const RootKind kind, const WireUnit unit) {
        buf.reserve(64);
        buf.insert(buf.end(), MAGIC.begin(), MAGIC.end());
        buf.push_back(FORMAT_VERSION);
        buf.push_back(static_cast<u8>(kind));
        buf.push_back(static_cast<u8>(unit));
        buf.push_back(0);
    }

    template<typename V>
    void pod(const V val) {
        if constexpr (std::same_as<V, f32>) {
            pod(std::bit_cast<u32>(val));
        } else if constexpr (std::same_as<V, bool>) {
            buf.push_back(val ? u8{1} : u8{0});
        } else {
            using U = std::make_unsigned_t<V>;
            U u     = static_cast<U>(val);
            for (std::size_t b = 0; b < sizeof(V); ++b) {
                buf.push_back(static_cast<u8>((u >> (b * 8)) & U{0xFF}));
            }
        }
    }

    void str(const std::string_view s) {
        if (!symusic::detail::is_valid_utf8(s)) {
            throw std::invalid_argument("pickle text must be valid UTF-8");
        }
        pod<u64>(static_cast<u64>(s.size()));
        const auto* p = reinterpret_cast<const u8*>(s.data());
        buf.insert(buf.end(), p, p + s.size());
    }

    template<TimeEvent E, std::size_t I>
    void write_field(const symusic::detail::EventField<E, I>& val) {
        if constexpr (std::same_as<symusic::detail::EventField<E, I>, std::string>) {
            str(val);
        } else {
            pod(symusic::detail::checked_event_field<E, I>(val));
        }
    }

    template<TimeEvent E>
    void events(PyVec<E>& list) {
        static_cast<void>(list.try_flatten());
        pod<u64>(static_cast<u64>(list.size()));
        for (const E& ev : std::as_const(list)) {
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (write_field<E, I>(ev.*std::get<I>(symusic::detail::event_fields<E>).second), ...);
            }(std::make_index_sequence<symusic::detail::event_field_count<E>>{});
        }
    }

    template<TType T>
    void track(const Track<T>& tr) {
        str(tr.name);
        pod<u8>(symusic::detail::checked_program(tr.program));
        pod<bool>(tr.is_drum);
        const auto ch = symusic::detail::checked_stored_track_channel(tr.channel, tr.is_drum);
        pod<u8>(ch.value_or(u8{0xFF}));
        events(*tr.notes);
        events(*tr.controls);
        events(*tr.pitch_bends);
        events(*tr.lyrics);
    }

    template<TType T>
    void track_list(PyVec<Track<T>>& list) {
        static_cast<void>(list.try_flatten());
        pod<u64>(static_cast<u64>(list.size()));
        for (const Track<T>& tr : std::as_const(list)) { track(tr); }
    }

    template<TType T>
    void score(const Score<T>& sc) {
        pod<i32>(symusic::detail::checked_tpq(sc.tpq));
        events(*sc.tempos);
        events(*sc.time_signatures);
        events(*sc.key_signatures);
        events(*sc.markers);
        track_list(*sc.tracks);
    }
};

struct Reader {
    std::span<const u8> data;
    std::size_t         pos = 0;

    [[nodiscard]] std::size_t remaining() const noexcept { return data.size() - pos; }

    template<typename V>
    [[nodiscard]] V pod() {
        if constexpr (std::same_as<V, f32>) {
            return std::bit_cast<f32>(pod<u32>());
        } else if constexpr (std::same_as<V, bool>) {
            const u8 b = pod<u8>();
            if (b > 1) { throw std::invalid_argument("Invalid bool byte in pickle state"); }
            return b != 0;
        } else {
            if (remaining() < sizeof(V)) {
                throw std::invalid_argument("Truncated pickle state");
            }
            using U = std::make_unsigned_t<V>;
            U u     = 0;
            for (std::size_t b = 0; b < sizeof(V); ++b) {
                u |= static_cast<U>(data[pos + b]) << (b * 8);
            }
            pos += sizeof(V);
            return static_cast<V>(u);
        }
    }

    [[nodiscard]] std::string str() {
        const u64 len = pod<u64>();
        if (len > remaining()) { throw std::invalid_argument("Truncated string in pickle state"); }
        const std::string_view sv(
            reinterpret_cast<const char*>(data.data() + pos), static_cast<std::size_t>(len)
        );
        pos += static_cast<std::size_t>(len);
        if (!symusic::detail::is_valid_utf8(sv)) {
            throw std::invalid_argument("Invalid UTF-8 in pickle state");
        }
        return std::string(sv);
    }

    template<TimeEvent E, std::size_t I>
    [[nodiscard]] symusic::detail::EventField<E, I> read_field() {
        using Field = symusic::detail::EventField<E, I>;
        if constexpr (std::same_as<Field, std::string>) {
            return str();
        } else if constexpr (std::same_as<Field, bool>) {
            return pod<bool>();
        } else {
            return symusic::detail::checked_event_field<E, I>(pod<Field>());
        }
    }

    template<TimeEvent E>
    [[nodiscard]] shared<PyVec<E>> events() {
        const u64             n64     = pod<u64>();
        constexpr std::size_t MIN_ROW = sizeof(typename E::unit) + 1;
        if (n64 > remaining() / MIN_ROW) {
            throw std::invalid_argument("events count in pickle state does not fit buffer");
        }
        const auto n = static_cast<std::size_t>(n64);
        vec<E>     out;
        out.reserve(n);
        for (std::size_t r = 0; r < n; ++r) {
            out.push_back([&]<std::size_t... I>(std::index_sequence<I...>) {
                std::tuple<symusic::detail::EventField<E, I>...> row{read_field<E, I>()...};
                return symusic::detail::make_event_from_validated<E>(std::move(std::get<I>(row))...);
            }(std::make_index_sequence<symusic::detail::event_field_count<E>>{}));
        }
        return make_pyvec_from_vec(std::move(out));
    }

    template<TType T>
    [[nodiscard]] Track<T> track() {
        std::string name    = str();
        const u8    prog    = symusic::detail::checked_program(pod<u8>());
        const bool               is_drum = pod<bool>();
        const u8                 raw_ch  = pod<u8>();
        const std::optional<i64> ch      = (raw_ch == 0xFFu)
                                               ? std::nullopt
                                               : std::optional<i64>(
                                                     *symusic::detail::checked_track_channel(raw_ch, is_drum)
                                                 );
        auto notes = events<Note<T>>();
        auto cc    = events<ControlChange<T>>();
        auto pb    = events<PitchBend<T>>();
        auto lyr   = events<TextEvent<T>>();
        return Track<T>(
            std::move(name), prog, is_drum, std::move(notes), std::move(cc), std::move(pb), std::move(lyr), ch
        );
    }

    template<TType T>
    [[nodiscard]] shared<PyVec<Track<T>>> track_list() {
        const u64 n64 = pod<u64>();
        // Each track encodes name_len(8) + program(1) + is_drum(1) + 4 counts(32) >= 42 bytes.
        if (n64 > remaining() / 43) {
            throw std::invalid_argument("track count in pickle state does not fit buffer");
        }
        const auto    n = static_cast<std::size_t>(n64);
        vec<Track<T>> out;
        out.reserve(n);
        for (std::size_t i = 0; i < n; ++i) { out.push_back(track<T>()); }
        return make_pyvec_from_vec(std::move(out));
    }

    template<TType T>
    [[nodiscard]] Score<T> score() {
        const i32 tpq = symusic::detail::checked_tpq(pod<i32>());
        auto      tm  = events<Tempo<T>>();
        auto      ts  = events<TimeSignature<T>>();
        auto      ks  = events<KeySignature<T>>();
        auto      mk  = events<TextEvent<T>>();
        auto      tr  = track_list<T>();
        return Score<T>(tpq, std::move(tr), std::move(ts), std::move(ks), std::move(tm), std::move(mk));
    }

    void finish() const {
        if (pos != data.size()) {
            throw std::invalid_argument("Trailing bytes in pickle state");
        }
    }
};

template<typename Fn>
decltype(auto) with_pickle_reader(nb::handle state, const std::optional<RootKind> expected, Fn&& fn) {
    if (nb::isinstance<nb::tuple>(state)) {
        throw std::invalid_argument("incompatible pickle state");
    }
    struct Guard {
        Py_buffer view{};
        bool      active = false;
        ~Guard() {
            if (active) { PyBuffer_Release(&view); }
        }
    } guard;

    std::span<const u8> span;
    if (nb::isinstance<nb::bytes>(state)) {
        auto b = nb::cast<nb::bytes>(state);
        span   = {reinterpret_cast<const u8*>(b.c_str()), b.size()};
    } else {
        if (PyObject_GetBuffer(state.ptr(), &guard.view, PyBUF_SIMPLE) != 0) {
            nb::raise_python_error();
        }
        guard.active = true;
        span = {static_cast<const u8*>(guard.view.buf), static_cast<std::size_t>(guard.view.len)};
    }

    if (span.size() < 8 || !std::equal(MAGIC.begin(), MAGIC.end(), span.begin())) {
        throw std::invalid_argument("Invalid pickle state magic");
    }
    if (span[4] != FORMAT_VERSION) {
        throw std::invalid_argument(
            "Unsupported pickle state version: expected "
            + std::to_string(FORMAT_VERSION) + ", got " + std::to_string(span[4])
        );
    }
    if (span[7] != 0) { throw std::invalid_argument("Non-zero reserved byte in pickle header"); }
    const auto kind = static_cast<RootKind>(span[5]);
    if (expected.has_value() && kind != *expected) {
        throw std::invalid_argument("Pickle state root kind mismatch");
    }
    Reader reader{span, 8};
    switch (span[6]) {
    case 0: return fn(reader, kind, Tick{});
    case 1: return fn(reader, kind, Quarter{});
    case 2: return fn(reader, kind, Second{});
    default: throw std::invalid_argument("Invalid time unit in pickle state");
    }
}

}   // namespace detail_pickle

[[nodiscard]] inline nb::bytes encode_py_score_pickle(const ScoreValue& self) {
    return self.visit([](const auto& ptr) {
        using T = UnitOf<decltype(ptr)>;
        detail_pickle::Writer w(detail_pickle::RootKind::Score, detail_pickle::WIRE_UNIT<T>);
        w.score(*ptr);
        return python_bytes(w.buf);
    });
}

[[nodiscard]] inline ScoreValue decode_py_score_pickle(nb::handle state) {
    return detail_pickle::with_pickle_reader(
        state, detail_pickle::RootKind::Score, [](auto& r, auto, auto unit_tag) -> ScoreValue {
            using T = decltype(unit_tag);
            auto sc = r.template score<T>();
            r.finish();
            return ScoreValue(std::make_shared<Score<T>>(std::move(sc)));
        }
    );
}

[[nodiscard]] inline nb::bytes encode_py_track_pickle(const TrackValue& self) {
    return self.visit([](const auto& ptr) {
        using T = UnitOf<decltype(ptr)>;
        detail_pickle::Writer w(detail_pickle::RootKind::Track, detail_pickle::WIRE_UNIT<T>);
        w.track(*ptr);
        return python_bytes(w.buf);
    });
}

[[nodiscard]] inline TrackValue decode_py_track_pickle(nb::handle state) {
    return detail_pickle::with_pickle_reader(
        state, detail_pickle::RootKind::Track, [](auto& r, auto, auto unit_tag) -> TrackValue {
            using T = decltype(unit_tag);
            auto tr = r.template track<T>();
            r.finish();
            return TrackValue(std::make_shared<Track<T>>(std::move(tr)));
        }
    );
}

[[nodiscard]] inline nb::bytes encode_py_track_list_pickle(const TrackListValue& self) {
    return self.visit([](const auto& ptr) {
        using T = UnitOf<decltype(ptr)>;
        detail_pickle::Writer w(detail_pickle::RootKind::TrackList, detail_pickle::WIRE_UNIT<T>);
        w.track_list(*ptr);
        return python_bytes(w.buf);
    });
}

[[nodiscard]] inline TrackListValue decode_py_track_list_pickle(nb::handle state) {
    return detail_pickle::with_pickle_reader(
        state,
        detail_pickle::RootKind::TrackList,
        [](auto& r, auto, auto unit_tag) -> TrackListValue {
            using T  = decltype(unit_tag);
            auto lst = r.template track_list<T>();
            r.finish();
            return TrackListValue(std::move(lst));
        }
    );
}

[[nodiscard]] inline nb::bytes encode_py_event_list_pickle(const EventListValue& self) {
    return self.visit([](const auto& ptr) {
        using E = ElementOf<decltype(ptr)>;
        using T = typename E::ttype;
        detail_pickle::Writer w(detail_pickle::EVENT_KIND<E>, detail_pickle::WIRE_UNIT<T>);
        w.events(*ptr);
        return python_bytes(w.buf);
    });
}

[[nodiscard]] inline EventListValue decode_py_event_list_pickle(nb::handle state) {
    return detail_pickle::with_pickle_reader(
        state, std::nullopt, [](auto& r, const detail_pickle::RootKind kind, auto unit_tag) -> EventListValue {
            using T   = decltype(unit_tag);
            auto read = [&]<TimeEvent E>() -> EventListValue {
                auto lst = r.template events<E>();
                r.finish();
                return EventListValue(std::move(lst));
            };
            using RK = detail_pickle::RootKind;
            switch (kind) {
            case RK::Note: return read.template operator()<Note<T>>();
            case RK::ControlChange: return read.template operator()<ControlChange<T>>();
            case RK::PitchBend: return read.template operator()<PitchBend<T>>();
            case RK::Tempo: return read.template operator()<Tempo<T>>();
            case RK::TimeSignature: return read.template operator()<TimeSignature<T>>();
            case RK::KeySignature: return read.template operator()<KeySignature<T>>();
            case RK::Pedal: return read.template operator()<Pedal<T>>();
            case RK::TextEvent: return read.template operator()<TextEvent<T>>();
            default: throw std::invalid_argument("Pickle state is not an EventList");
            }
        }
    );
}

}   // namespace symusic::py
