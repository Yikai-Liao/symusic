#include <cstddef>
#include <ostream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include <fmt/core.h>

#include "symusic/detail/event_fields.h"
#include "symusic/event.h"
#include "symusic/score.h"
#include "symusic/track.h"

namespace symusic {

namespace {

template<TType T>
constexpr std::string_view ttype_name() noexcept {
    if constexpr (std::same_as<T, Tick>) {
        return "Tick";
    } else if constexpr (std::same_as<T, Quarter>) {
        return "Quarter";
    } else {
        return "Second";
    }
}

template<typename U>
std::string format_time(const U value) {
    if constexpr (std::floating_point<U>) {
        return fmt::format("{:.2f}", value);
    } else {
        return fmt::format("{}", value);
    }
}

template<TimeEvent E>
std::string format_event(const E& event) {
    using T = typename E::ttype;
    std::string out(detail::event_name<E>);
    out += '(';
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (
            [&]() {
                const auto [name, member] = std::get<I>(detail::event_fields<E>);
                if constexpr (I != 0) { out += ", "; }
                if constexpr (std::same_as<E, Tempo<T>>) {
                    // Print derived qpm ahead of mspq while keeping event_fields authoritative.
                    if constexpr (I == 1) { out += fmt::format("qpm={}, ", event.qpm()); }
                }
                out += name;
                out += '=';
                const auto& value = event.*member;
                if constexpr (I == 0 || (HasDuration<E> && I == 1)) {
                    out += format_time(value);
                } else if constexpr (std::same_as<E, TextEvent<T>>) {
                    out += fmt::format("'{}'", value);
                } else {
                    out += fmt::format("{}", value);
                }
            }(),
            ...);
    }(std::make_index_sequence<detail::event_field_count<E>>{});
    out += fmt::format(", ttype='{}')", ttype_name<T>());
    return out;
}

}   // namespace

template<TType T>
std::string Note<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string Pedal<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string ControlChange<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string TimeSignature<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string KeySignature<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string Tempo<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string PitchBend<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string TextEvent<T>::to_string() const {
    return format_event(*this);
}

template<TType T>
std::string Track<T>::summary() const {
    const std::string ch_part = channel.has_value() ? fmt::format("channel={}, ", *channel) : "";
    return fmt::format(
        "Track(ttype={}, program={}, is_drum={}, {}name={}, notes={}, lyrics={})",
        ttype_name<T>(),
        program,
        is_drum,
        ch_part,
        name,
        notes.size(),
        lyrics.size()
    );
}

template<TType T>
std::string Track<T>::to_string() const {
    return summary();
}

template<TType T>
std::string Score<T>::summary() const {
    return fmt::format(
        "Score(ttype={}, tpq={}, begin={}, end={}, tracks={}, notes={}, time_sig={}, key_sig={}, "
        "markers={})",
        ttype_name<T>(),
        tpq(),
        format_time(start()),
        format_time(end()),
        tracks.size(),
        note_count(),
        time_signatures.size(),
        key_signatures.size(),
        markers.size()
    );
}

template<TType T>
std::string Score<T>::to_string() const {
    return summary();
}

template<TimeEvent E>
std::ostream& operator<<(std::ostream& os, const E& event) {
    return os << event.to_string();
}

template<TType T>
std::ostream& operator<<(std::ostream& os, const Track<T>& track) {
    return os << track.to_string();
}

template<TType T>
std::ostream& operator<<(std::ostream& os, const Score<T>& score) {
    return os << score.to_string();
}

template std::string Note<Tick>::to_string() const;
template std::string Note<Quarter>::to_string() const;
template std::string Note<Second>::to_string() const;

template std::string Pedal<Tick>::to_string() const;
template std::string Pedal<Quarter>::to_string() const;
template std::string Pedal<Second>::to_string() const;

template std::string ControlChange<Tick>::to_string() const;
template std::string ControlChange<Quarter>::to_string() const;
template std::string ControlChange<Second>::to_string() const;

template std::string TimeSignature<Tick>::to_string() const;
template std::string TimeSignature<Quarter>::to_string() const;
template std::string TimeSignature<Second>::to_string() const;

template std::string KeySignature<Tick>::to_string() const;
template std::string KeySignature<Quarter>::to_string() const;
template std::string KeySignature<Second>::to_string() const;

template std::string Tempo<Tick>::to_string() const;
template std::string Tempo<Quarter>::to_string() const;
template std::string Tempo<Second>::to_string() const;

template std::string PitchBend<Tick>::to_string() const;
template std::string PitchBend<Quarter>::to_string() const;
template std::string PitchBend<Second>::to_string() const;

template std::string TextEvent<Tick>::to_string() const;
template std::string TextEvent<Quarter>::to_string() const;
template std::string TextEvent<Second>::to_string() const;

template std::string Track<Tick>::summary() const;
template std::string Track<Quarter>::summary() const;
template std::string Track<Second>::summary() const;
template std::string Track<Tick>::to_string() const;
template std::string Track<Quarter>::to_string() const;
template std::string Track<Second>::to_string() const;

template std::string Score<Tick>::summary() const;
template std::string Score<Quarter>::summary() const;
template std::string Score<Second>::summary() const;
template std::string Score<Tick>::to_string() const;
template std::string Score<Quarter>::to_string() const;
template std::string Score<Second>::to_string() const;

template std::ostream& operator<<(std::ostream&, const Note<Tick>&);
template std::ostream& operator<<(std::ostream&, const Note<Quarter>&);
template std::ostream& operator<<(std::ostream&, const Note<Second>&);
template std::ostream& operator<<(std::ostream&, const Pedal<Tick>&);
template std::ostream& operator<<(std::ostream&, const Pedal<Quarter>&);
template std::ostream& operator<<(std::ostream&, const Pedal<Second>&);
template std::ostream& operator<<(std::ostream&, const ControlChange<Tick>&);
template std::ostream& operator<<(std::ostream&, const ControlChange<Quarter>&);
template std::ostream& operator<<(std::ostream&, const ControlChange<Second>&);
template std::ostream& operator<<(std::ostream&, const TimeSignature<Tick>&);
template std::ostream& operator<<(std::ostream&, const TimeSignature<Quarter>&);
template std::ostream& operator<<(std::ostream&, const TimeSignature<Second>&);
template std::ostream& operator<<(std::ostream&, const KeySignature<Tick>&);
template std::ostream& operator<<(std::ostream&, const KeySignature<Quarter>&);
template std::ostream& operator<<(std::ostream&, const KeySignature<Second>&);
template std::ostream& operator<<(std::ostream&, const Tempo<Tick>&);
template std::ostream& operator<<(std::ostream&, const Tempo<Quarter>&);
template std::ostream& operator<<(std::ostream&, const Tempo<Second>&);
template std::ostream& operator<<(std::ostream&, const PitchBend<Tick>&);
template std::ostream& operator<<(std::ostream&, const PitchBend<Quarter>&);
template std::ostream& operator<<(std::ostream&, const PitchBend<Second>&);
template std::ostream& operator<<(std::ostream&, const TextEvent<Tick>&);
template std::ostream& operator<<(std::ostream&, const TextEvent<Quarter>&);
template std::ostream& operator<<(std::ostream&, const TextEvent<Second>&);
template std::ostream& operator<<(std::ostream&, const Track<Tick>&);
template std::ostream& operator<<(std::ostream&, const Track<Quarter>&);
template std::ostream& operator<<(std::ostream&, const Track<Second>&);
template std::ostream& operator<<(std::ostream&, const Score<Tick>&);
template std::ostream& operator<<(std::ostream&, const Score<Quarter>&);
template std::ostream& operator<<(std::ostream&, const Score<Second>&);

}   // namespace symusic
