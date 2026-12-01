#pragma once

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "score_impl.h"
#include "symusic/detail/event_fields.h"
#include "symusic/score.h"
#include "utils.h"

namespace symusic::detail::syms {

inline constexpr std::array<u8, 4> MAGIC{'S', 'Y', 'M', 'S'};

inline constexpr std::size_t HEADER_SIZE             = 32;
inline constexpr std::size_t DIR_ENTRY_SIZE          = 24;
inline constexpr std::size_t SECTION_ALIGNMENT       = 8;
inline constexpr std::size_t MAX_SECTIONS            = 10;
inline constexpr std::size_t SCORE_RECORD_SIZE       = 80;
inline constexpr std::size_t TRACK_RECORD_SIZE       = 88;
inline constexpr std::size_t NOTE_RECORD_SIZE        = 12;
inline constexpr std::size_t CONTROL_RECORD_SIZE     = 8;
inline constexpr std::size_t PITCH_BEND_RECORD_SIZE  = 8;
inline constexpr std::size_t TEMPO_RECORD_SIZE       = 8;
inline constexpr std::size_t TIME_SIG_RECORD_SIZE    = 8;
inline constexpr std::size_t KEY_SIG_RECORD_SIZE     = 8;
inline constexpr std::size_t PEDAL_RECORD_SIZE       = 8;
inline constexpr std::size_t TEXT_RECORD_SIZE        = 24;
inline constexpr std::size_t STRING_BLOB_RECORD_SIZE = 1;

inline constexpr std::size_t HEADER_VERSION        = 4;
inline constexpr std::size_t HEADER_TOTAL_SIZE     = 8;
inline constexpr std::size_t HEADER_TPQ            = 16;
inline constexpr std::size_t HEADER_TTYPE          = 20;
inline constexpr std::size_t HEADER_ROOT           = 21;
inline constexpr std::size_t HEADER_SECTION_COUNT  = 22;
inline constexpr std::size_t HEADER_PAD            = 24;
inline constexpr std::size_t DIRECTORY_RECORD_SIZE = 2;
inline constexpr std::size_t DIRECTORY_PAD         = 4;
inline constexpr std::size_t DIRECTORY_OFFSET      = 8;
inline constexpr std::size_t DIRECTORY_COUNT       = 16;
inline constexpr std::size_t RANGE_COUNT           = 8;
inline constexpr std::size_t TRACK_PROGRAM         = 16;
inline constexpr std::size_t TRACK_IS_DRUM         = 17;
inline constexpr std::size_t TRACK_PAD             = 18;
inline constexpr std::size_t TRACK_NOTES           = 24;
inline constexpr std::size_t TRACK_CONTROLS        = 40;
inline constexpr std::size_t TRACK_PITCH_BENDS     = 56;
inline constexpr std::size_t TRACK_LYRICS          = 72;
inline constexpr std::size_t SCORE_TEMPOS          = 16;
inline constexpr std::size_t SCORE_TIME_SIGNATURES = 32;
inline constexpr std::size_t SCORE_KEY_SIGNATURES  = 48;
inline constexpr std::size_t SCORE_MARKERS         = 64;
inline constexpr std::size_t NOTE_DURATION         = 4;
inline constexpr std::size_t NOTE_PITCH            = 8;
inline constexpr std::size_t NOTE_VELOCITY         = 9;
inline constexpr std::size_t NOTE_PAD              = 10;
inline constexpr std::size_t CONTROL_NUMBER        = 4;
inline constexpr std::size_t CONTROL_VALUE         = 5;
inline constexpr std::size_t CONTROL_PAD           = 6;
inline constexpr std::size_t PITCH_BEND_VALUE      = 4;
inline constexpr std::size_t TEMPO_MSPQ            = 4;
inline constexpr std::size_t TIME_SIG_NUMERATOR    = 4;
inline constexpr std::size_t TIME_SIG_DENOMINATOR  = 5;
inline constexpr std::size_t TIME_SIG_PAD          = 6;
inline constexpr std::size_t KEY_SIG_FIFTHS        = 4;
inline constexpr std::size_t KEY_SIG_MINOR         = 5;
inline constexpr std::size_t KEY_SIG_PAD           = 6;
inline constexpr std::size_t PEDAL_DURATION        = 4;
inline constexpr std::size_t TEXT_PAD              = 4;
inline constexpr std::size_t TEXT_STRING_REF       = 8;

enum class WireTType : u8 {
    Tick    = 0,
    Quarter = 1,
    Second  = 2,
};

enum class RootKind : u8 {
    Score            = 0,
    Track            = 1,
    TrackList        = 2,
    NumericEventList = 3,
    TextEventList    = 4,
};

enum class SectionKind : u16 {
    Score         = 1,
    Track         = 2,
    Note          = 3,
    Control       = 4,
    PitchBend     = 5,
    Tempo         = 6,
    TimeSignature = 7,
    KeySignature  = 8,
    Pedal         = 9,
    Text          = 10,
    StringBlob    = 11,
};

template<TType T>
inline constexpr WireTType WIRE_TTYPE = []() constexpr {
    if constexpr (std::same_as<T, Tick>) {
        return WireTType::Tick;
    } else if constexpr (std::same_as<T, Quarter>) {
        return WireTType::Quarter;
    } else {
        return WireTType::Second;
    }
}();

template<TimeEvent E>
inline constexpr SectionKind EVENT_SECTION_KIND = []() constexpr {
    using T = typename E::ttype;
    if constexpr (std::same_as<E, Note<T>>) {
        return SectionKind::Note;
    } else if constexpr (std::same_as<E, ControlChange<T>>) {
        return SectionKind::Control;
    } else if constexpr (std::same_as<E, PitchBend<T>>) {
        return SectionKind::PitchBend;
    } else if constexpr (std::same_as<E, Tempo<T>>) {
        return SectionKind::Tempo;
    } else if constexpr (std::same_as<E, TimeSignature<T>>) {
        return SectionKind::TimeSignature;
    } else if constexpr (std::same_as<E, KeySignature<T>>) {
        return SectionKind::KeySignature;
    } else if constexpr (std::same_as<E, Pedal<T>>) {
        return SectionKind::Pedal;
    } else {
        return SectionKind::Text;
    }
}();

inline constexpr std::array<SectionKind, 10> SCORE_SECTIONS{
    SectionKind::Score,
    SectionKind::Track,
    SectionKind::Note,
    SectionKind::Control,
    SectionKind::PitchBend,
    SectionKind::Tempo,
    SectionKind::TimeSignature,
    SectionKind::KeySignature,
    SectionKind::Text,
    SectionKind::StringBlob,
};

inline constexpr std::array<SectionKind, 6> TRACK_SECTIONS{
    SectionKind::Track,
    SectionKind::Note,
    SectionKind::Control,
    SectionKind::PitchBend,
    SectionKind::Text,
    SectionKind::StringBlob,
};

inline constexpr std::array<SectionKind, 2> TEXT_LIST_SECTIONS{
    SectionKind::Text,
    SectionKind::StringBlob,
};

[[nodiscard]] constexpr u16 record_size_for(const SectionKind kind) noexcept {
    switch (kind) {
    case SectionKind::Score: return SCORE_RECORD_SIZE;
    case SectionKind::Track: return TRACK_RECORD_SIZE;
    case SectionKind::Note: return NOTE_RECORD_SIZE;
    case SectionKind::Control: return CONTROL_RECORD_SIZE;
    case SectionKind::PitchBend: return PITCH_BEND_RECORD_SIZE;
    case SectionKind::Tempo: return TEMPO_RECORD_SIZE;
    case SectionKind::TimeSignature: return TIME_SIG_RECORD_SIZE;
    case SectionKind::KeySignature: return KEY_SIG_RECORD_SIZE;
    case SectionKind::Pedal: return PEDAL_RECORD_SIZE;
    case SectionKind::Text: return TEXT_RECORD_SIZE;
    case SectionKind::StringBlob: return STRING_BLOB_RECORD_SIZE;
    }
    return 0;
}

[[nodiscard]] constexpr const char* section_name(const SectionKind kind) noexcept {
    switch (kind) {
    case SectionKind::Score: return "SEC_SCORE";
    case SectionKind::Track: return "SEC_TRACK";
    case SectionKind::Note: return "SEC_NOTE";
    case SectionKind::Control: return "SEC_CONTROL";
    case SectionKind::PitchBend: return "SEC_PITCH_BEND";
    case SectionKind::Tempo: return "SEC_TEMPO";
    case SectionKind::TimeSignature: return "SEC_TIME_SIGNATURE";
    case SectionKind::KeySignature: return "SEC_KEY_SIGNATURE";
    case SectionKind::Pedal: return "SEC_PEDAL";
    case SectionKind::Text: return "SEC_TEXT";
    case SectionKind::StringBlob: return "SEC_STRING_BLOB";
    }
    return "SEC_UNKNOWN";
}

[[nodiscard]] constexpr u16 expected_section_count(const RootKind kind) noexcept {
    switch (kind) {
    case RootKind::Score: return 10;
    case RootKind::Track: return 6;
    case RootKind::TrackList: return 6;
    case RootKind::NumericEventList: return 1;
    case RootKind::TextEventList: return 2;
    }
    return 0;
}

template<typename Int>
[[nodiscard]] constexpr Int swap_bytes(const Int value) noexcept {
    using U     = std::make_unsigned_t<Int>;
    const U raw = static_cast<U>(value);
    if constexpr (sizeof(U) == 1) {
        return value;
    } else if constexpr (sizeof(U) == 2) {
        return static_cast<Int>((raw >> 8u) | (raw << 8u));
    } else if constexpr (sizeof(U) == 4) {
        const U swapped = ((raw & 0x000000FFu) << 24u) | ((raw & 0x0000FF00u) << 8u)
                          | ((raw & 0x00FF0000u) >> 8u) | ((raw & 0xFF000000u) >> 24u);
        return static_cast<Int>(swapped);
    } else {
        const U swapped
            = ((raw & 0x00000000000000FFull) << 56u) | ((raw & 0x000000000000FF00ull) << 40u)
              | ((raw & 0x0000000000FF0000ull) << 24u) | ((raw & 0x00000000FF000000ull) << 8u)
              | ((raw & 0x000000FF00000000ull) >> 8u) | ((raw & 0x0000FF0000000000ull) >> 24u)
              | ((raw & 0x00FF000000000000ull) >> 40u) | ((raw & 0xFF00000000000000ull) >> 56u);
        return static_cast<Int>(swapped);
    }
}

template<typename Int>
[[nodiscard]] inline Int load_le(const u8* const src) noexcept {
    static_assert(std::is_integral_v<Int>);
    Int value{};
    std::memcpy(&value, src, sizeof(Int));
    if constexpr (std::endian::native == std::endian::big) { value = swap_bytes(value); }
    return value;
}

template<typename Int>
inline void store_le(u8* const dst, Int value) noexcept {
    static_assert(std::is_integral_v<Int>);
    if constexpr (std::endian::native == std::endian::big) { value = swap_bytes(value); }
    std::memcpy(dst, &value, sizeof(Int));
}

template<TType T>
[[nodiscard]] inline u32 encode_time_bits(const typename T::unit value) noexcept {
    return std::bit_cast<u32>(value);
}

template<TType T>
[[nodiscard]] inline typename T::unit decode_time_bits(const u32 bits) noexcept {
    return std::bit_cast<typename T::unit>(bits);
}

[[nodiscard]] std::size_t checked_add_size(
    const std::size_t a, const std::size_t b, const char* const context
);

[[nodiscard]] inline std::size_t checked_align8(
    const std::size_t offset, const char* const context
) {
    const std::size_t rem = offset & (SECTION_ALIGNMENT - 1);
    if (rem == 0) { return offset; }
    return checked_add_size(offset, SECTION_ALIGNMENT - rem, context);
}

inline void require_zero_bytes(
    const u8* const data, const std::size_t count, const char* const context
) {
    u8 mask = 0;
    for (std::size_t i = 0; i < count; ++i) { mask |= data[i]; }
    if (mask != 0) [[unlikely]] {
        throw std::invalid_argument(std::string("SYMS ") + context + " padding must be zero");
    }
}

[[nodiscard]] inline bool is_utf8_continuation(const u8 byte) noexcept {
    return (byte & 0xC0u) == 0x80u;
}

template<typename Container>
struct Traverse {
    static void each(const Container& items, auto&& fn) {
        for (const auto& item : items) { fn(item); }
    }
};

template<typename Container>
void for_each_item(const Container& items, auto&& fn) {
    Traverse<Container>::each(items, fn);
}

struct SectionEntry {
    SectionKind kind        = SectionKind::Score;
    u16         record_size = 0;
    u64         offset      = 0;
    u64         count       = 0;
};

struct SectionLayout {
    std::array<SectionEntry, MAX_SECTIONS> entries{};
    u16                                    section_count = 0;
    std::size_t                            total_size    = 0;
};

[[nodiscard]] SectionLayout plan_sections(
    const std::span<const SectionKind> kinds, const std::span<const u64> counts
);

void write_header_and_directory(
    u8* const            dst,
    const i32            tpq,
    const WireTType      ttype,
    const RootKind       root_kind,
    const SectionLayout& layout
) noexcept;

// --- Per-event encode helpers (validates fields & writes zeroed padding) ---

template<TType T>
inline void write_event_record(u8* const dst, const Note<T>& e) {
    const auto t = checked_event_field<Note<T>, 0>(e.time);
    const auto d = checked_event_field<Note<T>, 1>(e.duration);
    const auto p = checked_event_field<Note<T>, 2>(e.pitch);
    const auto v = checked_event_field<Note<T>, 3>(e.velocity);
    store_le<u32>(dst, encode_time_bits<T>(t));
    store_le<u32>(dst + NOTE_DURATION, encode_time_bits<T>(d));
    dst[NOTE_PITCH]    = static_cast<u8>(p);
    dst[NOTE_VELOCITY] = static_cast<u8>(v);
    std::memset(dst + NOTE_PAD, 0, 2);
}

template<TType T>
inline void write_event_record(u8* const dst, const ControlChange<T>& e) {
    const auto t = checked_event_field<ControlChange<T>, 0>(e.time);
    const auto n = checked_event_field<ControlChange<T>, 1>(e.number);
    const auto v = checked_event_field<ControlChange<T>, 2>(e.value);
    store_le<u32>(dst, encode_time_bits<T>(t));
    dst[CONTROL_NUMBER] = n;
    dst[CONTROL_VALUE]  = v;
    std::memset(dst + CONTROL_PAD, 0, 2);
}

template<TType T>
inline void write_event_record(u8* const dst, const PitchBend<T>& e) {
    const auto t = checked_event_field<PitchBend<T>, 0>(e.time);
    const auto v = checked_event_field<PitchBend<T>, 1>(e.value);
    store_le<u32>(dst, encode_time_bits<T>(t));
    store_le<i32>(dst + PITCH_BEND_VALUE, v);
}

template<TType T>
inline void write_event_record(u8* const dst, const Tempo<T>& e) {
    const auto t = checked_event_field<Tempo<T>, 0>(e.time);
    const auto m = checked_event_field<Tempo<T>, 1>(e.mspq);
    store_le<u32>(dst, encode_time_bits<T>(t));
    store_le<i32>(dst + TEMPO_MSPQ, m);
}

template<TType T>
inline void write_event_record(u8* const dst, const TimeSignature<T>& e) {
    const auto t = checked_event_field<TimeSignature<T>, 0>(e.time);
    const auto n = checked_event_field<TimeSignature<T>, 1>(e.numerator);
    const auto d = checked_event_field<TimeSignature<T>, 2>(e.denominator);
    store_le<u32>(dst, encode_time_bits<T>(t));
    dst[TIME_SIG_NUMERATOR]   = n;
    dst[TIME_SIG_DENOMINATOR] = d;
    std::memset(dst + TIME_SIG_PAD, 0, 2);
}

template<TType T>
inline void write_event_record(u8* const dst, const KeySignature<T>& e) {
    const auto t = checked_event_field<KeySignature<T>, 0>(e.time);
    const auto f = checked_event_field<KeySignature<T>, 1>(e.fifths);
    store_le<u32>(dst, encode_time_bits<T>(t));
    dst[KEY_SIG_FIFTHS] = static_cast<u8>(f);
    dst[KEY_SIG_MINOR]  = e.minor ? u8{1} : u8{0};
    std::memset(dst + KEY_SIG_PAD, 0, 2);
}

template<TType T>
inline void write_event_record(u8* const dst, const Pedal<T>& e) {
    const auto t = checked_event_field<Pedal<T>, 0>(e.time);
    const auto d = checked_event_field<Pedal<T>, 1>(e.duration);
    store_le<u32>(dst, encode_time_bits<T>(t));
    store_le<u32>(dst + PEDAL_DURATION, encode_time_bits<T>(d));
}

template<TimeEvent E, typename Container>
inline void write_numeric_events(u8* dst, const Container& events) {
    constexpr std::size_t REC_SIZE = record_size_for(EVENT_SECTION_KIND<E>);
    for_each_item(events, [&](const E& event) {
        write_event_record(dst, event);
        dst += REC_SIZE;
    });
}

inline void validate_utf8_encode(const std::string_view text, const char* const field_name) {
    if (!is_valid_utf8(text)) [[unlikely]] {
        throw std::invalid_argument(std::string("SYMS ") + field_name + " must be valid UTF-8");
    }
}

template<TType T, typename TextContainer>
inline void write_text_events(
    u8*&                 text_dst,
    u8* const            blob_base,
    u64&                 blob_cursor,
    const TextContainer& events,
    const char* const    field_name
) {
    for_each_item(events, [&](const TextEvent<T>& event) {
        const auto t = checked_event_field<TextEvent<T>, 0>(event.time);
        validate_utf8_encode(event.text, field_name);
        const auto len = static_cast<u64>(event.text.size());
        store_le<u32>(text_dst, encode_time_bits<T>(t));
        std::memset(text_dst + TEXT_PAD, 0, 4);
        store_le<u64>(text_dst + TEXT_STRING_REF, blob_cursor);
        store_le<u64>(text_dst + TEXT_STRING_REF + RANGE_COUNT, len);
        if (len > 0) {
            std::memcpy(blob_base + blob_cursor, event.text.data(), static_cast<std::size_t>(len));
            blob_cursor += len;
        }
        text_dst += TEXT_RECORD_SIZE;
    });
}

inline void write_range(u8* const dst, const u64 first, const u64 count) noexcept {
    store_le<u64>(dst, first);
    store_le<u64>(dst + RANGE_COUNT, count);
}

// --- Two-pass sizing & writing for all 5 root kinds ---

struct TrackSections {
    const SectionEntry& track;
    const SectionEntry& note;
    const SectionEntry& ctrl;
    const SectionEntry& bend;
    const SectionEntry& text;
    const SectionEntry& blob;
};

[[nodiscard]] inline TrackSections track_sections(
    const std::array<SectionEntry, MAX_SECTIONS>& entries, std::size_t section_count
) {
    const auto first = section_count == SCORE_SECTIONS.size() ? 1 : 0;
    return {
        entries[first],
        entries[first + 1],
        entries[first + 2],
        entries[first + 3],
        entries[section_count - 2],
        entries[section_count - 1]
    };
}

template<TType T, typename TrackRange, typename Marks>
[[nodiscard]] auto count_track_sections(const TrackRange& tracks, const Marks& marks) {
    std::size_t notes    = 0;
    std::size_t controls = 0;
    std::size_t bends    = 0;
    std::size_t texts    = marks.size();
    std::size_t strings  = 0;
    for_each_item(marks, [&](const TextEvent<T>& marker) {
        strings = checked_add_size(strings, marker.text.size(), "string blob");
    });
    for_each_item(tracks, [&](const auto& track) {
        notes    = checked_add_size(notes, stored_range(track.notes).size(), "notes");
        controls = checked_add_size(controls, stored_range(track.controls).size(), "controls");
        bends    = checked_add_size(bends, stored_range(track.pitch_bends).size(), "pitch_bends");
        const auto& lyrics = stored_range(track.lyrics);
        texts              = checked_add_size(texts, lyrics.size(), "lyrics");
        strings            = checked_add_size(strings, track.name.size(), "string blob");
        for_each_item(lyrics, [&](const TextEvent<T>& lyric) {
            strings = checked_add_size(strings, lyric.text.size(), "string blob");
        });
    });
    return std::array<u64, 6>{tracks.size(), notes, controls, bends, texts, strings};
}

template<TType T, typename ScoreLike>
[[nodiscard]] inline SectionLayout plan_score(const ScoreLike& score) {
    const auto [tracks, notes, controls, bends, texts, strings]
        = count_track_sections<T>(stored_range(score.tracks), stored_range(score.markers));
    const std::array<u64, 10> counts{
        1,
        tracks,
        notes,
        controls,
        bends,
        stored_range(score.tempos).size(),
        stored_range(score.time_signatures).size(),
        stored_range(score.key_signatures).size(),
        texts,
        strings,
    };
    return plan_sections(SCORE_SECTIONS, counts);
}

template<TType T, typename TrackRange, typename Marks>
inline void write_tracks(
    const TrackRange& tracks, const Marks& marks, const TrackSections& sections, u8* base
) {
    u8*       track_dst = sections.track.count > 0 ? base + sections.track.offset : nullptr;
    u8*       note_dst  = sections.note.count > 0 ? base + sections.note.offset : nullptr;
    u8*       ctrl_dst  = sections.ctrl.count > 0 ? base + sections.ctrl.offset : nullptr;
    u8*       bend_dst  = sections.bend.count > 0 ? base + sections.bend.offset : nullptr;
    u8*       text_dst  = sections.text.count > 0 ? base + sections.text.offset : nullptr;
    u8* const blob_base = sections.blob.count > 0 ? base + sections.blob.offset : nullptr;

    u64 note_cursor  = 0;
    u64 ctrl_cursor  = 0;
    u64 bend_cursor  = 0;
    u64 lyric_cursor = static_cast<u64>(marks.size());
    u64 blob_cursor  = 0;

    for_each_item(tracks, [&](const auto& tr) {
        validate_utf8_encode(tr.name, "track name");
        const auto name_len = static_cast<u64>(tr.name.size());
        store_le<u64>(track_dst, blob_cursor);
        store_le<u64>(track_dst + RANGE_COUNT, name_len);
        if (name_len > 0) {
            std::memcpy(
                blob_base + blob_cursor, tr.name.data(), static_cast<std::size_t>(name_len)
            );
            blob_cursor += name_len;
        }
        track_dst[TRACK_PROGRAM] = checked_program(tr.program);
        track_dst[TRACK_IS_DRUM] = tr.is_drum ? u8{1} : u8{0};
        std::memset(track_dst + TRACK_PAD, 0, 6);

        const auto& tr_notes  = stored_range(tr.notes);
        const auto& tr_ctrls  = stored_range(tr.controls);
        const auto& tr_bends  = stored_range(tr.pitch_bends);
        const auto& tr_lyrics = stored_range(tr.lyrics);

        const auto nc = static_cast<u64>(tr_notes.size());
        const auto cc = static_cast<u64>(tr_ctrls.size());
        const auto bc = static_cast<u64>(tr_bends.size());
        const auto lc = static_cast<u64>(tr_lyrics.size());

        write_range(track_dst + TRACK_NOTES, note_cursor, nc);
        write_range(track_dst + TRACK_CONTROLS, ctrl_cursor, cc);
        write_range(track_dst + TRACK_PITCH_BENDS, bend_cursor, bc);
        write_range(track_dst + TRACK_LYRICS, lyric_cursor, lc);

        if (nc > 0) {
            write_numeric_events<Note<T>>(note_dst + note_cursor * NOTE_RECORD_SIZE, tr_notes);
            note_cursor += nc;
        }
        if (cc > 0) {
            write_numeric_events<ControlChange<T>>(
                ctrl_dst + ctrl_cursor * CONTROL_RECORD_SIZE, tr_ctrls
            );
            ctrl_cursor += cc;
        }
        if (bc > 0) {
            write_numeric_events<PitchBend<T>>(
                bend_dst + bend_cursor * PITCH_BEND_RECORD_SIZE, tr_bends
            );
            bend_cursor += bc;
        }
        lyric_cursor += lc;
        track_dst += TRACK_RECORD_SIZE;
    });

    if (!marks.empty()) {
        write_text_events<T>(text_dst, blob_base, blob_cursor, marks, "marker text");
    }
    for_each_item(tracks, [&](const auto& tr) {
        const auto& tr_lyrics = stored_range(tr.lyrics);
        if (!tr_lyrics.empty()) {
            write_text_events<T>(text_dst, blob_base, blob_cursor, tr_lyrics, "lyric text");
        }
    });
}

template<TType T, typename ScoreLike>
inline void write_score(
    const ScoreLike& score, const i32 tpq, const SectionLayout& layout, std::span<u8> dst
) {
    u8* const base = dst.data();
    write_header_and_directory(base, tpq, WIRE_TTYPE<T>, RootKind::Score, layout);

    const auto& tracks = stored_range(score.tracks);
    const auto& tempos = stored_range(score.tempos);
    const auto& ts     = stored_range(score.time_signatures);
    const auto& ks     = stored_range(score.key_signatures);
    const auto& marks  = stored_range(score.markers);

    // SEC_SCORE (index 0)
    u8* const score_rec = base + layout.entries[0].offset;
    write_range(score_rec, 0, static_cast<u64>(tracks.size()));
    write_range(score_rec + SCORE_TEMPOS, 0, static_cast<u64>(tempos.size()));
    write_range(score_rec + SCORE_TIME_SIGNATURES, 0, static_cast<u64>(ts.size()));
    write_range(score_rec + SCORE_KEY_SIGNATURES, 0, static_cast<u64>(ks.size()));
    write_range(score_rec + SCORE_MARKERS, 0, static_cast<u64>(marks.size()));

    // Score-level numeric sections: Tempo (5), TimeSignature (6), KeySignature (7)
    if (!tempos.empty()) {
        write_numeric_events<Tempo<T>>(base + layout.entries[5].offset, tempos);
    }
    if (!ts.empty()) {
        write_numeric_events<TimeSignature<T>>(base + layout.entries[6].offset, ts);
    }
    if (!ks.empty()) { write_numeric_events<KeySignature<T>>(base + layout.entries[7].offset, ks); }

    write_tracks<T>(tracks, marks, track_sections(layout.entries, SCORE_SECTIONS.size()), base);
}

template<TType T, typename TrackRange>
[[nodiscard]] inline SectionLayout plan_track_range(const TrackRange& tracks) {
    return plan_sections(
        TRACK_SECTIONS, count_track_sections<T>(tracks, std::span<const TextEvent<T>>{})
    );
}

template<TType T, typename TrackRange>
inline void write_track_range(
    const TrackRange& tracks, RootKind root_kind, const SectionLayout& layout, std::span<u8> dst
) {
    write_header_and_directory(dst.data(), 0, WIRE_TTYPE<T>, root_kind, layout);
    write_tracks<T>(
        tracks,
        std::span<const TextEvent<T>>{},
        track_sections(layout.entries, TRACK_SECTIONS.size()),
        dst.data()
    );
}

template<TType T, typename TrackLike>
[[nodiscard]] inline SectionLayout plan_track(const TrackLike& track) {
    return plan_track_range<T>(std::span<const TrackLike, 1>(&track, 1));
}

template<TType T, typename TrackLike>
inline void write_track(const TrackLike& track, const SectionLayout& layout, std::span<u8> dst) {
    write_track_range<T>(std::span<const TrackLike, 1>(&track, 1), RootKind::Track, layout, dst);
}

template<TimeEvent E, typename EventContainer>
    requires(!std::same_as<E, TextEvent<typename E::ttype>>)
[[nodiscard]] inline SectionLayout plan_numeric_event_list(const EventContainer& events) {
    const std::array<SectionKind, 1> kinds{EVENT_SECTION_KIND<E>};
    const std::array<u64, 1>         counts{static_cast<u64>(events.size())};
    return plan_sections(kinds, counts);
}

template<TimeEvent E, typename EventContainer>
    requires(!std::same_as<E, TextEvent<typename E::ttype>>)
inline void write_numeric_event_list(
    const EventContainer& events, const SectionLayout& layout, std::span<u8> dst
) {
    using T        = typename E::ttype;
    u8* const base = dst.data();
    write_header_and_directory(base, 0, WIRE_TTYPE<T>, RootKind::NumericEventList, layout);
    if (layout.entries[0].count > 0) {
        write_numeric_events<E>(base + layout.entries[0].offset, events);
    }
}

template<TType T, typename TextContainer>
[[nodiscard]] inline SectionLayout plan_text_event_list(const TextContainer& events) {
    std::size_t blob_bytes = 0;
    for_each_item(events, [&](const TextEvent<T>& e) {
        blob_bytes = checked_add_size(blob_bytes, e.text.size(), "string blob");
    });
    const std::array<u64, 2> counts{
        static_cast<u64>(events.size()),
        static_cast<u64>(blob_bytes),
    };
    return plan_sections(TEXT_LIST_SECTIONS, counts);
}

template<TType T, typename TextContainer>
inline void write_text_event_list(
    const TextContainer& events, const SectionLayout& layout, std::span<u8> dst
) {
    u8* const base = dst.data();
    write_header_and_directory(base, 0, WIRE_TTYPE<T>, RootKind::TextEventList, layout);
    if (layout.entries[0].count > 0) {
        u8*       text_dst = base + layout.entries[0].offset;
        u8* const blob_base
            = layout.entries[1].count > 0 ? base + layout.entries[1].offset : nullptr;
        u64 blob_cursor = 0;
        write_text_events<T>(text_dst, blob_base, blob_cursor, events, "text");
    }
}

// --- Strict canonical decoder ---

struct ParsedHeader {
    i32       tpq           = 0;
    WireTType ttype         = WireTType::Tick;
    RootKind  root_kind     = RootKind::Score;
    u16       section_count = 0;
};

[[nodiscard]] ParsedHeader parse_header(
    const std::span<const u8> bytes, std::optional<RootKind> expected_root = std::nullopt
);

struct ParsedDirectory {
    std::array<SectionEntry, MAX_SECTIONS> entries{};
    u16                                    section_count = 0;
};

[[nodiscard]] ParsedDirectory parse_directory(
    const std::span<const u8> bytes, const std::span<const SectionKind> expected_kinds
);

[[nodiscard]] inline SectionKind inspect_numeric_list_kind(std::span<const u8> bytes) {
    const auto kind = static_cast<SectionKind>(load_le<u16>(bytes.data() + HEADER_SIZE));
    if (kind < SectionKind::Note || kind > SectionKind::Pedal) {
        throw std::invalid_argument("SYMS NumericEventList section kind is invalid");
    }
    return kind;
}

template<TType T, typename Fn>
decltype(auto) dispatch_numeric_event_list(SectionKind kind, Fn&& fn) {
    switch (kind) {
    case SectionKind::Note: return fn.template operator()<Note<T>>();
    case SectionKind::Control: return fn.template operator()<ControlChange<T>>();
    case SectionKind::PitchBend: return fn.template operator()<PitchBend<T>>();
    case SectionKind::Tempo: return fn.template operator()<Tempo<T>>();
    case SectionKind::TimeSignature: return fn.template operator()<TimeSignature<T>>();
    case SectionKind::KeySignature: return fn.template operator()<KeySignature<T>>();
    case SectionKind::Pedal: return fn.template operator()<Pedal<T>>();
    default: throw std::invalid_argument("SYMS NumericEventList section kind is invalid");
    }
}

u64 consume_canonical_range(
    const u8* const src, u64& running, const u64 section_count, const char* const field_name
);

void consume_canonical_string_ref(
    const u8* const   src,
    const u8* const   blob_data,
    const u64         blob_count,
    u64&              running_blob,
    const char* const field_name
);

void validate_whole_blob_utf8(const u8* const blob_data, const u64 blob_count);

template<TType T>
inline void validate_text_section(
    const u8* const     base,
    const SectionEntry& text_sec,
    const u8* const     blob_data,
    const u64           blob_count,
    u64&                running_blob
) {
    if (text_sec.count == 0) { return; }
    const u8* rec = base + text_sec.offset;
    for (u64 i = 0; i < text_sec.count; ++i) {
        require_zero_bytes(rec + TEXT_PAD, 4, "SEC_TEXT record");
        consume_canonical_string_ref(
            rec + TEXT_STRING_REF, blob_data, blob_count, running_blob, "SEC_TEXT"
        );
        const auto time = decode_time_bits<T>(load_le<u32>(rec));
        static_cast<void>(checked_event_field<TextEvent<T>, 0>(time));
        rec += TEXT_RECORD_SIZE;
    }
}

// --- Per-event decode helpers (construct through inline validated constructors) ---

template<TType T>
[[nodiscard]] inline Note<T> decode_record_note(const u8* const src) {
    require_zero_bytes(src + NOTE_PAD, 2, "SEC_NOTE record");
    const auto time = decode_time_bits<T>(load_le<u32>(src));
    const auto dur  = decode_time_bits<T>(load_le<u32>(src + NOTE_DURATION));
    const auto p    = static_cast<i8>(src[NOTE_PITCH]);
    const auto v    = static_cast<i8>(src[NOTE_VELOCITY]);
    return Note<T>(time, dur, static_cast<i64>(p), static_cast<i64>(v));
}

template<TType T>
[[nodiscard]] inline ControlChange<T> decode_record_control(const u8* const src) {
    require_zero_bytes(src + CONTROL_PAD, 2, "SEC_CONTROL record");
    const auto time = decode_time_bits<T>(load_le<u32>(src));
    return ControlChange<T>(
        time, static_cast<i64>(src[CONTROL_NUMBER]), static_cast<i64>(src[CONTROL_VALUE])
    );
}

template<TType T>
[[nodiscard]] inline PitchBend<T> decode_record_pitch_bend(const u8* const src) {
    const auto time = decode_time_bits<T>(load_le<u32>(src));
    const auto val  = load_le<i32>(src + PITCH_BEND_VALUE);
    return PitchBend<T>(time, static_cast<i64>(val));
}

template<TType T>
[[nodiscard]] inline Tempo<T> decode_record_tempo(const u8* const src) {
    const auto time = decode_time_bits<T>(load_le<u32>(src));
    const auto mspq = load_le<i32>(src + TEMPO_MSPQ);
    return Tempo<T>::from_mspq(time, static_cast<i64>(mspq));
}

template<TType T>
[[nodiscard]] inline TimeSignature<T> decode_record_time_sig(const u8* const src) {
    require_zero_bytes(src + TIME_SIG_PAD, 2, "SEC_TIME_SIGNATURE record");
    const auto time = decode_time_bits<T>(load_le<u32>(src));
    return TimeSignature<T>(
        time, static_cast<i64>(src[TIME_SIG_NUMERATOR]), static_cast<i64>(src[TIME_SIG_DENOMINATOR])
    );
}

template<TType T>
[[nodiscard]] inline KeySignature<T> decode_record_key_sig(const u8* const src) {
    require_zero_bytes(src + KEY_SIG_PAD, 2, "SEC_KEY_SIGNATURE record");
    const auto time   = decode_time_bits<T>(load_le<u32>(src));
    const auto fifths = static_cast<i8>(src[KEY_SIG_FIFTHS]);
    const bool minor  = checked_event_field<KeySignature<T>, 2>(src[KEY_SIG_MINOR]);
    return KeySignature<T>(time, static_cast<i64>(fifths), minor);
}

template<TType T>
[[nodiscard]] inline Pedal<T> decode_record_pedal(const u8* const src) {
    const auto time = decode_time_bits<T>(load_le<u32>(src));
    const auto dur  = decode_time_bits<T>(load_le<u32>(src + PEDAL_DURATION));
    return Pedal<T>(time, dur);
}

template<TimeEvent E>
[[nodiscard]] inline vec<E> decode_numeric_slice(
    const u8* const base, const SectionEntry& sec, const u64 first, const u64 count
) {
    using T = typename E::ttype;
    vec<E> out;
    if (count == 0) { return out; }
    out.reserve(static_cast<std::size_t>(count));
    constexpr std::size_t REC_SIZE = record_size_for(EVENT_SECTION_KIND<E>);
    const u8*             rec      = base + sec.offset + first * REC_SIZE;
    for (u64 i = 0; i < count; ++i) {
        if constexpr (std::same_as<E, Note<T>>) {
            out.push_back(decode_record_note<T>(rec));
        } else if constexpr (std::same_as<E, ControlChange<T>>) {
            out.push_back(decode_record_control<T>(rec));
        } else if constexpr (std::same_as<E, PitchBend<T>>) {
            out.push_back(decode_record_pitch_bend<T>(rec));
        } else if constexpr (std::same_as<E, Tempo<T>>) {
            out.push_back(decode_record_tempo<T>(rec));
        } else if constexpr (std::same_as<E, TimeSignature<T>>) {
            out.push_back(decode_record_time_sig<T>(rec));
        } else if constexpr (std::same_as<E, KeySignature<T>>) {
            out.push_back(decode_record_key_sig<T>(rec));
        } else if constexpr (std::same_as<E, Pedal<T>>) {
            out.push_back(decode_record_pedal<T>(rec));
        }
        rec += REC_SIZE;
    }
    return out;
}

template<TType T>
[[nodiscard]] inline vec<TextEvent<T>> decode_text_slice(
    const u8* const     base,
    const SectionEntry& text_sec,
    const u8* const     blob_data,
    const u64           first,
    const u64           count
) {
    vec<TextEvent<T>> out;
    if (count == 0) { return out; }
    out.reserve(static_cast<std::size_t>(count));
    const u8* rec = base + text_sec.offset + first * TEXT_RECORD_SIZE;
    for (u64 i = 0; i < count; ++i) {
        const auto  time = decode_time_bits<T>(load_le<u32>(rec));
        const u64   off  = load_le<u64>(rec + TEXT_STRING_REF);
        const u64   len  = load_le<u64>(rec + TEXT_STRING_REF + RANGE_COUNT);
        std::string text;
        if (len > 0) {
            text.assign(
                reinterpret_cast<const char*>(blob_data + off), static_cast<std::size_t>(len)
            );
        }
        out.emplace_back(time, std::move(text));
        rec += TEXT_RECORD_SIZE;
    }
    return out;
}

// --- Root decoders ---

template<TType T>
void validate_tracks(
    const u8* base, const TrackSections& sections, const u8* blob_data, u64 marker_count
) {
    const auto& sec_track = sections.track;
    const auto& sec_note  = sections.note;
    const auto& sec_ctrl  = sections.ctrl;
    const auto& sec_bend  = sections.bend;
    const auto& sec_text  = sections.text;
    const auto& sec_blob  = sections.blob;
    u64         run_note  = 0;
    u64         run_ctrl  = 0;
    u64         run_bend  = 0;
    u64         run_text  = marker_count;
    u64         run_blob  = 0;

    if (sec_track.count > 0) {
        const u8* trec = base + sec_track.offset;
        for (u64 i = 0; i < sec_track.count; ++i) {
            consume_canonical_string_ref(trec, blob_data, sec_blob.count, run_blob, "track.name");
            static_cast<void>(checked_program(trec[TRACK_PROGRAM]));
            if (trec[TRACK_IS_DRUM] > 1) [[unlikely]] {
                throw std::invalid_argument(
                    "SYMS track.is_drum must be 0 or 1, got " + std::to_string(trec[TRACK_IS_DRUM])
                );
            }
            require_zero_bytes(trec + TRACK_PAD, 6, "SEC_TRACK record");
            static_cast<void>(
                consume_canonical_range(trec + TRACK_NOTES, run_note, sec_note.count, "track.notes")
            );
            static_cast<void>(consume_canonical_range(
                trec + TRACK_CONTROLS, run_ctrl, sec_ctrl.count, "track.controls"
            ));
            static_cast<void>(consume_canonical_range(
                trec + TRACK_PITCH_BENDS, run_bend, sec_bend.count, "track.pitch_bends"
            ));
            static_cast<void>(consume_canonical_range(
                trec + TRACK_LYRICS, run_text, sec_text.count, "track.lyrics"
            ));
            trec += TRACK_RECORD_SIZE;
        }
    }

    if (run_note != sec_note.count || run_ctrl != sec_ctrl.count || run_bend != sec_bend.count
        || run_text != sec_text.count) [[unlikely]] {
        throw std::invalid_argument("SYMS track ranges do not cover full event sections");
    }

    validate_text_section<T>(base, sec_text, blob_data, sec_blob.count, run_blob);
    if (run_blob != sec_blob.count) [[unlikely]] {
        throw std::invalid_argument("SYMS string references do not cover SEC_STRING_BLOB");
    }
}

template<TType T>
[[nodiscard]] vec<Track<T>> decode_tracks(
    const u8* base, const TrackSections& sections, const u8* blob_data
) {
    const auto&   sec_track = sections.track;
    const auto&   sec_note  = sections.note;
    const auto&   sec_ctrl  = sections.ctrl;
    const auto&   sec_bend  = sections.bend;
    const auto&   sec_text  = sections.text;
    vec<Track<T>> tracks;
    tracks.reserve(static_cast<std::size_t>(sec_track.count));
    if (sec_track.count > 0) {
        const u8* trec = base + sec_track.offset;
        for (u64 i = 0; i < sec_track.count; ++i) {
            const u64   name_off = load_le<u64>(trec);
            const u64   name_len = load_le<u64>(trec + RANGE_COUNT);
            std::string name;
            if (name_len > 0) {
                name.assign(
                    reinterpret_cast<const char*>(blob_data + name_off),
                    static_cast<std::size_t>(name_len)
                );
            }
            tracks.emplace_back(
                std::move(name),
                static_cast<i64>(trec[TRACK_PROGRAM]),
                trec[TRACK_IS_DRUM] != 0,
                decode_numeric_slice<Note<T>>(
                    base,
                    sec_note,
                    load_le<u64>(trec + TRACK_NOTES),
                    load_le<u64>(trec + TRACK_NOTES + RANGE_COUNT)
                ),
                decode_numeric_slice<ControlChange<T>>(
                    base,
                    sec_ctrl,
                    load_le<u64>(trec + TRACK_CONTROLS),
                    load_le<u64>(trec + TRACK_CONTROLS + RANGE_COUNT)
                ),
                decode_numeric_slice<PitchBend<T>>(
                    base,
                    sec_bend,
                    load_le<u64>(trec + TRACK_PITCH_BENDS),
                    load_le<u64>(trec + TRACK_PITCH_BENDS + RANGE_COUNT)
                ),
                decode_text_slice<T>(
                    base,
                    sec_text,
                    blob_data,
                    load_le<u64>(trec + TRACK_LYRICS),
                    load_le<u64>(trec + TRACK_LYRICS + RANGE_COUNT)
                )
            );
            trec += TRACK_RECORD_SIZE;
        }
    }
    return tracks;
}

template<TType T>
[[nodiscard]] inline Score<T> decode_score_native(
    const std::span<const u8> bytes, const ParsedHeader& hdr
) {
    const auto      dir  = parse_directory(bytes, SCORE_SECTIONS);
    const u8* const base = bytes.data();

    const auto& sec_score = dir.entries[0];
    const auto  sections  = track_sections(dir.entries, SCORE_SECTIONS.size());
    const auto& sec_tempo = dir.entries[5];
    const auto& sec_ts    = dir.entries[6];
    const auto& sec_ks    = dir.entries[7];
    const auto& sec_text  = sections.text;
    const auto& sec_blob  = sections.blob;

    if (sec_score.count != 1) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS SEC_SCORE count must be 1, got " + std::to_string(sec_score.count)
        );
    }

    const u8* const blob_data = sec_blob.count > 0 ? base + sec_blob.offset : nullptr;
    validate_whole_blob_utf8(blob_data, sec_blob.count);

    // Phase 3: validate all ranges, track headers, text records, and string tiling before
    // allocating.
    const u8* const score_rec = base + sec_score.offset;
    u64             run_track = 0;
    u64             run_tempo = 0;
    u64             run_ts    = 0;
    u64             run_ks    = 0;
    u64             run_text  = 0;

    static_cast<void>(
        consume_canonical_range(score_rec, run_track, sections.track.count, "score.tracks")
    );
    const u64 tempo_count = consume_canonical_range(
        score_rec + SCORE_TEMPOS, run_tempo, sec_tempo.count, "score.tempos"
    );
    const u64 ts_count = consume_canonical_range(
        score_rec + SCORE_TIME_SIGNATURES, run_ts, sec_ts.count, "score.time_signatures"
    );
    const u64 ks_count = consume_canonical_range(
        score_rec + SCORE_KEY_SIGNATURES, run_ks, sec_ks.count, "score.key_signatures"
    );
    const u64 marker_count = consume_canonical_range(
        score_rec + SCORE_MARKERS, run_text, sec_text.count, "score.markers"
    );

    if (run_track != sections.track.count || run_tempo != sec_tempo.count || run_ts != sec_ts.count
        || run_ks != sec_ks.count) [[unlikely]] {
        throw std::invalid_argument("SYMS score ranges do not cover full sections");
    }

    validate_tracks<T>(base, sections, blob_data, marker_count);

    // Phase 4: allocate and construct validated score.
    auto tempos = decode_numeric_slice<Tempo<T>>(base, sec_tempo, 0, tempo_count);
    auto ts     = decode_numeric_slice<TimeSignature<T>>(base, sec_ts, 0, ts_count);
    auto ks     = decode_numeric_slice<KeySignature<T>>(base, sec_ks, 0, ks_count);
    auto marks  = decode_text_slice<T>(base, sec_text, blob_data, 0, marker_count);

    auto tracks = decode_tracks<T>(base, sections, blob_data);

    return Score<T>(
        static_cast<i64>(hdr.tpq),
        std::move(tracks),
        std::move(ts),
        std::move(ks),
        std::move(tempos),
        std::move(marks)
    );
}

template<TType T>
[[nodiscard]] ParsedHeader parse_exact_header(std::span<const u8> bytes, RootKind root) {
    const auto header = parse_header(bytes, root);
    if (header.ttype != WIRE_TTYPE<T>) [[unlikely]] {
        throw std::invalid_argument("SYMS ttype mismatch");
    }
    return header;
}

template<TType T>
[[nodiscard]] inline Score<T> decode_score_exact(std::span<const u8> bytes) {
    return decode_score_native<T>(bytes, parse_exact_header<T>(bytes, RootKind::Score));
}

template<typename Fn>
decltype(auto) dispatch_wire_ttype(const ParsedHeader& header, Fn&& fn) {
    switch (header.ttype) {
    case WireTType::Tick: return fn(Tick{});
    case WireTType::Quarter: return fn(Quarter{});
    case WireTType::Second: return fn(Second{});
    }
    throw std::invalid_argument("SYMS ttype is invalid");
}

template<typename Fn>
decltype(auto) decode_score_in_stored_unit(std::span<const u8> bytes, Fn&& fn) {
    const auto header = parse_header(bytes, RootKind::Score);
    return dispatch_wire_ttype(header, [&](auto unit) -> decltype(auto) {
        return fn(decode_score_native<decltype(unit)>(bytes, header));
    });
}

template<TType TargetT>
[[nodiscard]] inline Score<TargetT> decode_score(const std::span<const u8> bytes) {
    return decode_score_in_stored_unit(bytes, [](auto score) -> Score<TargetT> {
        if constexpr (std::same_as<decltype(score), Score<TargetT>>) {
            return score;
        } else {
            return score.template to<TargetT>();
        }
    });
}

template<TType T>
[[nodiscard]] inline vec<Track<T>> decode_track_range_native(
    std::span<const u8> bytes, const ParsedHeader& header
) {
    const auto      dir  = parse_directory(bytes, TRACK_SECTIONS);
    const u8* const base = bytes.data();

    const auto sections = track_sections(dir.entries, TRACK_SECTIONS.size());
    if (header.root_kind == RootKind::Track && sections.track.count != 1) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS SEC_TRACK count must be 1 for Track root, got "
            + std::to_string(sections.track.count)
        );
    }

    const auto& blob      = sections.blob;
    const u8*   blob_data = base + blob.offset;
    validate_whole_blob_utf8(blob_data, blob.count);
    validate_tracks<T>(base, sections, blob_data, 0);
    return decode_tracks<T>(base, sections, blob_data);
}

template<TType T>
[[nodiscard]] inline Track<T> decode_track_exact(const std::span<const u8> bytes) {
    auto tracks
        = decode_track_range_native<T>(bytes, parse_exact_header<T>(bytes, RootKind::Track));
    return std::move(tracks[0]);
}

template<TType T>
[[nodiscard]] inline vec<Track<T>> decode_track_list_exact(const std::span<const u8> bytes) {
    return decode_track_range_native<T>(bytes, parse_exact_header<T>(bytes, RootKind::TrackList));
}

template<TimeEvent E>
    requires(!std::same_as<E, TextEvent<typename E::ttype>>)
[[nodiscard]] inline vec<E> decode_numeric_event_list_native(std::span<const u8> bytes) {
    const std::array<SectionKind, 1> expected{EVENT_SECTION_KIND<E>};
    const auto                       dir = parse_directory(bytes, expected);
    return decode_numeric_slice<E>(bytes.data(), dir.entries[0], 0, dir.entries[0].count);
}

template<TimeEvent E>
    requires(!std::same_as<E, TextEvent<typename E::ttype>>)
[[nodiscard]] inline vec<E> decode_numeric_event_list_exact(std::span<const u8> bytes) {
    (void)parse_exact_header<typename E::ttype>(bytes, RootKind::NumericEventList);
    return decode_numeric_event_list_native<E>(bytes);
}

template<TType T>
[[nodiscard]] inline vec<TextEvent<T>> decode_text_event_list_native(std::span<const u8> bytes) {
    const auto      dir       = parse_directory(bytes, TEXT_LIST_SECTIONS);
    const u8* const base      = bytes.data();
    const auto&     sec_text  = dir.entries[0];
    const auto&     sec_blob  = dir.entries[1];
    const u8* const blob_data = sec_blob.count > 0 ? base + sec_blob.offset : nullptr;
    validate_whole_blob_utf8(blob_data, sec_blob.count);

    u64 run_blob = 0;
    validate_text_section<T>(base, sec_text, blob_data, sec_blob.count, run_blob);
    if (run_blob != sec_blob.count) [[unlikely]] {
        throw std::invalid_argument("SYMS string references do not cover SEC_STRING_BLOB");
    }
    return decode_text_slice<T>(base, sec_text, blob_data, 0, sec_text.count);
}

template<TType T>
[[nodiscard]] inline vec<TextEvent<T>> decode_text_event_list_exact(std::span<const u8> bytes) {
    (void)parse_exact_header<T>(bytes, RootKind::TextEventList);
    return decode_text_event_list_native<T>(bytes);
}

}   // namespace symusic::detail::syms
