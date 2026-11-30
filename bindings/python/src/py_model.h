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

// Copies a PyVec into a contiguous std::vector, calling try_flatten() first so
// unshared promoted storage flattens back before a linear copy.
template<typename T>
[[nodiscard]] inline vec<T> pyvec_to_vec(PyVec<T>& source) {
    static_cast<void>(source.try_flatten());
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

// Reference-stable Python Track over pyvec v0.2. Only code inside bindings/python/
// names pyvec; core algorithms run directly on PyVec ranges via src/*_impl.h.
template<TType T>
struct Track {
    using ttype = T;
    using unit  = typename T::unit;

    std::string                     name;
    u8                              program = 0;
    bool                            is_drum = false;
    shared<PyVec<Note<T>>>          notes;
    shared<PyVec<ControlChange<T>>> controls;
    shared<PyVec<PitchBend<T>>>     pitch_bends;
    shared<PyVec<TextEvent<T>>>     lyrics;

    Track() :
        notes{make_empty_pyvec<Note<T>>()}, controls{make_empty_pyvec<ControlChange<T>>()},
        pitch_bends{make_empty_pyvec<PitchBend<T>>()}, lyrics{make_empty_pyvec<TextEvent<T>>()} {}

    explicit Track(std::string name, const i64 program = 0, const bool is_drum = false) :
        name{std::move(name)}, program{detail::checked_int_range<u8>(program, 0, 127, "program")},
        is_drum{is_drum}, notes{make_empty_pyvec<Note<T>>()},
        controls{make_empty_pyvec<ControlChange<T>>()},
        pitch_bends{make_empty_pyvec<PitchBend<T>>()}, lyrics{make_empty_pyvec<TextEvent<T>>()} {}

    Track(
        std::string                     name,
        const i64                       program,
        const bool                      is_drum,
        shared<PyVec<Note<T>>>          notes,
        shared<PyVec<ControlChange<T>>> controls,
        shared<PyVec<PitchBend<T>>>     pitch_bends,
        shared<PyVec<TextEvent<T>>>     lyrics
    ) :
        name{std::move(name)}, program{detail::checked_int_range<u8>(program, 0, 127, "program")},
        is_drum{is_drum}, notes{notes ? std::move(notes) : make_empty_pyvec<Note<T>>()},
        controls{controls ? std::move(controls) : make_empty_pyvec<ControlChange<T>>()},
        pitch_bends{pitch_bends ? std::move(pitch_bends) : make_empty_pyvec<PitchBend<T>>()},
        lyrics{lyrics ? std::move(lyrics) : make_empty_pyvec<TextEvent<T>>()} {}

    [[nodiscard]] static Track from_core(symusic::Track<T>&& core) {
        Track out;
        out.name        = std::move(core.name);
        out.program     = core.program;
        out.is_drum     = core.is_drum;
        out.notes       = make_pyvec_from_vec(std::move(core.notes));
        out.controls    = make_pyvec_from_vec(std::move(core.controls));
        out.pitch_bends = make_pyvec_from_vec(std::move(core.pitch_bends));
        out.lyrics      = make_pyvec_from_vec(std::move(core.lyrics));
        return out;
    }

    [[nodiscard]] symusic::Track<T> to_core() const {
        return symusic::Track<T>(
            name,
            static_cast<i64>(program),
            is_drum,
            pyvec_to_vec(*notes),
            pyvec_to_vec(*controls),
            pyvec_to_vec(*pitch_bends),
            pyvec_to_vec(*lyrics)
        );
    }

    void try_flatten() const {
        static_cast<void>(notes->try_flatten());
        static_cast<void>(controls->try_flatten());
        static_cast<void>(pitch_bends->try_flatten());
        static_cast<void>(lyrics->try_flatten());
    }

    [[nodiscard]] unit start() const {
        std::optional<unit> earliest;
        const auto          merge = [&](const std::optional<unit> candidate) {
            if (candidate.has_value() && (!earliest.has_value() || *candidate < *earliest)) {
                earliest = *candidate;
            }
        };
        merge(detail::events_start<Note<T>>(*notes));
        merge(detail::events_start<ControlChange<T>>(*controls));
        merge(detail::events_start<PitchBend<T>>(*pitch_bends));
        merge(detail::events_start<TextEvent<T>>(*lyrics));
        return earliest.value_or(unit{0});
    }

    [[nodiscard]] unit end() const {
        std::optional<unit> latest;
        const auto          merge = [&](const std::optional<unit> candidate) {
            if (candidate.has_value() && (!latest.has_value() || *candidate > *latest)) {
                latest = *candidate;
            }
        };
        merge(detail::events_end<Note<T>>(*notes));
        merge(detail::events_end<ControlChange<T>>(*controls));
        merge(detail::events_end<PitchBend<T>>(*pitch_bends));
        merge(detail::events_end<TextEvent<T>>(*lyrics));
        return latest.value_or(unit{0});
    }

    [[nodiscard]] bool is_empty() const noexcept {
        return notes->empty() && controls->empty() && pitch_bends->empty() && lyrics->empty();
    }

    [[nodiscard]] vec<Pedal<T>> pedals() const {
        static_cast<void>(controls->try_flatten());
        return detail::derive_pedals<T>(*controls);
    }

    [[nodiscard]] bool operator==(const Track& other) const {
        const auto eq_list = [](const auto& a, const auto& b) { return a == b || *a == *b; };
        return name == other.name && program == other.program && is_drum == other.is_drum
               && eq_list(notes, other.notes) && eq_list(controls, other.controls)
               && eq_list(pitch_bends, other.pitch_bends) && eq_list(lyrics, other.lyrics);
    }

    void sort(const SortOrder order = SortOrder::Ascending) {
        try_flatten();
        notes->sort(detail::event_less<Note<T>>(order));
        controls->sort(detail::event_less<ControlChange<T>>(order));
        pitch_bends->sort(detail::event_less<PitchBend<T>>(order));
        lyrics->sort(detail::event_less<TextEvent<T>>(order));
    }

    void shift_time(const time_input_t<T> offset) {
        const unit checked = detail::checked_time_input<T>(offset, "offset");
        try_flatten();
        detail::UniqueFieldUpdates<unit> updates;
        detail::plan_shift_time<T>(*notes, checked, updates);
        detail::plan_shift_time<T>(*controls, checked, updates);
        detail::plan_shift_time<T>(*pitch_bends, checked, updates);
        detail::plan_shift_time<T>(*lyrics, checked, updates);
        updates.apply();
    }

    void shift_pitch(const i64 offset) {
        static_cast<void>(notes->try_flatten());
        detail::UniqueFieldUpdates<i8> updates;
        detail::plan_shift_pitch(*notes, offset, updates);
        updates.apply();
    }

    void shift_velocity(const i64 offset) {
        static_cast<void>(notes->try_flatten());
        detail::UniqueFieldUpdates<i8> updates;
        detail::plan_shift_velocity(*notes, offset, updates);
        updates.apply();
    }

    [[nodiscard]] Track clip(
        const time_input_t<T> start, const time_input_t<T> end, const ClipOptions& opts = {}
    ) const {
        const auto [s, e] = detail::checked_clip_bounds<T>(start, end);
        try_flatten();
        Track result(name, static_cast<i64>(program), is_drum);
        result.notes = make_pyvec_from_vec(detail::clip_notes<T>(*notes, s, e, opts));
        result.controls
            = make_pyvec_from_vec(detail::clip_point_events<ControlChange<T>>(*controls, s, e));
        result.pitch_bends
            = make_pyvec_from_vec(detail::clip_point_events<PitchBend<T>>(*pitch_bends, s, e));
        result.lyrics = make_pyvec_from_vec(detail::clip_point_events<TextEvent<T>>(*lyrics, s, e));
        return result;
    }

    [[nodiscard]] Track adjust_time(
        const std::span<const unit> original, const std::span<const unit> target
    ) const {
        detail::validate_adjust_anchors<T>(original, target);
        try_flatten();
        Track result(name, static_cast<i64>(program), is_drum);
        result.notes
            = make_pyvec_from_vec(detail::adjust_time_events<Note<T>>(*notes, original, target));
        result.controls = make_pyvec_from_vec(
            detail::adjust_time_events<ControlChange<T>>(*controls, original, target)
        );
        result.pitch_bends = make_pyvec_from_vec(
            detail::adjust_time_events<PitchBend<T>>(*pitch_bends, original, target)
        );
        result.lyrics = make_pyvec_from_vec(
            detail::adjust_time_events<TextEvent<T>>(*lyrics, original, target)
        );
        return result;
    }

    [[nodiscard]] TrackPianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>
    {
        static_cast<void>(notes->try_flatten());
        return detail::build_track_pianoroll(*notes, opts);
    }
};

template<TType T>
[[nodiscard]] inline auto track_sort_key(const Track<T>& track) noexcept {
    return std::tuple<bool, u8, std::string_view, std::size_t>{
        track.is_drum, track.program, track.name, track.notes->size()
    };
}

template<TType T>
[[nodiscard]] inline auto track_less(const SortOrder order) noexcept {
    return [order](const Track<T>& lhs, const Track<T>& rhs) noexcept {
        if (order == SortOrder::Descending) { return track_sort_key(rhs) < track_sort_key(lhs); }
        return track_sort_key(lhs) < track_sort_key(rhs);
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
        tpq{detail::checked_int_range<i32>(tpq_in, 1, std::numeric_limits<i32>::max(), "tpq")},
        tracks{make_empty_pyvec<Track<T>>()}, time_signatures{make_empty_pyvec<TimeSignature<T>>()},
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
        tpq{detail::checked_int_range<i32>(tpq_in, 1, std::numeric_limits<i32>::max(), "tpq")},
        tracks{tracks_in ? std::move(tracks_in) : make_empty_pyvec<Track<T>>()},
        time_signatures{ts_in ? std::move(ts_in) : make_empty_pyvec<TimeSignature<T>>()},
        key_signatures{ks_in ? std::move(ks_in) : make_empty_pyvec<KeySignature<T>>()},
        tempos{tempos_in ? std::move(tempos_in) : make_empty_pyvec<Tempo<T>>()},
        markers{markers_in ? std::move(markers_in) : make_empty_pyvec<TextEvent<T>>()} {}

    [[nodiscard]] static Score from_core(symusic::Score<T>&& core) {
        Score         out(core.tpq());
        vec<Track<T>> py_tracks;
        py_tracks.reserve(core.tracks.size());
        for (symusic::Track<T>& t : core.tracks) {
            py_tracks.push_back(Track<T>::from_core(std::move(t)));
        }
        out.tracks          = make_pyvec_from_vec(std::move(py_tracks));
        out.time_signatures = make_pyvec_from_vec(std::move(core.time_signatures));
        out.key_signatures  = make_pyvec_from_vec(std::move(core.key_signatures));
        out.tempos          = make_pyvec_from_vec(std::move(core.tempos));
        out.markers         = make_pyvec_from_vec(std::move(core.markers));
        return out;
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

    [[nodiscard]] unit start() const {
        std::optional<unit> earliest;
        const auto          merge = [&](const std::optional<unit> candidate) {
            if (candidate.has_value() && (!earliest.has_value() || *candidate < *earliest)) {
                earliest = *candidate;
            }
        };
        for (const Track<T>& track : *tracks) {
            if (!track.is_empty()) { merge(track.start()); }
        }
        merge(detail::events_start<TimeSignature<T>>(*time_signatures));
        merge(detail::events_start<KeySignature<T>>(*key_signatures));
        merge(detail::events_start<Tempo<T>>(*tempos));
        merge(detail::events_start<TextEvent<T>>(*markers));
        return earliest.value_or(unit{0});
    }

    [[nodiscard]] unit end() const {
        std::optional<unit> latest;
        const auto          merge = [&](const std::optional<unit> candidate) {
            if (candidate.has_value() && (!latest.has_value() || *candidate > *latest)) {
                latest = *candidate;
            }
        };
        for (const Track<T>& track : *tracks) {
            if (!track.is_empty()) { merge(track.end()); }
        }
        merge(detail::events_end<TimeSignature<T>>(*time_signatures));
        merge(detail::events_end<KeySignature<T>>(*key_signatures));
        merge(detail::events_end<Tempo<T>>(*tempos));
        merge(detail::events_end<TextEvent<T>>(*markers));
        return latest.value_or(unit{0});
    }

    [[nodiscard]] std::size_t note_count() const noexcept {
        std::size_t total = 0;
        for (const Track<T>& track : *tracks) { total += track.notes->size(); }
        return total;
    }

    [[nodiscard]] std::size_t track_count() const noexcept { return tracks->size(); }

    [[nodiscard]] bool is_empty() const noexcept {
        if (!time_signatures->empty() || !key_signatures->empty() || !tempos->empty()
            || !markers->empty()) {
            return false;
        }
        for (const Track<T>& track : *tracks) {
            if (!track.is_empty()) { return false; }
        }
        return true;
    }

    [[nodiscard]] vec<unit> beats(const time_input_t<T> start_in = 0) const {
        static_cast<void>(time_signatures->try_flatten());
        static_cast<void>(tempos->try_flatten());
        const bool empty = is_empty();
        return detail::compute_beats_or_downbeats<T>(
            tpq, empty, empty ? unit{0} : end(), *time_signatures, *tempos, start_in, false
        );
    }

    [[nodiscard]] vec<unit> downbeats(const time_input_t<T> start_in = 0) const {
        static_cast<void>(time_signatures->try_flatten());
        static_cast<void>(tempos->try_flatten());
        const bool empty = is_empty();
        return detail::compute_beats_or_downbeats<T>(
            tpq, empty, empty ? unit{0} : end(), *time_signatures, *tempos, start_in, true
        );
    }

    [[nodiscard]] bool operator==(const Score& other) const {
        const auto eq_list = [](const auto& a, const auto& b) { return a == b || *a == *b; };
        return tpq == other.tpq && eq_list(tracks, other.tracks)
               && eq_list(time_signatures, other.time_signatures)
               && eq_list(key_signatures, other.key_signatures) && eq_list(tempos, other.tempos)
               && eq_list(markers, other.markers);
    }

    // Sorts every unique contained event list once while keeping tracks in order.
    void sort(const SortOrder order = SortOrder::Ascending) {
        std::unordered_set<const void*> seen;
        const auto                      sort_once = [&]<TimeEvent E>(const shared<PyVec<E>>& list) {
            if (seen.insert(list.get()).second) {
                static_cast<void>(list->try_flatten());
                list->sort(detail::event_less<E>(order));
            }
        };
        static_cast<void>(tracks->try_flatten());
        for (Track<T>& track : *tracks) {
            sort_once(track.notes);
            sort_once(track.controls);
            sort_once(track.pitch_bends);
            sort_once(track.lyrics);
        }
        sort_once(time_signatures);
        sort_once(key_signatures);
        sort_once(tempos);
        sort_once(markers);
    }

    void shift_time(const time_input_t<T> offset) {
        const unit checked = detail::checked_time_input<T>(offset, "offset");
        try_flatten();
        detail::UniqueFieldUpdates<unit> updates;
        for (Track<T>& track : *tracks) {
            detail::plan_shift_time<T>(*track.notes, checked, updates);
            detail::plan_shift_time<T>(*track.controls, checked, updates);
            detail::plan_shift_time<T>(*track.pitch_bends, checked, updates);
            detail::plan_shift_time<T>(*track.lyrics, checked, updates);
        }
        detail::plan_shift_time<T>(*time_signatures, checked, updates);
        detail::plan_shift_time<T>(*key_signatures, checked, updates);
        detail::plan_shift_time<T>(*tempos, checked, updates);
        detail::plan_shift_time<T>(*markers, checked, updates);
        updates.apply();
    }

    void shift_pitch(const i64 offset) {
        static_cast<void>(tracks->try_flatten());
        detail::UniqueFieldUpdates<i8> updates;
        for (Track<T>& track : *tracks) {
            static_cast<void>(track.notes->try_flatten());
            detail::plan_shift_pitch(*track.notes, offset, updates);
        }
        updates.apply();
    }

    void shift_velocity(const i64 offset) {
        static_cast<void>(tracks->try_flatten());
        detail::UniqueFieldUpdates<i8> updates;
        for (Track<T>& track : *tracks) {
            static_cast<void>(track.notes->try_flatten());
            detail::plan_shift_velocity(*track.notes, offset, updates);
        }
        updates.apply();
    }

    [[nodiscard]] Score clip(
        const time_input_t<T> start_in, const time_input_t<T> end_in, const ClipOptions& opts = {}
    ) const {
        const auto [s, e] = detail::checked_clip_bounds<T>(start_in, end_in);
        detail::validate_clip_mode(opts.head, "head");
        detail::validate_clip_mode(opts.tail, "tail");
        try_flatten();

        Score         result(tpq);
        vec<Track<T>> out_tracks;
        out_tracks.reserve(tracks->size());

        if (s == e) {
            for (const Track<T>& track : *tracks) {
                out_tracks.emplace_back(track.name, static_cast<i64>(track.program), track.is_drum);
            }
            result.tracks = make_pyvec_from_vec(std::move(out_tracks));
            return result;
        }

        using wide = detail::wide_time_t<unit>;
        unit t0    = s;
        wide t1    = static_cast<wide>(e);

        for (const Track<T>& track : *tracks) {
            Track<T> clipped = track.clip(start_in, end_in, opts);
            for (const Note<T>& note : *clipped.notes) {
                if (note.time < t0) { t0 = note.time; }
                const wide n_end = detail::wide_end(note);
                if (n_end > t1) { t1 = n_end; }
            }
            out_tracks.push_back(std::move(clipped));
        }

        result.tracks          = make_pyvec_from_vec(std::move(out_tracks));
        result.time_signatures = make_pyvec_from_vec(
            detail::clip_state_events<TimeSignature<T>>(*time_signatures, t0, t1)
        );
        result.key_signatures = make_pyvec_from_vec(
            detail::clip_state_events<KeySignature<T>>(*key_signatures, t0, t1)
        );
        result.tempos = make_pyvec_from_vec(detail::clip_state_events<Tempo<T>>(*tempos, t0, t1));
        result.markers
            = make_pyvec_from_vec(detail::clip_point_events<TextEvent<T>>(*markers, s, e));
        return result;
    }

    [[nodiscard]] Score adjust_time(
        const std::span<const unit> original, const std::span<const unit> target
    ) const {
        detail::validate_adjust_anchors<T>(original, target);
        try_flatten();
        Score         result(tpq);
        vec<Track<T>> out_tracks;
        out_tracks.reserve(tracks->size());
        for (const Track<T>& track : *tracks) {
            out_tracks.push_back(track.adjust_time(original, target));
        }
        result.tracks          = make_pyvec_from_vec(std::move(out_tracks));
        result.time_signatures = make_pyvec_from_vec(
            detail::adjust_time_state_events<TimeSignature<T>>(*time_signatures, original, target)
        );
        result.key_signatures = make_pyvec_from_vec(
            detail::adjust_time_state_events<KeySignature<T>>(*key_signatures, original, target)
        );
        result.tempos = make_pyvec_from_vec(
            detail::adjust_time_state_events<Tempo<T>>(*tempos, original, target)
        );
        result.markers = make_pyvec_from_vec(
            detail::adjust_time_events<TextEvent<T>>(*markers, original, target)
        );
        return result;
    }

    template<TType To>
    [[nodiscard]] Score<To> to(const time_input_t<To> min_duration = 0) const {
        const auto min_dur = detail::checked_duration_input<To>(min_duration);
        try_flatten();
        const auto mapper = detail::make_unit_mapper<To, T>(tpq, *tempos);

        Score<To> result(tpq);
        result.time_signatures = make_pyvec_from_vec(
            detail::convert_point_events<To, T, TimeSignature>(*time_signatures, mapper)
        );
        result.key_signatures = make_pyvec_from_vec(
            detail::convert_point_events<To, T, KeySignature>(*key_signatures, mapper)
        );
        result.tempos
            = make_pyvec_from_vec(detail::convert_point_events<To, T, Tempo>(*tempos, mapper));
        result.markers
            = make_pyvec_from_vec(detail::convert_point_events<To, T, TextEvent>(*markers, mapper));

        vec<Track<To>> out_tracks;
        out_tracks.reserve(tracks->size());
        for (const Track<T>& track : *tracks) {
            Track<To> converted(track.name, static_cast<i64>(track.program), track.is_drum);
            converted.notes = make_pyvec_from_vec(
                detail::convert_note_events<To, T>(*track.notes, mapper, min_dur)
            );
            converted.controls = make_pyvec_from_vec(
                detail::convert_point_events<To, T, ControlChange>(*track.controls, mapper)
            );
            converted.pitch_bends = make_pyvec_from_vec(
                detail::convert_point_events<To, T, PitchBend>(*track.pitch_bends, mapper)
            );
            converted.lyrics = make_pyvec_from_vec(
                detail::convert_point_events<To, T, TextEvent>(*track.lyrics, mapper)
            );
            out_tracks.push_back(std::move(converted));
        }
        result.tracks = make_pyvec_from_vec(std::move(out_tracks));
        return result;
    }

    [[nodiscard]] Score<Tick> resample(const i64 target_tpq_in, const i64 min_duration = 0) const {
        const i32 target_tpq = detail::checked_int_range<i32>(
            target_tpq_in, 1, std::numeric_limits<i32>::max(), "tpq"
        );
        const i32 min_dur = detail::checked_duration_input<Tick>(min_duration);
        try_flatten();
        const auto mapper = detail::make_resample_mapper<T>(tpq, target_tpq, *tempos);

        Score<Tick> result(target_tpq);
        result.time_signatures = make_pyvec_from_vec(
            detail::convert_point_events<Tick, T, TimeSignature>(*time_signatures, mapper)
        );
        result.key_signatures = make_pyvec_from_vec(
            detail::convert_point_events<Tick, T, KeySignature>(*key_signatures, mapper)
        );
        result.tempos
            = make_pyvec_from_vec(detail::convert_point_events<Tick, T, Tempo>(*tempos, mapper));
        result.markers = make_pyvec_from_vec(
            detail::convert_point_events<Tick, T, TextEvent>(*markers, mapper)
        );

        vec<Track<Tick>> out_tracks;
        out_tracks.reserve(tracks->size());
        for (const Track<T>& track : *tracks) {
            Track<Tick> converted(track.name, static_cast<i64>(track.program), track.is_drum);
            converted.notes = make_pyvec_from_vec(
                detail::convert_note_events<Tick, T>(*track.notes, mapper, min_dur)
            );
            converted.controls = make_pyvec_from_vec(
                detail::convert_point_events<Tick, T, ControlChange>(*track.controls, mapper)
            );
            converted.pitch_bends = make_pyvec_from_vec(
                detail::convert_point_events<Tick, T, PitchBend>(*track.pitch_bends, mapper)
            );
            converted.lyrics = make_pyvec_from_vec(
                detail::convert_point_events<Tick, T, TextEvent>(*track.lyrics, mapper)
            );
            out_tracks.push_back(std::move(converted));
        }
        result.tracks = make_pyvec_from_vec(std::move(out_tracks));
        return result;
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
