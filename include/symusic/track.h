#pragma once

#include <concepts>
#include <iosfwd>
#include <span>
#include <string>

#include "symusic/event.h"
#include "symusic/pianoroll.h"

namespace symusic {

// Complete class template declaration (stdlib-only); out-of-line member definitions live in
// repo-private src/track_impl.h and are explicitly instantiated in src/.
template<TType T = Tick>
struct Track {
    using ttype = T;
    using unit  = typename T::unit;

    std::string           name;
    u8                    program = 0;   // 0..127
    bool                  is_drum = false;
    vec<Note<T>>          notes;
    vec<ControlChange<T>> controls;
    vec<PitchBend<T>>     pitch_bends;
    vec<TextEvent<T>>     lyrics;   // sustain pedals are derived on demand via pedals()

    Track() = default;
    explicit Track(std::string name, i64 program = 0, bool is_drum = false);
    Track(
        std::string           name,
        i64                   program,
        bool                  is_drum,
        vec<Note<T>>          notes,
        vec<ControlChange<T>> controls,
        vec<PitchBend<T>>     pitch_bends,
        vec<TextEvent<T>>     lyrics
    );

    // Queries
    [[nodiscard]] unit          start() const;
    [[nodiscard]] unit          end() const;
    [[nodiscard]] bool          is_empty() const;
    [[nodiscard]] vec<Pedal<T>> pedals() const;
    [[nodiscard]] std::string   to_string() const;
    [[nodiscard]] std::string   summary() const;
    bool                        operator==(const Track& other) const;

    // In-place mutators (void, strong exception guarantee)
    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    // Returning transforms (leave receiver unchanged)
    [[nodiscard]] Track clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;
    [[nodiscard]] Track adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;
    [[nodiscard]] TrackPianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;
};

template<TType T>
std::ostream& operator<<(std::ostream& os, const Track<T>& track);

extern template struct Track<Tick>;
extern template struct Track<Quarter>;
extern template struct Track<Second>;

extern template std::ostream& operator<<(std::ostream&, const Track<Tick>&);
extern template std::ostream& operator<<(std::ostream&, const Track<Quarter>&);
extern template std::ostream& operator<<(std::ostream&, const Track<Second>&);

}   // namespace symusic
