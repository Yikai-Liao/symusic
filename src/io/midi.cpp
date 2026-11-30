#include "symusic/score.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>

#ifdef _MSC_VER
#pragma warning(disable : 4996)
#endif

#include <minimidi/MiniMidi.hpp>

#include "io/common.h"
#include "symusic/detail/event_fields.h"
#include "utils.h"

namespace symusic {

namespace {

constexpr i32 kMaxMidiTpq  = 32767;
constexpr i32 kMaxMidiMspq = 16777215;

[[nodiscard]] bool is_valid_midi7(const u8 value) noexcept { return value <= 0x7Fu; }

void ensure_valid_midi7(const char* const field_name, const u8 value, const bool clamp) {
    if (!clamp && !is_valid_midi7(value)) {
        throw ParseError(
            "MIDI channel data byte " + std::string(field_name) + "=" + std::to_string(value)
            + " exceeds 127"
        );
    }
}

[[noreturn]] SYMUSIC_COLD void throw_midi_time_overflow(const u32 time) {
    throw std::overflow_error(
        "MIDI event time " + std::to_string(time) + " exceeds the 32-bit tick range"
    );
}

struct TrackKey {
    u8 channel;
    u8 program;

    bool operator==(const TrackKey&) const  = default;
    auto operator<=>(const TrackKey&) const = default;
};

struct PendingBankSelect {
    Tick::unit time;
    u8         number;
    u8         value;
};

struct NoteManager {
    struct Slot {
        u32              count = 0;
        std::size_t      index = 0;
        vec<Note<Tick>>* notes = nullptr;
    };

    std::array<Slot, 16 * 128>                                                    slots{};
    std::unordered_map<u16, std::queue<std::pair<std::size_t, vec<Note<Tick>>*>>> overflow;

    void add(
        const u8         channel,
        const u8         pitch,
        const Tick::unit time,
        const i8         velocity,
        vec<Note<Tick>>& notes
    ) {
        const auto key = static_cast<u16>(static_cast<u16>(channel) * 128u + pitch);
        // Placeholder with duration -1; unmatched open notes are removed in finalize().
        Note<Tick> placeholder;
        placeholder.time     = time;
        placeholder.duration = -1;
        placeholder.pitch    = static_cast<i8>(pitch);
        placeholder.velocity = velocity;
        notes.push_back(placeholder);
        const std::size_t idx = notes.size() - 1;

        if (Slot& slot = slots[key]; slot.count++ == 0) {
            slot.index = idx;
            slot.notes = &notes;
        } else {
            overflow.try_emplace(key).first->second.emplace(idx, &notes);
        }
    }

    void end(const u8 channel, const u8 pitch, const Tick::unit end_time) {
        const auto key  = static_cast<u16>(static_cast<u16>(channel) * 128u + pitch);
        Slot&      slot = slots[key];
        if (slot.count == 0 || slot.notes == nullptr) { return; }

        Note<Tick>& note = (*slot.notes)[slot.index];
        note.duration    = detail::sub_time<i32>(end_time, note.time);

        if (--slot.count > 0) {
            auto& [new_idx, new_notes] = overflow[key].front();
            slot.index                 = new_idx;
            slot.notes                 = new_notes;
            overflow[key].pop();
        }
    }
};

class MidiTrackAccumulator {
public:
    explicit MidiTrackAccumulator(const std::size_t reserve_hint) : reserve_hint_(reserve_hint) {}

    void flush_pending_bank_select(const u8 channel) {
        auto& pending = pending_bank_select_[channel];
        if (pending.empty()) { return; }
        Track<Tick>& track = get_or_create(channel);
        for (const auto& cc : pending) {
            track.controls.emplace_back(cc.time, cc.number, cc.value);
        }
        pending.clear();
    }

    void flush_pending_bank_select_before(const u8 channel, const Tick::unit cur_tick) {
        auto& pending = pending_bank_select_[channel];
        if (!pending.empty() && pending.front().time != cur_tick) {
            flush_pending_bank_select(channel);
        }
    }

    void set_program(const u8 channel, const u8 program, const Tick::unit cur_tick) {
        flush_pending_bank_select_before(channel, cur_tick);
        cur_program_[channel] = program;
        if (!first_program_key_.has_value()) { first_program_key_ = TrackKey{channel, program}; }
        // Same-tick CC0/CC32 immediately before ProgramChange attaches to the new group.
        flush_pending_bank_select(channel);
    }

    void add_note(const u8 channel, const u8 pitch, const Tick::unit time, const i8 velocity) {
        flush_pending_bank_select(channel);
        Track<Tick>& track = get_or_create(channel);
        note_manager_.add(channel, pitch, time, velocity, track.notes);
    }

    void end_note(const u8 channel, const u8 pitch, const Tick::unit end_time) {
        flush_pending_bank_select(channel);
        note_manager_.end(channel, pitch, end_time);
    }

    void add_control(const u8 channel, const Tick::unit time, const u8 number, const u8 value) {
        flush_pending_bank_select_before(channel, time);
        if (number == 0 || number == 32) {
            pending_bank_select_[channel].push_back({time, number, value});
            return;
        }
        flush_pending_bank_select(channel);

        if (number == 64) {
            if (value >= 64) {
                if (!sustain_owner_[channel].has_value()) {
                    sustain_owner_[channel] = TrackKey{channel, cur_program_[channel]};
                }
                get_or_create_key(*sustain_owner_[channel])
                    .controls.emplace_back(time, number, value);
            } else {
                const TrackKey key
                    = sustain_owner_[channel].value_or(TrackKey{channel, cur_program_[channel]});
                get_or_create_key(key).controls.emplace_back(time, number, value);
                sustain_owner_[channel].reset();
            }
            return;
        }

        get_or_create(channel).controls.emplace_back(time, number, value);
    }

    void add_pitch_bend(const u8 channel, const Tick::unit time, const i32 value) {
        flush_pending_bank_select(channel);
        get_or_create(channel).pitch_bends.emplace_back(time, value);
    }

    void add_lyric(const Tick::unit time, std::string text) {
        if (text.empty()) { return; }
        track_lyrics_.emplace_back(time, std::move(text));
    }

    void finalize(Score<Tick>& score, const std::string& track_name) {
        for (u8 ch = 0; ch < 16; ++ch) { flush_pending_bank_select(ch); }

        std::optional<TrackKey> earliest_note_key;
        Tick::unit              earliest_note_time = 0;
        for (auto& [key, track] : tracks_) {
            auto& notes = track.notes;
            notes.erase(
                std::remove_if(
                    notes.begin(), notes.end(), [](const Note<Tick>& n) { return n.duration < 0; }
                ),
                notes.end()
            );
            for (const Note<Tick>& note : notes) {
                if (!earliest_note_key.has_value() || note.time < earliest_note_time) {
                    earliest_note_key  = key;
                    earliest_note_time = note.time;
                }
            }
        }

        if (!track_lyrics_.empty()) {
            TrackKey lyric_key{0, 0};
            if (earliest_note_key.has_value()) {
                lyric_key = *earliest_note_key;
            } else if (first_program_key_.has_value()) {
                lyric_key = *first_program_key_;
            }
            auto& target_lyrics = get_or_create_key(lyric_key).lyrics;
            target_lyrics.insert(
                target_lyrics.end(),
                std::make_move_iterator(track_lyrics_.begin()),
                std::make_move_iterator(track_lyrics_.end())
            );
        }

        for (auto& [key, track] : tracks_) {
            if (!track.is_empty()) {
                track.name = track_name;
                score.tracks.push_back(std::move(track));
            }
        }
    }

private:
    Track<Tick>& get_or_create(const u8 channel) {
        return get_or_create_key(TrackKey{channel, cur_program_[channel]});
    }

    Track<Tick>& get_or_create_key(const TrackKey key) {
        auto [it, inserted] = tracks_.try_emplace(key, "", key.program, key.channel == 9);
        if (inserted) { it->second.notes.reserve(reserve_hint_ / 2 + 1); }
        return it->second;
    }

    std::size_t                             reserve_hint_ = 0;
    NoteManager                             note_manager_;
    std::map<TrackKey, Track<Tick>>         tracks_;
    std::array<u8, 16>                      cur_program_{};
    std::array<std::optional<TrackKey>, 16> sustain_owner_{};
    std::array<vec<PendingBankSelect>, 16>  pending_bank_select_{};
    vec<TextEvent<Tick>>                    track_lyrics_;
    std::optional<TrackKey>                 first_program_key_;
};

template<typename Container>
Score<Tick> parse_midi_view(const minimidi::MidiFileView<Container>& midi, const bool clamp) {
    if (midi.format() == minimidi::MidiFormat::MultiSong) {
        throw ParseError("SMF Format 2 is not supported");
    }
    const u16 tpq = midi.ticks_per_quarter();
    if (tpq < 1 || tpq > kMaxMidiTpq) {
        throw ParseError("MIDI tpq must be in [1, 32767], got " + std::to_string(tpq));
    }

    Score<Tick> score(static_cast<i64>(tpq));

    for (const minimidi::TrackView<Container>& midi_track : midi) {
        const std::size_t    hint = midi_track.size / 3 + 100;
        MidiTrackAccumulator acc(hint);
        std::string          track_name;

        for (const auto& msg : midi_track) {
            if (msg.time > static_cast<u32>(std::numeric_limits<i32>::max())) [[unlikely]] {
                throw_midi_time_overflow(msg.time);
            }
            const auto cur_tick = static_cast<Tick::unit>(msg.time);

            switch (msg.type()) {
            case minimidi::MessageType::NoteOn: {
                const auto& note_on = msg.template cast<minimidi::NoteOn>();
                ensure_valid_midi7("pitch", note_on.pitch(), clamp);
                ensure_valid_midi7("velocity", note_on.velocity(), clamp);
                const u8 pitch = std::min<u8>(note_on.pitch(), 127);
                const u8 vel   = std::min<u8>(note_on.velocity(), 127);
                if (vel != 0) {
                    acc.add_note(note_on.channel(), pitch, cur_tick, static_cast<i8>(vel));
                    break;
                }
                acc.end_note(note_on.channel(), pitch, cur_tick);
                break;
            }
            case minimidi::MessageType::NoteOff: {
                const auto& note_off = msg.template cast<minimidi::NoteOff>();
                ensure_valid_midi7("pitch", note_off.pitch(), clamp);
                ensure_valid_midi7("velocity", note_off.velocity(), clamp);
                const u8 pitch = std::min<u8>(note_off.pitch(), 127);
                acc.end_note(note_off.channel(), pitch, cur_tick);
                break;
            }
            case minimidi::MessageType::ProgramChange: {
                const auto& pc = msg.template cast<minimidi::ProgramChange>();
                ensure_valid_midi7("program", pc.program(), clamp);
                acc.set_program(pc.channel(), std::min<u8>(pc.program(), 127), cur_tick);
                break;
            }
            case minimidi::MessageType::ControlChange: {
                const auto& cc = msg.template cast<minimidi::ControlChange>();
                ensure_valid_midi7("control_number", cc.control_number(), clamp);
                ensure_valid_midi7("control_value", cc.control_value(), clamp);
                acc.add_control(
                    cc.channel(),
                    cur_tick,
                    std::min<u8>(cc.control_number(), 127),
                    std::min<u8>(cc.control_value(), 127)
                );
                break;
            }
            case minimidi::MessageType::PitchBend: {
                const auto& pb    = msg.template cast<minimidi::PitchBend>();
                i32         value = pb.pitch_bend();
                if (!clamp && (value < -8192 || value > 8191)) {
                    throw ParseError("MIDI pitch bend out of range: " + std::to_string(value));
                }
                value = std::clamp<i32>(value, -8192, 8191);
                acc.add_pitch_bend(pb.channel(), cur_tick, value);
                break;
            }
            case minimidi::MessageType::Meta: {
                const auto& meta = msg.template cast<minimidi::Meta>();
                switch (meta.meta_type()) {
                case minimidi::MetaType::TrackName: {
                    const auto data = meta.meta_value();
                    track_name      = detail::decode_utf8_lossy(
                        std::string_view(reinterpret_cast<const char*>(data.data()), data.size())
                    );
                    break;
                }
                case minimidi::MetaType::TimeSignature: {
                    const auto& ts  = meta.template cast<minimidi::TimeSignature>();
                    const u8    num = ts.numerator();
                    const u8    den = ts.denominator();
                    if (num == 0 || den == 0 || den > 128 || (den & (den - 1)) != 0) {
                        throw ParseError("invalid MIDI TimeSignature meta event");
                    }
                    score.time_signatures.emplace_back(cur_tick, num, den);
                    break;
                }
                case minimidi::MetaType::SetTempo: {
                    const auto mspq
                        = static_cast<i64>(meta.template cast<minimidi::SetTempo>().tempo());
                    if (mspq <= 0) {
                        throw ParseError("invalid MIDI SetTempo meta event with mspq <= 0");
                    }
                    score.tempos.push_back(Tempo<Tick>::from_mspq(cur_tick, mspq));
                    break;
                }
                case minimidi::MetaType::KeySignature: {
                    const auto& ks     = meta.template cast<minimidi::KeySignature>();
                    const i8    fifths = ks.key();
                    const u8    minor  = ks.tonality();
                    if (fifths < -7 || fifths > 7 || minor > 1) {
                        throw ParseError("invalid MIDI KeySignature meta event");
                    }
                    score.key_signatures.emplace_back(cur_tick, fifths, minor != 0);
                    break;
                }
                case minimidi::MetaType::Lyric: {
                    const auto data = meta.meta_value();
                    auto       text = detail::decode_utf8_lossy(
                        std::string_view(reinterpret_cast<const char*>(data.data()), data.size())
                    );
                    acc.add_lyric(cur_tick, std::move(text));
                    break;
                }
                case minimidi::MetaType::Marker: {
                    const auto data = meta.meta_value();
                    auto       text = detail::decode_utf8_lossy(
                        std::string_view(reinterpret_cast<const char*>(data.data()), data.size())
                    );
                    if (!text.empty()) { score.markers.emplace_back(cur_tick, std::move(text)); }
                    break;
                }
                default: break;
                }
                break;
            }
            default: break;
            }
        }
        acc.finalize(score, track_name);
    }

    auto by_time = [](const auto& a, const auto& b) { return a.time < b.time; };
    std::stable_sort(score.time_signatures.begin(), score.time_signatures.end(), by_time);
    std::stable_sort(score.key_signatures.begin(), score.key_signatures.end(), by_time);
    std::stable_sort(score.tempos.begin(), score.tempos.end(), by_time);
    std::stable_sort(score.markers.begin(), score.markers.end(), by_time);
    return score;
}

Score<Tick> parse_midi_tick(const std::span<const u8> bytes, const MidiReadOptions& opts) {
    if (opts.overflow != ByteOverflow::Raise && opts.overflow != ByteOverflow::Clamp) {
        throw std::invalid_argument("invalid ByteOverflow option");
    }
    const bool clamp = (opts.overflow == ByteOverflow::Clamp);
    try {
        if (clamp) {
            const minimidi::MidiFileView<minimidi::container::SmallBytes> midi(
                bytes.data(), bytes.size(), true
            );
            return parse_midi_view(midi, true);
        }
        const minimidi::MidiFileView<std::span<const u8>> midi(bytes.data(), bytes.size());
        return parse_midi_view(midi, false);
    } catch (const ParseError&) { throw; } catch (const std::overflow_error&) {
        throw;
    } catch (const std::exception& err) { throw ParseError(err.what()); }
}

void check_non_negative_tick(const Tick::unit t, const char* const kind) {
    if (t < 0) {
        throw std::invalid_argument(
            std::string("MIDI export cannot encode negative ") + kind + " time " + std::to_string(t)
        );
    }
}

struct OrderedMidiMsg {
    u32                 tick;
    u8                  kind_rank;
    std::size_t         seq;
    minimidi::Message<> msg;
};

vec<u8> encode_midi_tick(const Score<Tick>& score) {
    const i32 tpq = score.tpq();
    if (tpq < 1 || tpq > kMaxMidiTpq) {
        throw std::invalid_argument(
            "MIDI export requires tpq in [1, 32767], got " + std::to_string(tpq)
        );
    }

    minimidi::MidiFile<> midi{minimidi::MidiFormat::MultiTrack, 0, static_cast<u16>(tpq)};

    // Track 0 (meta track): TimeSignature -> KeySignature -> Tempo -> Marker
    {
        vec<OrderedMidiMsg> ordered;
        std::size_t         seq = 0;
        for (const auto& ts : score.time_signatures) {
            check_non_negative_tick(ts.time, "TimeSignature");
            if (ts.numerator == 0 || ts.denominator == 0 || ts.denominator > 128
                || (ts.denominator & (ts.denominator - 1)) != 0) {
                throw std::invalid_argument("MIDI export: invalid TimeSignature");
            }
            ordered.push_back(
                {static_cast<u32>(ts.time),
                 0,
                 seq++,
                 minimidi::TimeSignature(static_cast<u32>(ts.time), ts.numerator, ts.denominator)}
            );
        }
        for (const auto& ks : score.key_signatures) {
            check_non_negative_tick(ks.time, "KeySignature");
            if (ks.fifths < -7 || ks.fifths > 7) {
                throw std::invalid_argument("MIDI export: invalid KeySignature fifths");
            }
            ordered.push_back(
                {static_cast<u32>(ks.time),
                 1,
                 seq++,
                 minimidi::KeySignature(static_cast<u32>(ks.time), ks.fifths, ks.minor ? 1 : 0)}
            );
        }
        for (const auto& tempo : score.tempos) {
            check_non_negative_tick(tempo.time, "Tempo");
            if (tempo.mspq < 1 || tempo.mspq > kMaxMidiMspq) {
                throw std::invalid_argument(
                    "MIDI export requires tempo mspq in [1, 16777215], got "
                    + std::to_string(tempo.mspq)
                );
            }
            ordered.push_back(
                {static_cast<u32>(tempo.time),
                 2,
                 seq++,
                 minimidi::SetTempo(static_cast<u32>(tempo.time), static_cast<u32>(tempo.mspq))}
            );
        }
        for (const auto& marker : score.markers) {
            check_non_negative_tick(marker.time, "marker");
            if (marker.text.empty()) { continue; }
            ordered.push_back(
                {static_cast<u32>(marker.time),
                 3,
                 seq++,
                 minimidi::Marker(static_cast<u32>(marker.time), marker.text)}
            );
        }
        std::stable_sort(
            ordered.begin(), ordered.end(), [](const OrderedMidiMsg& a, const OrderedMidiMsg& b) {
                return std::tie(a.tick, a.kind_rank, a.seq) < std::tie(b.tick, b.kind_rank, b.seq);
            }
        );
        minimidi::Messages<> msgs;
        msgs.reserve(ordered.size());
        for (auto& item : ordered) { msgs.push_back(std::move(item.msg)); }
        midi.tracks.emplace_back(std::move(msgs));
    }

    constexpr std::array<u8, 15> kMelodicChannels{
        0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15
    };
    std::size_t melodic_idx = 0;

    for (const Track<Tick>& track : score.tracks) {
        if (track.program > 127) {
            throw std::invalid_argument("MIDI export: track program must be in [0, 127]");
        }

        // Validate every event on the track even if omitted, and determine if exportable.
        bool has_exportable = false;
        for (const auto& note : track.notes) {
            check_non_negative_tick(note.time, "Note");
            if (note.duration < 0) {
                throw std::invalid_argument("MIDI export: note duration must be non-negative");
            }
            if (note.pitch < 0 || note.pitch > 127 || note.velocity < 0 || note.velocity > 127) {
                throw std::invalid_argument("MIDI export: note pitch/velocity must be in [0, 127]");
            }
            (void)note.end();   // throws std::overflow_error on i32 overflow
            if (!note.is_silent()) { has_exportable = true; }
        }
        for (const auto& cc : track.controls) {
            check_non_negative_tick(cc.time, "ControlChange");
            if (cc.number > 127 || cc.value > 127) {
                throw std::invalid_argument(
                    "MIDI export: control number/value must be in [0, 127]"
                );
            }
            has_exportable = true;
        }
        for (const auto& pb : track.pitch_bends) {
            check_non_negative_tick(pb.time, "PitchBend");
            if (pb.value < -8192 || pb.value > 8191) {
                throw std::invalid_argument("MIDI export: pitch bend must be in [-8192, 8191]");
            }
            has_exportable = true;
        }
        for (const auto& lyric : track.lyrics) {
            check_non_negative_tick(lyric.time, "lyric");
            if (!lyric.text.empty()) { has_exportable = true; }
        }
        if (!has_exportable) { continue; }

        const u8 channel
            = track.is_drum ? u8{9} : kMelodicChannels[melodic_idx++ % kMelodicChannels.size()];

        // Complete same-tick order per semantics.md#midi-export:
        // 0: TrackName (t=0) -> 1: Lyric -> 2: BankSelect (CC0/CC32) -> 3: ProgramChange ->
        // 4: other ControlChange -> 5: PitchBend -> 6: NoteOff -> 7: NoteOn
        vec<OrderedMidiMsg> ordered;
        ordered.reserve(
            track.notes.size() * 2 + track.controls.size() + track.pitch_bends.size()
            + track.lyrics.size() + 4
        );
        std::size_t seq = 0;

        if (!track.name.empty()) {
            ordered.push_back({0, 0, seq++, minimidi::TrackName(0, track.name)});
        }
        for (const auto& lyric : track.lyrics) {
            if (lyric.text.empty()) { continue; }
            ordered.push_back(
                {static_cast<u32>(lyric.time),
                 1,
                 seq++,
                 minimidi::Lyric(static_cast<u32>(lyric.time), lyric.text)}
            );
        }

        // Initial ProgramChange at tick 0 plus re-emission at any tick t > 0 with CC0/CC32.
        ordered.push_back({0, 3, seq++, minimidi::ProgramChange(0, channel, track.program)});
        vec<u32> bank_select_ticks;
        for (const auto& cc : track.controls) {
            const bool is_bank = (cc.number == 0 || cc.number == 32);
            const auto t       = static_cast<u32>(cc.time);
            if (is_bank && t > 0) { bank_select_ticks.push_back(t); }
            ordered.push_back(
                {t,
                 is_bank ? u8{2} : u8{4},
                 seq++,
                 minimidi::ControlChange(t, channel, cc.number, cc.value)}
            );
        }
        std::sort(bank_select_ticks.begin(), bank_select_ticks.end());
        bank_select_ticks.erase(
            std::unique(bank_select_ticks.begin(), bank_select_ticks.end()), bank_select_ticks.end()
        );
        for (const u32 t : bank_select_ticks) {
            ordered.push_back({t, 3, seq++, minimidi::ProgramChange(t, channel, track.program)});
        }

        for (const auto& pb : track.pitch_bends) {
            const auto t = static_cast<u32>(pb.time);
            ordered.push_back(
                {t, 5, seq++, minimidi::PitchBend(t, channel, static_cast<i16>(pb.value))}
            );
        }
        for (const auto& note : track.notes) {
            if (note.is_silent()) { continue; }
            const auto start_t = static_cast<u32>(note.time);
            const auto end_t   = static_cast<u32>(note.end());
            ordered.push_back(
                {end_t,
                 6,
                 seq++,
                 minimidi::NoteOff(
                     end_t, channel, static_cast<u8>(note.pitch), static_cast<u8>(note.velocity)
                 )}
            );
            ordered.push_back(
                {start_t,
                 7,
                 seq++,
                 minimidi::NoteOn(
                     start_t, channel, static_cast<u8>(note.pitch), static_cast<u8>(note.velocity)
                 )}
            );
        }

        std::stable_sort(
            ordered.begin(), ordered.end(), [](const OrderedMidiMsg& a, const OrderedMidiMsg& b) {
                return std::tie(a.tick, a.kind_rank, a.seq) < std::tie(b.tick, b.kind_rank, b.seq);
            }
        );

        minimidi::Messages<> msgs;
        msgs.reserve(ordered.size());
        for (auto& item : ordered) { msgs.push_back(std::move(item.msg)); }
        midi.tracks.emplace_back(std::move(msgs));
    }

    if (midi.tracks.size() > 65535) {
        throw std::overflow_error("MIDI export track count exceeds uint16_t limit (65535)");
    }

    return midi.to_bytes_sorted();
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
