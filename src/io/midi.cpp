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
    // GM reserves channel 9 for drums; auto-allocated melodic tracks prefer unpinned non-9
    // channels.
    constexpr std::array<u8, 15> MELODIC_CHANNELS{
        0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15
    };
    const std::size_t    n_tracks = score.tracks.size();
    vec<bool>            uses_ch(n_tracks, false);
    std::array<bool, 16> pinned{};
    for (std::size_t i = 0; i < n_tracks; ++i) {
        const Track<Tick>& tr     = score.tracks[i];
        const auto         ch     = detail::checked_track_channel(tr.channel, tr.is_drum);
        bool               has_ch = !tr.controls.empty() || !tr.pitch_bends.empty();
        if (!has_ch) {
            for (const auto& n : tr.notes) {
                if (!n.is_silent()) {
                    has_ch = true;
                    break;
                }
            }
        }
        bool has_lyr = false;
        for (const auto& l : tr.lyrics) {
            if (!l.text.empty()) {
                has_lyr = true;
                break;
            }
        }
        uses_ch[i]
            = (has_ch || has_lyr) && (has_ch || tr.program != 0u || tr.is_drum || ch.has_value());
        if (ch.has_value() && uses_ch[i]) { pinned[*ch] = true; }
    }

    vec<u8> pool;
    pool.reserve(MELODIC_CHANNELS.size());
    for (const u8 ch : MELODIC_CHANNELS) {
        if (!pinned[ch]) { pool.push_back(ch); }
    }
    if (pool.empty()) { pool.assign(MELODIC_CHANNELS.begin(), MELODIC_CHANNELS.end()); }

    vec<u8>                          assigned(n_tracks, u8{0});
    std::array<vec<std::size_t>, 16> by_channel{};
    std::size_t                      melodic_idx = 0;
    for (std::size_t i = 0; i < n_tracks; ++i) {
        if (!uses_ch[i]) { continue; }
        const Track<Tick>& tr = score.tracks[i];
        const u8           ch = tr.channel.has_value() ?
                                    *tr.channel :
                                    (tr.is_drum ? u8{9} : pool[melodic_idx++ % pool.size()]);
        assigned[i]           = ch;
        by_channel[ch].push_back(i);
    }

    // When multiple tracks with distinct programs share one MIDI channel, schedule ProgramChange at
    // each track's first event and at every merged channel program transition instead of all at
    // t=0.
    constexpr std::array<u32, 1> ZERO_TICK{0u};
    vec<vec<u32>>                scheduled_pc(n_tracks);
    for (u8 ch = 0; ch < 16u; ++ch) {
        const auto& group      = by_channel[ch];
        bool        multi_prog = false;
        for (std::size_t k = 1; k < group.size(); ++k) {
            if (score.tracks[group[k]].program != score.tracks[group[0]].program) {
                multi_prog = true;
                break;
            }
        }
        if (!multi_prog) { continue; }
        vec<std::pair<u32, std::size_t>> timeline;
        for (const std::size_t ti : group) {
            const Track<Tick>& tr    = score.tracks[ti];
            std::optional<u32> first = std::nullopt;
            const auto         push  = [&](const Tick::unit t) {
                if (t < 0) { return; }
                const auto u = static_cast<u32>(t);
                timeline.emplace_back(u, ti);
                if (!first.has_value() || u < *first) { first = u; }
            };
            for (const auto& cc : tr.controls) { push(cc.time); }
            for (const auto& pb : tr.pitch_bends) { push(pb.time); }
            for (const auto& n : tr.notes) {
                if (!n.is_silent()) { push(n.time); }
            }
            if (!first.has_value()) {
                for (const auto& l : tr.lyrics) {
                    if (!l.text.empty()) { push(l.time); }
                }
            }
            if (first.has_value()) { scheduled_pc[ti].push_back(*first); }
        }
        std::sort(timeline.begin(), timeline.end());
        std::optional<u8> active_prog;
        for (const auto [tick, ti] : timeline) {
            const u8 prog = score.tracks[ti].program;
            if (!active_prog.has_value() || *active_prog != prog) {
                scheduled_pc[ti].push_back(tick);
                active_prog = prog;
            }
        }
    }

    for (std::size_t i = 0; i < n_tracks; ++i) {
        const std::span<const u32> pc_span
            = scheduled_pc[i].empty() ? std::span<const u32>(ZERO_TICK) : scheduled_pc[i];
        (void)detail::write_instrument_track(writer, score.tracks[i], assigned[i], pc_span);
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
