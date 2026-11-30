#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <queue>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>

#include <minimidi/minimidi.hpp>

#include "io/score_builder.h"
#include "symusic/score.h"
#include "utils.h"

namespace symusic::detail {

constexpr i32 kMaxMidiTpq  = 32767;
constexpr i32 kMaxMidiMspq = 16777215;

struct MidiTrackKey {
    u8 channel = 0;
    u8 program = 0;

    bool operator==(const MidiTrackKey&) const  = default;
    auto operator<=>(const MidiTrackKey&) const = default;
};

[[nodiscard]] inline u8 checked_midi7_byte(
    const char* const field_name, const u8 raw, const bool clamp
) {
    if (raw <= 0x7Fu) { return raw; }
    if (clamp) { return 0x7Fu; }
    throw ParseError(
        "MIDI channel data byte " + std::string(field_name) + "=" + std::to_string(raw)
        + " exceeds 127"
    );
}

[[noreturn]] SYMUSIC_COLD inline void throw_midi_tick_overflow(const u64 tick) {
    throw std::overflow_error(
        "MIDI event tick " + std::to_string(tick) + " exceeds the 32-bit Tick range"
    );
}

inline void check_non_negative_export_tick(const Tick::unit tick, const char* const kind) {
    if (tick < 0) {
        throw std::invalid_argument(
            std::string("MIDI export cannot encode negative ") + kind + " time "
            + std::to_string(tick)
        );
    }
}

// FIFO NoteOn/NoteOff pairing per (channel, pitch) across program changes.
class MidiNotePairing {
public:
    using Handle = ScoreBuilder<MidiTrackKey>::NoteHandle;

    void open_note(const u8 channel, const u8 pitch, const Handle handle) {
        const auto key  = static_cast<u16>(static_cast<u16>(channel) * 128u + pitch);
        Slot&      slot = slots_[key];
        if (slot.count++ == 0) {
            slot.head = handle;
        } else {
            overflow_[key].push(handle);
        }
    }

    void close_note(
        const u8                    channel,
        const u8                    pitch,
        const Tick::unit            end_tick,
        ScoreBuilder<MidiTrackKey>& builder
    ) {
        const auto key  = static_cast<u16>(static_cast<u16>(channel) * 128u + pitch);
        Slot&      slot = slots_[key];
        if (slot.count == 0 || slot.head.notes == nullptr) { return; }

        builder.end_note(slot.head, end_tick);
        if (--slot.count > 0) {
            auto& queue = overflow_[key];
            slot.head   = queue.front();
            queue.pop();
        } else {
            slot.head = {};
        }
    }

private:
    struct Slot {
        u32    count = 0;
        Handle head{};
    };

    std::array<Slot, 16 * 128>                  slots_{};
    std::unordered_map<u16, std::queue<Handle>> overflow_;
};

// Stream one MTrk chunk from minimidi::MidiTrackReader directly into ScoreBuilder.
inline void consume_midi_track(
    const minimidi::MidiTrackReader& track_reader,
    ScoreBuilder<MidiTrackKey>&      builder,
    const bool                       clamp
) {
    struct PendingBankSelect {
        Tick::unit time;
        u8         number;
        u8         value;
    };

    const std::size_t  note_hint = track_reader.raw_bytes().size() / 6 + 64;
    MidiNotePairing    pairing;
    std::array<u8, 16> cur_program{};
    std::array<std::optional<MidiTrackKey>, 16> sustain_owner{};
    std::array<vec<PendingBankSelect>, 16>      pending_bank{};
    vec<TextEvent<Tick>>                        track_lyrics;
    std::string                                 track_name;
    std::optional<MidiTrackKey>                 first_program_key;

    const auto get_track = [&](const MidiTrackKey key) -> Track<Tick>& {
        return builder.get_or_create_track(key, key.program, key.channel == 9u, note_hint);
    };

    const auto flush_bank = [&](const u8 channel) {
        auto& pending = pending_bank[channel];
        if (pending.empty()) { return; }
        Track<Tick>& track = get_track({channel, cur_program[channel]});
        for (const PendingBankSelect& cc : pending) {
            track.controls.emplace_back(cc.time, cc.number, cc.value);
        }
        pending.clear();
    };

    const auto flush_bank_before = [&](const u8 channel, const Tick::unit cur_tick) {
        const auto& pending = pending_bank[channel];
        if (!pending.empty() && pending.front().time != cur_tick) { flush_bank(channel); }
    };

    (void)track_reader.for_each([&](const minimidi::Event& ev) -> bool {
        if (ev.tick > static_cast<u64>(std::numeric_limits<i32>::max())) [[unlikely]] {
            throw_midi_tick_overflow(ev.tick);
        }
        const auto cur_tick = static_cast<Tick::unit>(ev.tick);

        if (const auto* ch_msg = std::get_if<minimidi::ChannelMessage>(&ev.body)) {
            const u8 ch = ch_msg->channel;

            if (const auto* on = std::get_if<minimidi::NoteOn>(&ch_msg->body)) {
                const u8 pitch = checked_midi7_byte("pitch", on->pitch, clamp);
                const u8 vel   = checked_midi7_byte("velocity", on->velocity, clamp);
                flush_bank(ch);
                // Uses minimidi::ChannelMessage::is_note_off() / NoteOn::is_note_off().
                if (ch_msg->is_note_off()) {
                    pairing.close_note(ch, pitch, cur_tick, builder);
                } else {
                    Track<Tick>& track  = get_track({ch, cur_program[ch]});
                    const auto   handle = builder.begin_note(
                        track, cur_tick, static_cast<i8>(pitch), static_cast<i8>(vel)
                    );
                    pairing.open_note(ch, pitch, handle);
                }
            } else if (const auto* off = std::get_if<minimidi::NoteOff>(&ch_msg->body)) {
                const u8 pitch = checked_midi7_byte("pitch", off->pitch, clamp);
                (void)checked_midi7_byte("velocity", off->velocity, clamp);
                flush_bank(ch);
                pairing.close_note(ch, pitch, cur_tick, builder);
            } else if (const auto* pc = std::get_if<minimidi::ProgramChange>(&ch_msg->body)) {
                const u8 program = checked_midi7_byte("program", pc->program, clamp);
                flush_bank_before(ch, cur_tick);
                cur_program[ch] = program;
                if (!first_program_key.has_value()) {
                    first_program_key = MidiTrackKey{ch, program};
                }
                // Same-tick CC0/CC32 immediately before ProgramChange attaches to target group.
                flush_bank(ch);
            } else if (const auto* cc = std::get_if<minimidi::ControlChange>(&ch_msg->body)) {
                const u8 number = checked_midi7_byte("control_number", cc->number, clamp);
                const u8 value  = checked_midi7_byte("control_value", cc->value, clamp);
                flush_bank_before(ch, cur_tick);
                if (number == 0u || number == 32u) {
                    pending_bank[ch].push_back({cur_tick, number, value});
                } else {
                    flush_bank(ch);
                    if (number == 64u) {
                        if (value >= 64u) {
                            if (!sustain_owner[ch].has_value()) {
                                sustain_owner[ch] = MidiTrackKey{ch, cur_program[ch]};
                            }
                            get_track(*sustain_owner[ch])
                                .controls.emplace_back(cur_tick, number, value);
                        } else {
                            const MidiTrackKey owner
                                = sustain_owner[ch].value_or(MidiTrackKey{ch, cur_program[ch]});
                            get_track(owner).controls.emplace_back(cur_tick, number, value);
                            sustain_owner[ch].reset();
                        }
                    } else {
                        get_track({ch, cur_program[ch]})
                            .controls.emplace_back(cur_tick, number, value);
                    }
                }
            } else if (const auto* pb = std::get_if<minimidi::PitchBend>(&ch_msg->body)) {
                // Clamp each 7-bit byte BEFORE combining into 14-bit pitch bend value.
                const u8  lsb   = checked_midi7_byte("pitch_bend.lsb", pb->lsb, clamp);
                const u8  msb   = checked_midi7_byte("pitch_bend.msb", pb->msb, clamp);
                const i32 value = (static_cast<i32>(lsb) | (static_cast<i32>(msb) << 7)) - 8192;
                flush_bank(ch);
                get_track({ch, cur_program[ch]}).pitch_bends.emplace_back(cur_tick, value);
            } else if (const auto* poly = std::get_if<minimidi::PolyPressure>(&ch_msg->body)) {
                (void)checked_midi7_byte("poly_pressure.pitch", poly->pitch, clamp);
                (void)checked_midi7_byte("poly_pressure.pressure", poly->pressure, clamp);
            } else if (const auto* cp = std::get_if<minimidi::ChannelPressure>(&ch_msg->body)) {
                (void)checked_midi7_byte("channel_pressure", cp->pressure, clamp);
            }
        } else if (const auto* meta = std::get_if<minimidi::Meta>(&ev.body)) {
            switch (static_cast<minimidi::MetaType>(meta->type)) {
            case minimidi::MetaType::TrackName: {
                track_name = decode_utf8_lossy(meta->text());
                break;
            }
            case minimidi::MetaType::TimeSignature: {
                const auto ts = meta->time_signature();
                if (!ts.has_value() || ts->numerator == 0u) {
                    throw ParseError("invalid MIDI TimeSignature meta event");
                }
                builder.add(TimeSignature<Tick>(cur_tick, ts->numerator, ts->denominator));
                break;
            }
            case minimidi::MetaType::SetTempo: {
                const auto mspq = meta->tempo_mspq();
                if (!mspq.has_value() || *mspq == 0u) {
                    throw ParseError("invalid MIDI SetTempo meta event");
                }
                builder.add(Tempo<Tick>::from_mspq(cur_tick, static_cast<i64>(*mspq)));
                break;
            }
            case minimidi::MetaType::KeySignature: {
                const auto ks = meta->key_signature();
                if (!ks.has_value()) { throw ParseError("invalid MIDI KeySignature meta event"); }
                builder.add(KeySignature<Tick>(cur_tick, ks->fifths, ks->minor));
                break;
            }
            case minimidi::MetaType::Lyric: {
                auto text = decode_utf8_lossy(meta->text());
                if (!text.empty()) { track_lyrics.emplace_back(cur_tick, std::move(text)); }
                break;
            }
            case minimidi::MetaType::Marker: {
                auto text = decode_utf8_lossy(meta->text());
                if (!text.empty()) { builder.add(TextEvent<Tick>(cur_tick, std::move(text))); }
                break;
            }
            default: break;
            }
        }
        return true;
    });

    for (u8 ch = 0; ch < 16u; ++ch) { flush_bank(ch); }

    builder.finish_group(
        track_name,
        track_lyrics,
        first_program_key,
        MidiTrackKey{0, 0},
        [](const MidiTrackKey key) noexcept -> std::pair<u8, bool> {
            return {key.program, key.channel == 9u};
        }
    );
}

// Write Track 0 (score-level meta track) in deterministic same-tick order:
//   TimeSignature -> KeySignature -> Tempo -> Marker (non-empty)
inline void write_score_meta_track(minimidi::MidiFileWriter& writer, const Score<Tick>& score) {
    struct MetaItem {
        u32         tick;
        u8          rank;
        std::size_t seq;
        std::size_t index;
    };

    vec<MetaItem> items;
    items.reserve(
        score.time_signatures.size() + score.key_signatures.size() + score.tempos.size()
        + score.markers.size()
    );
    std::size_t seq = 0;

    for (std::size_t i = 0; i < score.time_signatures.size(); ++i) {
        const auto& ts = score.time_signatures[i];
        check_non_negative_export_tick(ts.time, "TimeSignature");
        if (ts.numerator == 0u || ts.denominator == 0u || ts.denominator > 128u
            || (ts.denominator & (ts.denominator - 1u)) != 0u) {
            throw std::invalid_argument("MIDI export: invalid TimeSignature");
        }
        items.push_back({static_cast<u32>(ts.time), 0u, seq++, i});
    }
    for (std::size_t i = 0; i < score.key_signatures.size(); ++i) {
        const auto& ks = score.key_signatures[i];
        check_non_negative_export_tick(ks.time, "KeySignature");
        if (ks.fifths < -7 || ks.fifths > 7) {
            throw std::invalid_argument("MIDI export: invalid KeySignature fifths");
        }
        items.push_back({static_cast<u32>(ks.time), 1u, seq++, i});
    }
    for (std::size_t i = 0; i < score.tempos.size(); ++i) {
        const auto& tempo = score.tempos[i];
        check_non_negative_export_tick(tempo.time, "Tempo");
        if (tempo.mspq < 1 || tempo.mspq > kMaxMidiMspq) {
            throw std::invalid_argument(
                "MIDI export requires tempo mspq in [1, 16777215], got "
                + std::to_string(tempo.mspq)
            );
        }
        items.push_back({static_cast<u32>(tempo.time), 2u, seq++, i});
    }
    for (std::size_t i = 0; i < score.markers.size(); ++i) {
        const auto& marker = score.markers[i];
        check_non_negative_export_tick(marker.time, "marker");
        if (!marker.text.empty()) {
            items.push_back({static_cast<u32>(marker.time), 3u, seq++, i});
        }
    }

    std::stable_sort(items.begin(), items.end(), [](const MetaItem& lhs, const MetaItem& rhs) {
        return std::tie(lhs.tick, lhs.rank, lhs.seq) < std::tie(rhs.tick, rhs.rank, rhs.seq);
    });

    writer.write_track([&](minimidi::MidiTrackWriter& trk) {
        u64 prev_tick = 0;
        for (const MetaItem& item : items) {
            const u64 delta = static_cast<u64>(item.tick) - prev_tick;
            prev_tick       = item.tick;
            switch (item.rank) {
            case 0u: {
                const auto& ts = score.time_signatures[item.index];
                trk.write_time_signature(delta, {ts.numerator, ts.denominator, 24, 8});
                break;
            }
            case 1u: {
                const auto& ks = score.key_signatures[item.index];
                trk.write_key_signature(delta, {ks.fifths, ks.minor});
                break;
            }
            case 2u: {
                const auto& tempo = score.tempos[item.index];
                trk.write_tempo(delta, static_cast<u32>(tempo.mspq));
                break;
            }
            case 3u: {
                const auto& marker = score.markers[item.index];
                trk.write_text(delta, minimidi::MetaType::Marker, marker.text);
                break;
            }
            default: break;
            }
        }
    });
}

// Validate a track and write it to writer if it contains any exportable event.
// Returns true iff a MIDI track was emitted (so melodic channel allocation counts only emitted
// melodic tracks).
inline bool write_instrument_track(
    minimidi::MidiFileWriter& writer, const Track<Tick>& track, const u8 channel
) {
    if (track.program > 127u) {
        throw std::invalid_argument("MIDI export: track program must be in [0, 127]");
    }

    bool has_exportable = false;
    for (const auto& note : track.notes) {
        check_non_negative_export_tick(note.time, "Note");
        if (note.duration < 0) {
            throw std::invalid_argument("MIDI export: note duration must be non-negative");
        }
        if (note.pitch < 0 || note.pitch > 127 || note.velocity < 0 || note.velocity > 127) {
            throw std::invalid_argument("MIDI export: note pitch/velocity must be in [0, 127]");
        }
        (void)note.end();   // throws std::overflow_error if time + duration overflows i32
        if (!note.is_silent()) { has_exportable = true; }
    }
    for (const auto& cc : track.controls) {
        check_non_negative_export_tick(cc.time, "ControlChange");
        if (cc.number > 127u || cc.value > 127u) {
            throw std::invalid_argument("MIDI export: control number/value must be in [0, 127]");
        }
        has_exportable = true;
    }
    for (const auto& pb : track.pitch_bends) {
        check_non_negative_export_tick(pb.time, "PitchBend");
        if (pb.value < -8192 || pb.value > 8191) {
            throw std::invalid_argument("MIDI export: pitch bend must be in [-8192, 8191]");
        }
        has_exportable = true;
    }
    for (const auto& lyric : track.lyrics) {
        check_non_negative_export_tick(lyric.time, "lyric");
        if (!lyric.text.empty()) { has_exportable = true; }
    }
    if (!has_exportable) { return false; }

    // Complete deterministic same-tick order (semantics.md#midi-export):
    // 0: TrackName (t=0) -> 1: Lyric -> 2: BankSelect (CC0/CC32) -> 3: ProgramChange ->
    // 4: other ControlChange -> 5: PitchBend -> 6: NoteOff -> 7: NoteOn
    enum class EventKind : u8 {
        TrackName     = 0,
        Lyric         = 1,
        BankSelect    = 2,
        ProgramChange = 3,
        Control       = 4,
        PitchBend     = 5,
        NoteOff       = 6,
        NoteOn        = 7,
    };

    struct TrackItem {
        u32         tick;
        EventKind   kind;
        std::size_t seq;
        std::size_t index;
    };

    vec<TrackItem> items;
    items.reserve(
        track.notes.size() * 2 + track.controls.size() + track.pitch_bends.size()
        + track.lyrics.size() + 4
    );
    std::size_t seq = 0;

    if (!track.name.empty()) { items.push_back({0u, EventKind::TrackName, seq++, 0}); }
    for (std::size_t i = 0; i < track.lyrics.size(); ++i) {
        if (!track.lyrics[i].text.empty()) {
            items.push_back({static_cast<u32>(track.lyrics[i].time), EventKind::Lyric, seq++, i});
        }
    }

    // Initial ProgramChange at tick 0, plus re-emission at every tick t > 0 with CC0/CC32.
    items.push_back({0u, EventKind::ProgramChange, seq++, 0});
    vec<u32> bank_select_ticks;
    for (std::size_t i = 0; i < track.controls.size(); ++i) {
        const auto& cc      = track.controls[i];
        const bool  is_bank = (cc.number == 0u || cc.number == 32u);
        const auto  t       = static_cast<u32>(cc.time);
        if (is_bank && t > 0u) { bank_select_ticks.push_back(t); }
        items.push_back({t, is_bank ? EventKind::BankSelect : EventKind::Control, seq++, i});
    }
    std::sort(bank_select_ticks.begin(), bank_select_ticks.end());
    bank_select_ticks.erase(
        std::unique(bank_select_ticks.begin(), bank_select_ticks.end()), bank_select_ticks.end()
    );
    for (const u32 t : bank_select_ticks) {
        items.push_back({t, EventKind::ProgramChange, seq++, 0});
    }

    for (std::size_t i = 0; i < track.pitch_bends.size(); ++i) {
        items.push_back(
            {static_cast<u32>(track.pitch_bends[i].time), EventKind::PitchBend, seq++, i}
        );
    }
    for (std::size_t i = 0; i < track.notes.size(); ++i) {
        const auto& note = track.notes[i];
        if (note.is_silent()) { continue; }
        const auto start_t = static_cast<u32>(note.time);
        const auto end_t   = static_cast<u32>(note.end());
        items.push_back({end_t, EventKind::NoteOff, seq++, i});
        items.push_back({start_t, EventKind::NoteOn, seq++, i});
    }

    std::stable_sort(items.begin(), items.end(), [](const TrackItem& lhs, const TrackItem& rhs) {
        return std::tie(lhs.tick, lhs.kind, lhs.seq) < std::tie(rhs.tick, rhs.kind, rhs.seq);
    });

    writer.write_track([&](minimidi::MidiTrackWriter& trk) {
        u64 prev_tick = 0;
        for (const TrackItem& item : items) {
            const u64 delta = static_cast<u64>(item.tick) - prev_tick;
            prev_tick       = item.tick;
            switch (item.kind) {
            case EventKind::TrackName: {
                trk.write_text(delta, minimidi::MetaType::TrackName, track.name);
                break;
            }
            case EventKind::Lyric: {
                trk.write_text(delta, minimidi::MetaType::Lyric, track.lyrics[item.index].text);
                break;
            }
            case EventKind::BankSelect:
            case EventKind::Control: {
                const auto& cc = track.controls[item.index];
                trk.write(
                    delta,
                    minimidi::ChannelMessage{channel, minimidi::ControlChange{cc.number, cc.value}}
                );
                break;
            }
            case EventKind::ProgramChange: {
                trk.write(
                    delta, minimidi::ChannelMessage{channel, minimidi::ProgramChange{track.program}}
                );
                break;
            }
            case EventKind::PitchBend: {
                const auto& pb = track.pitch_bends[item.index];
                trk.write(
                    delta,
                    minimidi::ChannelMessage{channel, minimidi::PitchBend::from_value(pb.value)}
                );
                break;
            }
            case EventKind::NoteOff: {
                const auto& note = track.notes[item.index];
                trk.write(
                    delta,
                    minimidi::ChannelMessage{
                        channel,
                        minimidi::NoteOff{
                            static_cast<u8>(note.pitch), static_cast<u8>(note.velocity)
                        },
                    }
                );
                break;
            }
            case EventKind::NoteOn: {
                const auto& note = track.notes[item.index];
                trk.write(
                    delta,
                    minimidi::ChannelMessage{
                        channel,
                        minimidi::NoteOn{
                            static_cast<u8>(note.pitch), static_cast<u8>(note.velocity)
                        },
                    }
                );
                break;
            }
            }
        }
    });
    return true;
}

}   // namespace symusic::detail
