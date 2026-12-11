#include "symusic/score.h"

#include <array>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

#include <minimidi/minimidi.hpp>

#include "io/common.h"
#include "io/midi_notes.h"
#include "io/score_builder.h"

namespace symusic {

namespace {

Score<Tick> parse_midi_tick(const std::span<const u8> bytes, const MidiReadOptions& opts) {
    if (opts.overflow != ByteOverflow::Raise && opts.overflow != ByteOverflow::Clamp) {
        throw std::invalid_argument("invalid ByteOverflow option");
    }
    const bool clamp = (opts.overflow == ByteOverflow::Clamp);

    try {
        const auto  reader = minimidi::MidiFileReader::from_bytes(bytes);
        const auto& hdr    = reader.header();

        if (hdr.format == 2u) { throw ParseError("SMF Format 2 is not supported"); }
        const auto* tpq_div = std::get_if<minimidi::TpqDivision>(&hdr.division);
        if (tpq_div == nullptr) { throw ParseError("SMPTE MIDI time division is not supported"); }
        if (tpq_div->ticks_per_quarter == 0u
            || tpq_div->ticks_per_quarter > static_cast<u16>(detail::MAX_MIDI_TPQ)) {
            throw ParseError(
                "MIDI tpq must be in [1, 32767], got " + std::to_string(tpq_div->ticks_per_quarter)
            );
        }

        detail::ScoreBuilder<detail::MidiTrackKey> builder(
            static_cast<i64>(tpq_div->ticks_per_quarter)
        );
        for (const minimidi::MidiTrackReader track_reader : reader) {
            detail::consume_midi_track(track_reader, builder, clamp);
        }
        return std::move(builder).finish();
        // Rethrow our own ParseError/overflow_error verbatim; translate minimidi parse failures.
    } catch (const ParseError&) { throw; } catch (const std::overflow_error&) {
        throw;
    } catch (const minimidi::ParseError& err) { throw ParseError(err.what()); }
}

vec<u8> encode_midi_tick(const Score<Tick>& score) {
    const i32 tpq = score.tpq();
    if (tpq < 1 || tpq > detail::MAX_MIDI_TPQ) {
        throw std::invalid_argument(
            "MIDI export requires tpq in [1, 32767], got " + std::to_string(tpq)
        );
    }

    minimidi::MidiFileWriter writer(1u, static_cast<u32>(tpq));
    detail::write_score_meta_track(writer, score);
    // GM reserves channel 9 for drums; melodic tracks cycle through the other 15 channels,
    // advancing only when emitted so omitted empty tracks do not shift channel assignments.
    constexpr std::array<u8, 15> MELODIC_CHANNELS{
        0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15
    };
    std::array<bool, 16> pinned{};
    for (const Track<Tick>& tr : score.tracks) {
        const auto ch = detail::checked_stored_track_channel(tr.channel, tr.is_drum);
        if (ch.has_value() && !tr.is_empty()) { pinned[*ch] = true; }
    }
    vec<u8> pool;
    pool.reserve(MELODIC_CHANNELS.size());
    for (const u8 ch : MELODIC_CHANNELS) {
        if (!pinned[ch]) { pool.push_back(ch); }
    }
    if (pool.empty()) { pool.assign(MELODIC_CHANNELS.begin(), MELODIC_CHANNELS.end()); }

    std::size_t melodic_idx = 0;
    for (const Track<Tick>& track : score.tracks) {
        const bool auto_melodic = !track.is_drum && !track.channel.has_value();
        const u8   channel      = track.channel.value_or(
            track.is_drum ? u8{9} : pool[melodic_idx % pool.size()]
        );
        if (detail::write_instrument_track(writer, track, channel) && auto_melodic) {
            ++melodic_idx;
        }
    }

    return writer.finish();
}

}   // namespace

template<TType T>
Score<T> Score<T>::from_midi(const std::span<const u8> bytes, const MidiReadOptions& opts) {
    Score<Tick> tick_score = parse_midi_tick(bytes, opts);
    if constexpr (std::same_as<T, Tick>) {
        return tick_score;
    } else {
        return tick_score.template to<T>();
    }
}

template<TType T>
Score<T> Score<T>::read_midi(const std::filesystem::path& path, const MidiReadOptions& opts) {
    const vec<u8> bytes = detail::read_binary_file(path);
    return from_midi(bytes, opts);
}

template<TType T>
vec<u8> Score<T>::to_midi() const {
    if constexpr (std::same_as<T, Tick>) {
        return encode_midi_tick(*this);
    } else {
        return encode_midi_tick(this->template to<Tick>());
    }
}

template<TType T>
void Score<T>::write_midi(const std::filesystem::path& path) const {
    const vec<u8> bytes = to_midi();
    detail::write_binary_file(path, bytes);
}

template Score<Tick>    Score<Tick>::from_midi(std::span<const u8>, const MidiReadOptions&);
template Score<Quarter> Score<Quarter>::from_midi(std::span<const u8>, const MidiReadOptions&);
template Score<Second>  Score<Second>::from_midi(std::span<const u8>, const MidiReadOptions&);

template Score<Tick> Score<Tick>::read_midi(const std::filesystem::path&, const MidiReadOptions&);
template Score<Quarter> Score<Quarter>::read_midi(
    const std::filesystem::path&, const MidiReadOptions&
);
template Score<Second> Score<Second>::read_midi(
    const std::filesystem::path&, const MidiReadOptions&
);

template vec<u8> Score<Tick>::to_midi() const;
template vec<u8> Score<Quarter>::to_midi() const;
template vec<u8> Score<Second>::to_midi() const;

template void Score<Tick>::write_midi(const std::filesystem::path&) const;
template void Score<Quarter>::write_midi(const std::filesystem::path&) const;
template void Score<Second>::write_midi(const std::filesystem::path&) const;

}   // namespace symusic
