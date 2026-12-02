#pragma once

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <string>

#include "symusic/event.h"
#include "symusic/pianoroll.h"

namespace symusic::detail {

inline void validate_pianoroll_options(const PianorollOptions& opts) {
    const auto [low, high] = opts.pitch_range;
    if (low >= high || high > 128) {
        throw std::invalid_argument(
            "pianoroll pitch_range must satisfy 0 <= low < high <= 128, got [" + std::to_string(low)
            + ", " + std::to_string(high) + ")"
        );
    }
    for (const PianorollMode mode : opts.modes) {
        if (mode != PianorollMode::Onset && mode != PianorollMode::Frame
            && mode != PianorollMode::Offset) {
            throw std::invalid_argument("invalid PianorollMode");
        }
    }
}

// Validate every note (even velocity == 0 or outside pitch_range) and compute last_note_end
// among notes with velocity > 0 inside [low, high).
template<std::ranges::input_range NoteRange>
    requires std::same_as<std::ranges::range_value_t<NoteRange>, Note<Tick>>
inline void scan_pianoroll_notes(
    const NoteRange& notes, const u8 low, const u8 high, i64& last_note_end
) {
    for (const Note<Tick>& note : notes) {
        if (note.time < 0) {
            throw std::invalid_argument(
                "pianoroll: note time " + std::to_string(note.time) + " is negative"
            );
        }
        if (note.duration < 0) {
            throw std::invalid_argument(
                "pianoroll: note duration " + std::to_string(note.duration) + " is negative"
            );
        }
        if (note.velocity < 0) {
            throw std::invalid_argument(
                "pianoroll: note velocity " + std::to_string(note.velocity) + " is negative"
            );
        }
        const i64 end_tick = static_cast<i64>(note.time) + static_cast<i64>(note.duration);
        if (end_tick > static_cast<i64>(std::numeric_limits<i32>::max())) {
            throw std::overflow_error(
                "pianoroll: note end " + std::to_string(end_tick) + " overflows 32-bit tick range"
            );
        }
        if (note.velocity > 0 && note.pitch >= static_cast<i8>(low)
            && static_cast<int>(note.pitch) < static_cast<int>(high)) {
            if (end_tick > last_note_end) { last_note_end = end_tick; }
        }
    }
}

[[nodiscard]] inline std::size_t pianoroll_time_dim(const i64 last_note_end) {
    if (last_note_end >= static_cast<i64>(std::numeric_limits<i32>::max())) {
        throw std::overflow_error(
            "pianoroll: last_note_end == INT32_MAX cannot fit time_dim = last_note_end + 1"
        );
    }
    return static_cast<std::size_t>(last_note_end) + 1U;
}

template<std::ranges::input_range NoteRange>
    requires std::same_as<std::ranges::range_value_t<NoteRange>, Note<Tick>>
[[nodiscard]] inline TrackPianoroll build_track_pianoroll(
    const NoteRange& notes, const PianorollOptions& opts
) {
    validate_pianoroll_options(opts);
    const auto [low, high] = opts.pitch_range;

    i64 last_note_end = 0;
    scan_pianoroll_notes(notes, low, high, last_note_end);

    const std::size_t mode_dim  = opts.modes.size();
    const std::size_t pitch_dim = static_cast<std::size_t>(high) - static_cast<std::size_t>(low);
    const std::size_t time_dim  = pianoroll_time_dim(last_note_end);

    TrackPianoroll roll(mode_dim, pitch_dim, time_dim);
    if (mode_dim == 0) { return roll; }

    pianoroll_t* const base = roll.data();
    for (const Note<Tick>& note : notes) {
        if (note.velocity <= 0) { continue; }
        const int pitch_i = static_cast<int>(note.pitch);
        if (pitch_i < static_cast<int>(low) || pitch_i >= static_cast<int>(high)) { continue; }

        const std::size_t pitch_idx = static_cast<std::size_t>(pitch_i - static_cast<int>(low));
        const std::size_t start_t   = static_cast<std::size_t>(note.time);
        const std::size_t dur_t     = static_cast<std::size_t>(note.duration);
        const std::size_t end_t     = start_t + dur_t;
        const auto        val
            = opts.encode_velocity ? static_cast<pianoroll_t>(note.velocity) : pianoroll_t{1};

        for (std::size_t m = 0; m < mode_dim; ++m) {
            pianoroll_t* const row = base + (m * pitch_dim + pitch_idx) * time_dim;
            switch (opts.modes[m]) {
            case PianorollMode::Onset: row[start_t] = val; break;
            case PianorollMode::Frame: std::fill_n(row + start_t, dur_t, val); break;
            case PianorollMode::Offset: row[end_t] = val; break;
            }
        }
    }
    return roll;
}

template<std::ranges::input_range TrackRange, typename GetNotes>
[[nodiscard]] inline ScorePianoroll build_score_pianoroll(
    const TrackRange& tracks, GetNotes&& get_notes, const PianorollOptions& opts
) {
    validate_pianoroll_options(opts);
    const auto [low, high] = opts.pitch_range;

    i64         last_note_end = 0;
    std::size_t track_dim     = 0;
    for (const auto& track : tracks) {
        scan_pianoroll_notes(get_notes(track), low, high, last_note_end);
        ++track_dim;
    }

    const std::size_t mode_dim  = opts.modes.size();
    const std::size_t pitch_dim = static_cast<std::size_t>(high) - static_cast<std::size_t>(low);
    const std::size_t time_dim  = pianoroll_time_dim(last_note_end);

    ScorePianoroll roll(mode_dim, track_dim, pitch_dim, time_dim);
    if (mode_dim == 0 || track_dim == 0) { return roll; }

    pianoroll_t* const base      = roll.data();
    std::size_t        track_idx = 0;
    for (const auto& track : tracks) {
        for (const Note<Tick>& note : get_notes(track)) {
            if (note.velocity <= 0) { continue; }
            const int pitch_i = static_cast<int>(note.pitch);
            if (pitch_i < static_cast<int>(low) || pitch_i >= static_cast<int>(high)) { continue; }

            const std::size_t pitch_idx = static_cast<std::size_t>(pitch_i - static_cast<int>(low));
            const std::size_t start_t   = static_cast<std::size_t>(note.time);
            const std::size_t dur_t     = static_cast<std::size_t>(note.duration);
            const std::size_t end_t     = start_t + dur_t;
            const auto        val
                = opts.encode_velocity ? static_cast<pianoroll_t>(note.velocity) : pianoroll_t{1};

            for (std::size_t m = 0; m < mode_dim; ++m) {
                pianoroll_t* const row
                    = base + ((m * track_dim + track_idx) * pitch_dim + pitch_idx) * time_dim;
                switch (opts.modes[m]) {
                case PianorollMode::Onset: row[start_t] = val; break;
                case PianorollMode::Frame: std::fill_n(row + start_t, dur_t, val); break;
                case PianorollMode::Offset: row[end_t] = val; break;
                }
            }
        }
        ++track_idx;
    }
    return roll;
}

}   // namespace symusic::detail
