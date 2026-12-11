#pragma once

#include <concepts>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>

#include <pyvec/pyvec.hpp>

#include "conversion_impl.h"
#include "ops_impl.h"
#include "pianoroll_impl.h"
#include "score_impl.h"
#include "symusic/detail/event_fields.h"
#include "symusic/event.h"
#include "symusic/mtype.h"
#include "symusic/pianoroll.h"
#include "symusic/score.h"
#include "symusic/track.h"
#include "utils.h"

namespace symusic::py {

template<typename T>
using shared = std::shared_ptr<T>;

template<typename T>
using PyVec = pyvec::PyVec<T>;

// These operations run under the GIL, including when callbacks re-enter on another thread.
inline auto& active_list_callbacks() {
    static std::unordered_set<const void*> active;
    return active;
}

inline void check_list_mutation(const void* list) {
    if (active_list_callbacks().contains(list)) {
        throw std::invalid_argument("Cannot structurally mutate list during callback");
    }
}

// Deduplicates planned field updates by address so aliased events or shared PyVecs are never
// double-shifted, while preserving strong exception safety before apply().
template<class V>
class UniqueFieldUpdates : public detail::FieldUpdates<V> {
    std::unordered_set<const V*> seen_;

public:
    void add(V& field, V value) {
        if (seen_.insert(&field).second) { detail::FieldUpdates<V>::add(field, value); }
    }
};

// Copies a PyVec into a contiguous std::vector, using the contiguous storage when available.
template<typename T>
[[nodiscard]] inline vec<T> pyvec_to_vec(PyVec<T>& source) {
    if (const auto span = source.flat_span()) { return vec<T>(span->begin(), span->end()); }
    vec<T> out;
    out.reserve(source.size());
    for (const T& item : source) { out.push_back(item); }
    return out;
}

template<typename T>
[[nodiscard]] inline shared<PyVec<T>> make_pyvec_from_vec(vec<T>&& values) {
    return std::make_shared<PyVec<T>>(std::move(values));
}

template<typename T>
[[nodiscard]] inline shared<PyVec<T>> make_empty_pyvec() {
    return std::make_shared<PyVec<T>>();
}

// Check callback locks across all lists before mutating any, and deduplicate by address so
// shared event lists are sorted only once.
inline void sort_shared_event_lists(auto visit_lists, const SortOrder order) {
    visit_lists([](const auto& list) { check_list_mutation(list.get()); });
    std::unordered_set<const void*> seen;
    visit_lists([&](const auto& list) {
        if (!seen.insert(list.get()).second) { return; }
        using E = typename std::remove_reference_t<decltype(*list)>::value_type;
        static_cast<void>(list->try_flatten());
        list->sort(detail::event_less<E>(order));
    });
}

// Reference-stable Python Track over pyvec v0.2. Only code inside bindings/python/
// names pyvec; core algorithms run directly on PyVec ranges via src/*_impl.h.
template<TType T>
struct Track {
    using ttype = T;
    using unit  = typename T::unit;

    std::string                     name;
    u8                              program = 0;
    bool                            is_drum = false;
    std::optional<u8>               channel = std::nullopt;
    shared<PyVec<Note<T>>>          notes;
    shared<PyVec<ControlChange<T>>> controls;
    shared<PyVec<PitchBend<T>>>     pitch_bends;
    shared<PyVec<TextEvent<T>>>     lyrics;

    Track() :
        notes{make_empty_pyvec<Note<T>>()}, controls{make_empty_pyvec<ControlChange<T>>()},
        pitch_bends{make_empty_pyvec<PitchBend<T>>()}, lyrics{make_empty_pyvec<TextEvent<T>>()} {}

    explicit Track(
        std::string              name,
        const i64                program = 0,
        const bool               is_drum = false,
        const std::optional<i64> channel = std::nullopt
    ) :
        name{std::move(name)}, program{detail::checked_program(program)}, is_drum{is_drum},
        channel{detail::checked_track_channel(channel, is_drum)},
        notes{make_empty_pyvec<Note<T>>()}, controls{make_empty_pyvec<ControlChange<T>>()},
        pitch_bends{make_empty_pyvec<PitchBend<T>>()}, lyrics{make_empty_pyvec<TextEvent<T>>()} {}

    Track(
        std::string                     name,
        const i64                       program,
        const bool                      is_drum,
        shared<PyVec<Note<T>>>          notes,
        shared<PyVec<ControlChange<T>>> controls,
        shared<PyVec<PitchBend<T>>>     pitch_bends,
        shared<PyVec<TextEvent<T>>>     lyrics,
        const std::optional<i64>        channel = std::nullopt
    ) :
        name{std::move(name)}, program{detail::checked_program(program)}, is_drum{is_drum},
        channel{detail::checked_track_channel(channel, is_drum)},
        notes{notes ? std::move(notes) : make_empty_pyvec<Note<T>>()},
        controls{controls ? std::move(controls) : make_empty_pyvec<ControlChange<T>>()},
        pitch_bends{pitch_bends ? std::move(pitch_bends) : make_empty_pyvec<PitchBend<T>>()},
        lyrics{lyrics ? std::move(lyrics) : make_empty_pyvec<TextEvent<T>>()} {}

    [[nodiscard]] static Track from_core(symusic::Track<T>&& core) {
        return Track(
            std::move(core.name),
            core.program,
            core.is_drum,
            make_pyvec_from_vec(std::move(core.notes)),
            make_pyvec_from_vec(std::move(core.controls)),
            make_pyvec_from_vec(std::move(core.pitch_bends)),
            make_pyvec_from_vec(std::move(core.lyrics)),
            core.channel.has_value() ? std::optional<i64>(*core.channel) : std::nullopt
        );
    }

    [[nodiscard]] symusic::Track<T> to_core() const {
        return symusic::Track<T>(
            name,
            static_cast<i64>(program),
            is_drum,
            pyvec_to_vec(*notes),
            pyvec_to_vec(*controls),
            pyvec_to_vec(*pitch_bends),
            pyvec_to_vec(*lyrics),
            channel.has_value() ? std::optional<i64>(*channel) : std::nullopt
        );
    }

    void try_flatten() const {
        static_cast<void>(notes->try_flatten());
        static_cast<void>(controls->try_flatten());
        static_cast<void>(pitch_bends->try_flatten());
        static_cast<void>(lyrics->try_flatten());
    }

    [[nodiscard]] unit start() const { return detail::track_bound<false>(*this).value_or(unit{0}); }

    [[nodiscard]] unit end() const { return detail::track_bound<true>(*this).value_or(unit{0}); }

    [[nodiscard]] bool is_empty() const noexcept { return detail::track_is_empty(*this); }

    [[nodiscard]] vec<Pedal<T>> pedals() const {
        static_cast<void>(controls->try_flatten());
        return detail::derive_pedals<T>(*controls);
    }

    [[nodiscard]] bool operator==(const Track& other) const {
        return detail::track_equal(*this, other);
    }

    void sort(const SortOrder order = SortOrder::Ascending) {
        sort_shared_event_lists(
            [&](auto visit) { detail::visit_track_lists(*this, visit); }, order
        );
    }

    void shift_time(const time_input_t<T> offset) {
        const unit checked = detail::checked_time_input<T>(offset, "offset");
        try_flatten();
        UniqueFieldUpdates<unit> updates;
        detail::visit_track_lists(*this, [&](const auto& list) {
            detail::plan_shift_time<T>(*list, checked, updates);
        });
        updates.apply();
    }

    void shift_pitch(const i64 offset) {
        static_cast<void>(notes->try_flatten());
        UniqueFieldUpdates<i8> updates;
        detail::plan_shift_pitch(*notes, offset, updates);
        updates.apply();
    }

    void shift_velocity(const i64 offset) {
        static_cast<void>(notes->try_flatten());
        UniqueFieldUpdates<i8> updates;
        detail::plan_shift_velocity(*notes, offset, updates);
        updates.apply();
    }

    [[nodiscard]] Track clip(
        const time_input_t<T> start, const time_input_t<T> end, const ClipOptions& opts = {}
    ) const {
        const auto [s, e] = detail::checked_clip_bounds<T>(start, end);
        detail::validate_clip_options(opts);
        try_flatten();
        return from_core(detail::clip_track<T>(*this, s, e, opts));
    }

    [[nodiscard]] Track adjust_time(
        const std::span<const unit> original, const std::span<const unit> target
    ) const {
        detail::validate_adjust_anchors<T>(original, target);
        try_flatten();
        return from_core(detail::adjust_track_time<T>(*this, original, target));
    }

    [[nodiscard]] TrackPianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>
    {
        static_cast<void>(notes->try_flatten());
        return detail::build_track_pianoroll(*notes, opts);
    }
};

template<TType T>
[[nodiscard]] inline auto track_less(const SortOrder order) noexcept {
    return [order](const Track<T>& lhs, const Track<T>& rhs) noexcept {
        if (order == SortOrder::Descending) {
            return detail::track_sort_key(rhs.is_drum, rhs.program, rhs.name, rhs.notes->size())
                   < detail::track_sort_key(lhs.is_drum, lhs.program, lhs.name, lhs.notes->size());
        }
        return detail::track_sort_key(lhs.is_drum, lhs.program, lhs.name, lhs.notes->size())
               < detail::track_sort_key(rhs.is_drum, rhs.program, rhs.name, rhs.notes->size());
    };
}

// Reference-stable Python Score over pyvec v0.2.
template<TType T>
struct Score {
    using ttype = T;
    using unit  = typename T::unit;

    i32                             tpq = 960;
    shared<PyVec<Track<T>>>         tracks;
    shared<PyVec<TimeSignature<T>>> time_signatures;
    shared<PyVec<KeySignature<T>>>  key_signatures;
    shared<PyVec<Tempo<T>>>         tempos;
    shared<PyVec<TextEvent<T>>>     markers;

    Score() :
        tracks{make_empty_pyvec<Track<T>>()}, time_signatures{make_empty_pyvec<TimeSignature<T>>()},
        key_signatures{make_empty_pyvec<KeySignature<T>>()}, tempos{make_empty_pyvec<Tempo<T>>()},
        markers{make_empty_pyvec<TextEvent<T>>()} {}

    explicit Score(const i64 tpq_in) :
        tpq{detail::checked_tpq(tpq_in)}, tracks{make_empty_pyvec<Track<T>>()},
        time_signatures{make_empty_pyvec<TimeSignature<T>>()},
        key_signatures{make_empty_pyvec<KeySignature<T>>()}, tempos{make_empty_pyvec<Tempo<T>>()},
        markers{make_empty_pyvec<TextEvent<T>>()} {}

    Score(
        const i64                       tpq_in,
        shared<PyVec<Track<T>>>         tracks_in,
        shared<PyVec<TimeSignature<T>>> ts_in,
        shared<PyVec<KeySignature<T>>>  ks_in,
        shared<PyVec<Tempo<T>>>         tempos_in,
        shared<PyVec<TextEvent<T>>>     markers_in
    ) :
        tpq{detail::checked_tpq(tpq_in)},
        tracks{tracks_in ? std::move(tracks_in) : make_empty_pyvec<Track<T>>()},
        time_signatures{ts_in ? std::move(ts_in) : make_empty_pyvec<TimeSignature<T>>()},
        key_signatures{ks_in ? std::move(ks_in) : make_empty_pyvec<KeySignature<T>>()},
        tempos{tempos_in ? std::move(tempos_in) : make_empty_pyvec<Tempo<T>>()},
        markers{markers_in ? std::move(markers_in) : make_empty_pyvec<TextEvent<T>>()} {}

    [[nodiscard]] static Score from_core(symusic::Score<T>&& core) {
        vec<Track<T>> tracks;
        tracks.reserve(core.tracks.size());
        for (auto& track : core.tracks) { tracks.push_back(Track<T>::from_core(std::move(track))); }
        return Score(
            core.tpq(),
            make_pyvec_from_vec(std::move(tracks)),
            make_pyvec_from_vec(std::move(core.time_signatures)),
            make_pyvec_from_vec(std::move(core.key_signatures)),
            make_pyvec_from_vec(std::move(core.tempos)),
            make_pyvec_from_vec(std::move(core.markers))
        );
    }

    [[nodiscard]] symusic::Score<T> to_core() const {
        try_flatten();
        vec<symusic::Track<T>> core_tracks;
        core_tracks.reserve(tracks->size());
        for (const Track<T>& t : *tracks) { core_tracks.push_back(t.to_core()); }
        return symusic::Score<T>(
            static_cast<i64>(tpq),
            std::move(core_tracks),
            pyvec_to_vec(*time_signatures),
            pyvec_to_vec(*key_signatures),
            pyvec_to_vec(*tempos),
            pyvec_to_vec(*markers)
        );
    }

    void try_flatten() const {
        static_cast<void>(tracks->try_flatten());
        for (const Track<T>& track : *tracks) { track.try_flatten(); }
        static_cast<void>(time_signatures->try_flatten());
        static_cast<void>(key_signatures->try_flatten());
        static_cast<void>(tempos->try_flatten());
        static_cast<void>(markers->try_flatten());
    }

    [[nodiscard]] unit start() const { return detail::score_bound<false>(*this); }

    [[nodiscard]] unit end() const { return detail::score_bound<true>(*this); }

    [[nodiscard]] std::size_t note_count() const noexcept {
        return detail::score_note_count(*this);
    }

    [[nodiscard]] std::size_t track_count() const noexcept { return tracks->size(); }

    [[nodiscard]] bool is_empty() const noexcept { return detail::score_is_empty(*this); }

    [[nodiscard]] vec<unit> beats(const time_input_t<T> start_in = 0) const {
        static_cast<void>(time_signatures->try_flatten());
        static_cast<void>(tempos->try_flatten());
        return detail::score_beats(*this, tpq, start_in, false);
    }

    [[nodiscard]] vec<unit> downbeats(const time_input_t<T> start_in = 0) const {
        static_cast<void>(time_signatures->try_flatten());
        static_cast<void>(tempos->try_flatten());
        return detail::score_beats(*this, tpq, start_in, true);
    }

    [[nodiscard]] bool operator==(const Score& other) const {
        return detail::score_equal(*this, other, tpq, other.tpq);
    }

    // Sorts every unique contained event list once while keeping tracks in order.
    void sort(const SortOrder order = SortOrder::Ascending) {
        sort_shared_event_lists(
            [&](auto visit) { detail::visit_score_lists(*this, visit); }, order
        );
    }

    void shift_time(const time_input_t<T> offset) {
        const unit checked = detail::checked_time_input<T>(offset, "offset");
        try_flatten();
        UniqueFieldUpdates<unit> updates;
        detail::visit_score_lists(*this, [&](const auto& list) {
            detail::plan_shift_time<T>(*list, checked, updates);
        });
        updates.apply();
    }

    void shift_pitch(const i64 offset) {
        static_cast<void>(tracks->try_flatten());
        UniqueFieldUpdates<i8> updates;
        for (Track<T>& track : *tracks) {
            static_cast<void>(track.notes->try_flatten());
            detail::plan_shift_pitch(*track.notes, offset, updates);
        }
        updates.apply();
    }

    void shift_velocity(const i64 offset) {
        static_cast<void>(tracks->try_flatten());
        UniqueFieldUpdates<i8> updates;
        for (Track<T>& track : *tracks) {
            static_cast<void>(track.notes->try_flatten());
            detail::plan_shift_velocity(*track.notes, offset, updates);
        }
        updates.apply();
    }

    [[nodiscard]] Score clip(
        const time_input_t<T> start_in, const time_input_t<T> end_in, const ClipOptions& opts = {}
    ) const {
        try_flatten();
        return from_core(detail::clip_score<T>(*this, tpq, start_in, end_in, opts));
    }

    [[nodiscard]] Score adjust_time(
        const std::span<const unit> original, const std::span<const unit> target
    ) const {
        try_flatten();
        return from_core(detail::adjust_score_time<T>(*this, tpq, original, target));
    }

    template<TType To>
    [[nodiscard]] Score<To> to(const time_input_t<To> min_duration = 0) const {
        try_flatten();
        return Score<To>::from_core(detail::convert_score_units<To, T>(*this, tpq, min_duration));
    }

    [[nodiscard]] Score<Tick> resample(const i64 target_tpq_in, const i64 min_duration = 0) const {
        try_flatten();
        return Score<Tick>::from_core(
            detail::resample_score<T>(*this, tpq, target_tpq_in, min_duration)
        );
    }

    [[nodiscard]] ScorePianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>
    {
        static_cast<void>(tracks->try_flatten());
        for (const Track<Tick>& track : *tracks) { static_cast<void>(track.notes->try_flatten()); }
        return detail::build_score_pianoroll(
            *tracks,
            [](const Track<Tick>& track) -> const PyVec<Note<Tick>>& { return *track.notes; },
            opts
        );
    }
};

}   // namespace symusic::py
