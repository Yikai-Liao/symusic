#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "symusic/score.h"
#include "utils.h"

namespace symusic::detail {

// Single entry point for building a Score<Tick> from ordered event streams.
// Importers group per-source-track events under an ordered Key (e.g. (channel, program)
// for MIDI), call finish_group() after each source track, and finish() at the end.
template<typename Key>
class ScoreBuilder {
public:
    // `notes` stays valid via std::map reference stability; `index` survives vector reallocations.
    struct NoteHandle {
        vec<Note<Tick>>* notes = nullptr;
        std::size_t      index = 0;
    };

    explicit ScoreBuilder(const i64 tpq) : score_(tpq) {}

    [[nodiscard]] Track<Tick>& get_or_create_track(
        const Key&              key,
        const u8                program,
        const bool              is_drum,
        const std::optional<u8> channel = std::nullopt
    ) {
        if (last_track_ != nullptr && last_key_ == key) { return *last_track_; }
        const std::optional<i64> ch_arg
            = channel.has_value() ? std::optional<i64>(*channel) : std::nullopt;
        auto it     = group_tracks_.try_emplace(key, "", program, is_drum, ch_arg).first;
        last_key_   = key;
        last_track_ = &it->second;
        return *last_track_;
    }

    // Appends a placeholder note with duration == -1; unclosed placeholders are dropped
    // in finish_group().
    [[nodiscard]] NoteHandle begin_note(
        Track<Tick>& track, const Tick::unit time, const i8 pitch, const i8 velocity
    ) {
        Note<Tick> placeholder;
        placeholder.time     = time;
        placeholder.duration = -1;
        placeholder.pitch    = pitch;
        placeholder.velocity = velocity;
        track.notes.push_back(placeholder);
        return {&track.notes, track.notes.size() - 1};
    }

    void end_note(const NoteHandle handle, const Tick::unit end_time) {
        Note<Tick>& note = (*handle.notes)[handle.index];
        note.duration    = sub_time<i32>(end_time, note.time);
    }

    void add(const TimeSignature<Tick>& event) { score_.time_signatures.push_back(event); }
    void add(const KeySignature<Tick>& event) { score_.key_signatures.push_back(event); }
    void add(const Tempo<Tick>& event) { score_.tempos.push_back(event); }
    void add(TextEvent<Tick> event) { score_.markers.push_back(std::move(event)); }

    // Finalizes one source track group: drops unclosed notes, attaches group-level lyrics to
    // the earliest note-bearing track (else first_program_key, else default_key), and emits
    // every non-empty track in ascending Key order.
    void finish_group(
        const std::string&        track_name,
        vec<TextEvent<Tick>>&     group_lyrics,
        const std::optional<Key>& fallback_key,
        const Key&                default_key,
        auto&&                    key_meta
    ) {
        std::optional<Key> earliest_note_key;
        Tick::unit         earliest_note_time = 0;

        for (auto& [key, track] : group_tracks_) {
            std::erase_if(track.notes, [](const Note<Tick>& note) { return note.duration < 0; });
            for (const Note<Tick>& note : track.notes) {
                // Strict `<` breaks ties in ascending Key order (group_tracks_ is a std::map).
                if (!earliest_note_key.has_value() || note.time < earliest_note_time) {
                    earliest_note_key  = key;
                    earliest_note_time = note.time;
                }
            }
        }

        if (!group_lyrics.empty()) {
            const bool has_key    = earliest_note_key.has_value() || fallback_key.has_value();
            const Key  target_key = earliest_note_key.has_value() ?
                                        *earliest_note_key :
                                        (fallback_key.has_value() ? *fallback_key : default_key);
            const auto [program, is_drum, ch] = key_meta(target_key, has_key);
            auto& target_lyrics = get_or_create_track(target_key, program, is_drum, ch).lyrics;
            target_lyrics.insert(
                target_lyrics.end(),
                std::make_move_iterator(group_lyrics.begin()),
                std::make_move_iterator(group_lyrics.end())
            );
            group_lyrics.clear();
        }

        for (auto& [key, track] : group_tracks_) {
            if (!track.is_empty()) {
                track.name = track_name;
                score_.tracks.push_back(std::move(track));
            }
        }

        group_tracks_.clear();
        last_track_ = nullptr;
    }

    [[nodiscard]] Score<Tick> finish() && {
        auto by_time
            = [](const auto& lhs, const auto& rhs) noexcept { return lhs.time < rhs.time; };
        // Stable sort preserves source-track order among same-tick globals (last Tempo wins).
        std::stable_sort(score_.time_signatures.begin(), score_.time_signatures.end(), by_time);
        std::stable_sort(score_.key_signatures.begin(), score_.key_signatures.end(), by_time);
        std::stable_sort(score_.tempos.begin(), score_.tempos.end(), by_time);
        std::stable_sort(score_.markers.begin(), score_.markers.end(), by_time);
        return std::move(score_);
    }

private:
    Score<Tick>                score_;
    std::map<Key, Track<Tick>> group_tracks_;
    Key                        last_key_{};
    Track<Tick>*               last_track_ = nullptr;
};

}   // namespace symusic::detail
