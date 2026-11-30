#pragma once

#include <concepts>
#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <span>
#include <string>

#include "symusic/track.h"

namespace symusic {

// Complete class template declaration (stdlib-only); out-of-line member definitions live in
// repo-private src/score_impl.h and are explicitly instantiated in src/.
template<TType T = Tick>
class Score {
public:
    using ttype      = T;
    using unit       = typename T::unit;
    using track_type = Track<T>;

    vec<Track<T>>         tracks;
    vec<TimeSignature<T>> time_signatures;
    vec<KeySignature<T>>  key_signatures;
    vec<Tempo<T>>         tempos;
    vec<TextEvent<T>>     markers;

    Score() = default;         // tpq() == 960
    explicit Score(i64 tpq);   // >= 1
    Score(
        i64                   tpq,
        vec<Track<T>>         tracks,
        vec<TimeSignature<T>> time_signatures,
        vec<KeySignature<T>>  key_signatures,
        vec<Tempo<T>>         tempos,
        vec<TextEvent<T>>     markers
    );

    // Core MIDI: in-memory codecs (from_*/to_*) vs file I/O (read_*/write_*).
    [[nodiscard]] static Score from_midi(
        std::span<const u8> bytes, const MidiReadOptions& opts = {}
    );
    [[nodiscard]] static Score read_midi(
        const std::filesystem::path& path, const MidiReadOptions& opts = {}
    );
    [[nodiscard]] vec<u8> to_midi() const;   // requires tpq() in 1..32767
    void                  write_midi(const std::filesystem::path& path) const;

    // Queries
    [[nodiscard]] i32         tpq() const;
    [[nodiscard]] unit        start() const;
    [[nodiscard]] unit        end() const;
    [[nodiscard]] std::size_t note_count() const;
    [[nodiscard]] std::size_t track_count() const;
    [[nodiscard]] bool        is_empty() const;
    [[nodiscard]] vec<unit>   beats(time_input_t<T> start = 0) const;
    [[nodiscard]] vec<unit>   downbeats(time_input_t<T> start = 0) const;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool                      operator==(const Score& other) const;

    // In-place mutators (void, strong exception guarantee)
    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    // Returning transforms (leave receiver unchanged)
    [[nodiscard]] Score clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;
    [[nodiscard]] Score adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;
    template<TType To>
    [[nodiscard]] Score<To>      to(time_input_t<To> min_duration = 0) const;
    [[nodiscard]] Score<Tick>    resample(i64 tpq, i64 min_duration = 0) const;
    [[nodiscard]] ScorePianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;

private:
    i32 tpq_ = 960;
};

template<TType T>
std::ostream& operator<<(std::ostream& os, const Score<T>& score);

extern template class Score<Tick>;
extern template class Score<Quarter>;
extern template class Score<Second>;

extern template Score<Tick>    Score<Tick>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Tick>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second>  Score<Tick>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick>    Score<Quarter>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Quarter>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second>  Score<Quarter>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick>    Score<Second>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Second>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second>  Score<Second>::to<Second>(time_input_t<Second>) const;

extern template std::ostream& operator<<(std::ostream&, const Score<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const Score<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const Score<Second>&);

}   // namespace symusic
