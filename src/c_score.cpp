#include "symusic/c_score.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "utils.h"

namespace symusic {

namespace {

void release_c_score_arena(SymusicCScore* self) noexcept {
    if (self == nullptr) { return; }
    const std::unique_ptr<std::byte[]> arena(static_cast<std::byte*>(self->private_data));
    // Zeroing clears `release`, making repeated release a safe no-op per the C ABI.
    *self = SymusicCScore{};
}

template<TType T>
constexpr std::uint8_t ttype_code() noexcept {
    if constexpr (std::same_as<T, Tick>) {
        return SYMUSIC_TTYPE_TICK;
    } else if constexpr (std::same_as<T, Quarter>) {
        return SYMUSIC_TTYPE_QUARTER;
    } else {
        return SYMUSIC_TTYPE_SECOND;
    }
}

std::size_t align_up_checked(const std::size_t offset, const std::size_t alignment) {
    const std::size_t mask = alignment - 1;
    if (offset > std::numeric_limits<std::size_t>::max() - mask) {
        throw std::overflow_error("C score arena size overflows size_t");
    }
    return (offset + mask) & ~mask;
}

std::size_t add_checked(const std::size_t a, const std::size_t b) {
    if (a > std::numeric_limits<std::size_t>::max() - b) {
        throw std::overflow_error("C score arena size overflows size_t");
    }
    return a + b;
}

// The same section traversal sizes the arena and writes into it. Byte array allocation
// supplies fundamental alignment, and each typed section is aligned before use.
class Arena {
public:
    explicit Arena(std::byte* base = nullptr) : base_(base) {}

    template<typename Elem>
    Elem* array(const std::size_t count) {
        static_assert(
            std::is_trivially_copyable_v<Elem> && std::is_trivially_default_constructible_v<Elem>
        );
        if (count == 0) { return nullptr; }
        std::size_t bytes = 0;
        if (symusic_c_mul_overflow(count, sizeof(Elem), &bytes) != 0) {
            throw std::overflow_error("C score arena array size overflows size_t");
        }
        const auto aligned = align_up_checked(size_, alignof(Elem));
        size_              = add_checked(aligned, bytes);
        if (base_ == nullptr) { return nullptr; }
        // Return aligned uninitialized storage for trivial implicit-lifetime C ABI structs; callers
        // initialize every field, including _pad.
        return reinterpret_cast<Elem*>(base_ + aligned);
    }

    [[nodiscard]] std::size_t size() const noexcept { return size_; }

private:
    std::byte*  base_;
    std::size_t size_ = 0;
};

template<TType T>
SymusicCTimeBits encode_time(const typename T::unit value) noexcept {
    if constexpr (std::same_as<T, Tick>) {
        return symusic_c_time_from_tick(value);
    } else {
        return symusic_c_time_from_f32(value);
    }
}

template<TType T>
typename T::unit decode_time(const SymusicCTimeBits bits) noexcept {
    if constexpr (std::same_as<T, Tick>) {
        return symusic_c_time_to_tick(bits);
    } else {
        return symusic_c_time_to_f32(bits);
    }
}

inline void validate_text(const std::string_view text, const char* name) {
    if (!detail::is_valid_utf8(text)) {
        throw std::invalid_argument(std::string(name) + " contains invalid UTF-8");
    }
}

template<TType T>
std::size_t text_size(const vec<TextEvent<T>>& events, const char* name) {
    if (events.size() == std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error(std::string(name) + " count overflows size_t");
    }
    std::size_t total = 0;
    for (const auto& event : events) {
        (void)detail::checked_event_field<TextEvent<T>, 0>(event.time);
        validate_text(event.text, name);
        total = add_checked(total, event.text.size());
    }
    return total;
}

template<TType T>
SymusicCTexts pack_texts(const vec<TextEvent<T>>& events, std::size_t total, Arena& arena) {
    if (events.empty()) { return {}; }
    auto* times   = arena.array<SymusicCTimeBits>(events.size());
    auto* offsets = arena.array<std::size_t>(events.size() + 1);
    auto* data    = arena.array<u8>(total);
    if (times != nullptr) {
        offsets[0]         = 0;
        std::size_t cursor = 0;
        for (std::size_t i = 0; i < events.size(); ++i) {
            const auto& event = events[i];
            times[i]          = encode_time<T>(event.time);
            if (!event.text.empty()) {
                std::memcpy(data + cursor, event.text.data(), event.text.size());
                cursor += event.text.size();
            }
            offsets[i + 1] = cursor;
        }
    }
    return {events.size(), times, data, offsets};
}

// Validate and copy numeric fields with the same field authority as event constructors.
template<typename Elem, TimeEvent E>
Elem* pack_events(const vec<E>& events, Arena& arena, auto&& write) {
    auto* out = arena.array<Elem>(events.size());
    if (out != nullptr) {
        auto* dst = out;
        for (const E& event : events) {
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                ((void)detail::checked_event_field<E, I>(
                     event.*std::get<I>(detail::event_fields<E>).second
                 ),
                 ...);
            }(std::make_index_sequence<detail::event_field_count<E>>{});
            write(*dst, event);
            ++dst;
        }
    }
    return out;
}

template<typename Elem>
void validate_typed_array(const Elem* ptr, const std::size_t count, const char* name) {
    if (count == 0) { return; }
    if (ptr == nullptr) {
        throw std::invalid_argument(std::string(name) + " pointer is null with non-zero count");
    }
    // Enforce natural alignment so typed reads from foreign C buffers remain well-defined.
    if (reinterpret_cast<std::uintptr_t>(ptr) % alignof(Elem) != 0) {
        throw std::invalid_argument(
            std::string(name) + " pointer is not naturally aligned to "
            + std::to_string(alignof(Elem)) + " bytes"
        );
    }
    std::size_t total_bytes = 0;
    if (symusic_c_mul_overflow(count, sizeof(Elem), &total_bytes) != 0) {
        throw std::overflow_error(std::string(name) + " byte size overflows size_t");
    }
}

template<TType T>
vec<TextEvent<T>> import_texts(const SymusicCTexts& texts, const char* name) {
    vec<TextEvent<T>> out;
    if (texts.count == 0) { return out; }
    if (texts.count == std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error(std::string(name) + " count overflows size_t");
    }

    validate_typed_array(texts.time_bits, texts.count, name);
    validate_typed_array(texts.utf8_offsets, texts.count + 1, name);

    if (texts.utf8_offsets[0] != 0) {
        throw std::invalid_argument(std::string(name) + " utf8_offsets[0] must be 0");
    }
    for (std::size_t i = 0; i < texts.count; ++i) {
        if (texts.utf8_offsets[i] > texts.utf8_offsets[i + 1]) {
            throw std::invalid_argument(std::string(name) + " utf8_offsets must be monotonic");
        }
    }

    const std::size_t total_bytes = texts.utf8_offsets[texts.count];
    if (total_bytes > 0 && texts.utf8_data == nullptr) {
        throw std::invalid_argument(
            std::string(name) + " utf8_data is null with non-zero byte length"
        );
    }

    out.reserve(texts.count);
    out.resize(texts.count);
    for (std::size_t i = 0; i < texts.count; ++i) {
        const auto        time  = decode_time<T>(texts.time_bits[i]);
        const std::size_t start = texts.utf8_offsets[i];
        const std::size_t len   = texts.utf8_offsets[i + 1] - start;
        auto&             event = out[i];
        if (len > 0) {
            const std::uint8_t* slice = texts.utf8_data + start;
            // Validate the individual slice so a code point cannot straddle two events.
            const std::string_view chars(reinterpret_cast<const char*>(slice), len);
            validate_text(chars, name);
            event.text.assign(chars);
        }
        event.time = detail::checked_event_field<TextEvent<T>, 0>(time);
    }
    return out;
}

template<TimeEvent E, typename Elem>
vec<E> import_events(const Elem* ptr, const std::size_t count, const char* name, auto&& read) {
    validate_typed_array(ptr, count, name);
    vec<E> out;
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        E event{};
        read(event, ptr[i]);
        out.push_back(event);
    }
    return out;
}

template<TType T>
SymusicCScore pack_score(const Score<T>& score, const vec<std::size_t>& text_sizes, Arena& arena) {
    SymusicCScore out{};
    out.struct_size = sizeof(SymusicCScore);
    out.abi_version = SYMUSIC_C_ABI_VERSION;
    out.tpq         = score.tpq();
    out.ttype       = ttype_code<T>();
    out._pad[0]     = 0;
    out._pad[1]     = 0;
    out._pad[2]     = 0;
    auto* tracks    = arena.array<SymusicCTrack>(score.tracks.size());
    out.tracks      = tracks;
    out.track_count = score.tracks.size();
    out.tempos = pack_events<SymusicCTempo>(score.tempos, arena, [](auto& dst, const auto& ev) {
        dst.time_bits = encode_time<T>(ev.time);
        dst.mspq      = ev.mspq;
    });
    out.tempo_count     = score.tempos.size();
    out.time_signatures = pack_events<SymusicCTimeSignature>(
        score.time_signatures, arena, [](auto& dst, const auto& ev) {
            dst.time_bits   = encode_time<T>(ev.time);
            dst.numerator   = ev.numerator;
            dst.denominator = ev.denominator;
            dst._pad[0]     = 0;
            dst._pad[1]     = 0;
        }
    );
    out.time_signature_count = score.time_signatures.size();
    out.key_signatures       = pack_events<SymusicCKeySignature>(
        score.key_signatures, arena, [](auto& dst, const auto& ev) {
            dst.time_bits = encode_time<T>(ev.time);
            dst.fifths    = ev.fifths;
            dst.minor     = static_cast<u8>(ev.minor);
            dst._pad[0]   = 0;
            dst._pad[1]   = 0;
        }
    );
    out.key_signature_count = score.key_signatures.size();
    out.markers             = pack_texts(score.markers, text_sizes.front(), arena);

    for (std::size_t i = 0; i < score.tracks.size(); ++i) {
        const auto& src  = score.tracks[i];
        auto*       name = arena.array<char>(src.name.size());
        const auto* notes
            = pack_events<SymusicCNote>(src.notes, arena, [](auto& dst, const auto& ev) {
                  dst.time_bits     = encode_time<T>(ev.time);
                  dst.duration_bits = encode_time<T>(ev.duration);
                  dst.pitch         = ev.pitch;
                  dst.velocity      = ev.velocity;
                  dst._pad[0]       = 0;
                  dst._pad[1]       = 0;
              });
        const auto* controls
            = pack_events<SymusicCControl>(src.controls, arena, [](auto& dst, const auto& ev) {
                  dst.time_bits = encode_time<T>(ev.time);
                  dst.number    = ev.number;
                  dst.value     = ev.value;
                  dst._pad[0]   = 0;
                  dst._pad[1]   = 0;
              });
        const auto* bends
            = pack_events<SymusicCPitchBend>(src.pitch_bends, arena, [](auto& dst, const auto& ev) {
                  dst.time_bits = encode_time<T>(ev.time);
                  dst.value     = ev.value;
              });
        const auto lyrics = pack_texts(src.lyrics, text_sizes[i + 1], arena);
        if (tracks != nullptr) {
            validate_text(src.name, "track name");
            (void)detail::checked_int_range<u8>(src.program, 0, 127, "program");
            if (name != nullptr) { std::memcpy(name, src.name.data(), src.name.size()); }
            auto& track = tracks[i];
            std::memset(&track, 0, sizeof(track));
            track.name             = name;
            track.name_len         = src.name.size();
            track.program          = src.program;
            track.is_drum          = static_cast<u8>(src.is_drum);
            track.notes            = notes;
            track.note_count       = src.notes.size();
            track.controls         = controls;
            track.control_count    = src.controls.size();
            track.pitch_bends      = bends;
            track.pitch_bend_count = src.pitch_bends.size();
            track.lyrics           = lyrics;
        }
    }
    return out;
}

}   // namespace

OwnedCScore OwnedCScore::from_raw(SymusicCScore&& raw) noexcept {
    OwnedCScore out;
    // Per C ABI, release == nullptr means non-owning/empty; clear raw without taking ownership.
    if (raw.release != nullptr) {
        symusic_c_score_move(&out.raw_, &raw);
    } else {
        raw = SymusicCScore{};
    }
    return out;
}

OwnedCScore::OwnedCScore(OwnedCScore&& other) noexcept { symusic_c_score_move(&raw_, &other.raw_); }

OwnedCScore& OwnedCScore::operator=(OwnedCScore&& other) noexcept {
    if (this != &other) {
        if (raw_.release != nullptr) { raw_.release(&raw_); }
        symusic_c_score_move(&raw_, &other.raw_);
    }
    return *this;
}

OwnedCScore::~OwnedCScore() noexcept {
    if (raw_.release != nullptr) { raw_.release(&raw_); }
}

OwnedCScore::operator bool() const noexcept { return raw_.release != nullptr; }

const SymusicCScore* OwnedCScore::get() const& noexcept {
    return raw_.release != nullptr ? &raw_ : nullptr;
}

SymusicCScore OwnedCScore::release_ownership() && noexcept {
    SymusicCScore out{};
    symusic_c_score_move(&out, &raw_);
    return out;
}

template<TType T>
OwnedCScore to_c_score(const Score<T>& score) {
    vec<std::size_t> text_sizes{text_size(score.markers, "markers")};
    for (const auto& track : score.tracks) {
        text_sizes.push_back(text_size(track.lyrics, "lyrics"));
    }

    // Two-pass packing: null-base sizing pass, then single-arena write pass so release frees
    // everything in one delete[]. Transfer arena ownership only after all throws can occur.
    Arena planner;
    (void)pack_score(score, text_sizes, planner);
    std::unique_ptr<std::byte[]> arena;
    if (planner.size() != 0) {
        arena = std::make_unique_for_overwrite<std::byte[]>(planner.size());
    }
    Arena writer(arena.get());
    auto  out        = pack_score(score, text_sizes, writer);
    out.release      = &release_c_score_arena;
    out.private_data = arena.release();
    return OwnedCScore::from_raw(std::move(out));
}

template<TType T>
Score<T> score_from_c_score(const SymusicCScore& c) {
    if (c.struct_size != sizeof(SymusicCScore)) {
        throw std::invalid_argument(
            "SymusicCScore.struct_size mismatch: expected " + std::to_string(sizeof(SymusicCScore))
            + ", got " + std::to_string(c.struct_size)
        );
    }
    if (c.abi_version != SYMUSIC_C_ABI_VERSION) {
        throw std::invalid_argument(
            "SymusicCScore.abi_version mismatch: expected " + std::to_string(SYMUSIC_C_ABI_VERSION)
            + ", got " + std::to_string(c.abi_version)
        );
    }
    if (c.flags != 0) {
        throw std::invalid_argument(
            "SymusicCScore.flags must be 0, got " + std::to_string(c.flags)
        );
    }
    if (c.tpq < 1) {
        throw std::invalid_argument("SymusicCScore.tpq must be >= 1, got " + std::to_string(c.tpq));
    }
    if (c.ttype > SYMUSIC_TTYPE_SECOND) {
        throw std::invalid_argument(
            "SymusicCScore.ttype must be in 0..2, got " + std::to_string(c.ttype)
        );
    }
    if (c.ttype != ttype_code<T>()) {
        throw std::invalid_argument(
            "SymusicCScore.ttype mismatch: expected " + std::to_string(ttype_code<T>()) + ", got "
            + std::to_string(c.ttype)
        );
    }
    if (c.release == nullptr && c.private_data != nullptr) {
        throw std::invalid_argument(
            "SymusicCScore ownership invariant violated: release is null while private_data is "
            "non-null"
        );
    }

    auto tempos
        = import_events<Tempo<T>>(c.tempos, c.tempo_count, "tempos", [](auto& dst, const auto& ev) {
              dst.time = detail::checked_event_field<Tempo<T>, 0>(decode_time<T>(ev.time_bits));
              dst.mspq = detail::checked_event_field<Tempo<T>, 1>(ev.mspq);
          });
    auto time_signatures = import_events<TimeSignature<T>>(
        c.time_signatures,
        c.time_signature_count,
        "time_signatures",
        [](auto& dst, const auto& ev) {
            using E         = TimeSignature<T>;
            dst.time        = detail::checked_event_field<E, 0>(decode_time<T>(ev.time_bits));
            dst.numerator   = detail::checked_event_field<E, 1>(ev.numerator);
            dst.denominator = detail::checked_event_field<E, 2>(ev.denominator);
        }
    );
    auto key_signatures = import_events<KeySignature<T>>(
        c.key_signatures, c.key_signature_count, "key_signatures", [](auto& dst, const auto& ev) {
            if (ev.minor > 1u) {
                throw std::invalid_argument(
                    "key signature minor must be 0 or 1, got " + std::to_string(ev.minor)
                );
            }
            using E    = KeySignature<T>;
            dst.time   = detail::checked_event_field<E, 0>(decode_time<T>(ev.time_bits));
            dst.fifths = detail::checked_event_field<E, 1>(ev.fifths);
            dst.minor  = detail::checked_event_field<E, 2>(ev.minor != 0u);
        }
    );
    auto markers = import_texts<T>(c.markers, "markers");

    validate_typed_array(c.tracks, c.track_count, "tracks");
    vec<Track<T>> tracks;
    tracks.reserve(c.track_count);
    tracks.resize(c.track_count);
    for (std::size_t i = 0; i < c.track_count; ++i) {
        const auto& src   = c.tracks[i];
        auto&       track = tracks[i];
        if (src.name_len != 0) {
            if (src.name == nullptr) {
                throw std::invalid_argument("track name is null with non-zero name_len");
            }
            const std::string_view chars(src.name, src.name_len);
            validate_text(chars, "track name");
            track.name.assign(chars);
        }
        if (src.is_drum > 1u) {
            throw std::invalid_argument(
                "track is_drum must be 0 or 1, got " + std::to_string(src.is_drum)
            );
        }

        track.program = detail::checked_int_range<u8>(src.program, 0, 127, "program");
        track.is_drum = src.is_drum != 0u;
        track.notes   = import_events<Note<T>>(
            src.notes, src.note_count, "notes", [](auto& dst, const auto& ev) {
                using E      = Note<T>;
                dst.time     = detail::checked_event_field<E, 0>(decode_time<T>(ev.time_bits));
                dst.duration = detail::checked_event_field<E, 1>(decode_time<T>(ev.duration_bits));
                dst.pitch    = detail::checked_event_field<E, 2>(ev.pitch);
                dst.velocity = detail::checked_event_field<E, 3>(ev.velocity);
            }
        );
        track.controls = import_events<ControlChange<T>>(
            src.controls, src.control_count, "controls", [](auto& dst, const auto& ev) {
                using E    = ControlChange<T>;
                dst.time   = detail::checked_event_field<E, 0>(decode_time<T>(ev.time_bits));
                dst.number = detail::checked_event_field<E, 1>(ev.number);
                dst.value  = detail::checked_event_field<E, 2>(ev.value);
            }
        );
        track.pitch_bends = import_events<PitchBend<T>>(
            src.pitch_bends, src.pitch_bend_count, "pitch_bends", [](auto& dst, const auto& ev) {
                using E   = PitchBend<T>;
                dst.time  = detail::checked_event_field<E, 0>(decode_time<T>(ev.time_bits));
                dst.value = detail::checked_event_field<E, 1>(ev.value);
            }
        );
        track.lyrics = import_texts<T>(src.lyrics, "lyrics");
    }

    return Score<T>(
        c.tpq,
        std::move(tracks),
        std::move(time_signatures),
        std::move(key_signatures),
        std::move(tempos),
        std::move(markers)
    );
}

template<TType T>
Score<T> score_from_c_score(OwnedCScore&& owned) {
    // Move into a local owner so RAII always releases on scope exit, even on throw.
    const OwnedCScore    local(std::move(owned));
    const SymusicCScore* ptr = local.get();
    if (ptr == nullptr) { throw std::invalid_argument("OwnedCScore is empty"); }
    return score_from_c_score<T>(*ptr);
}

template OwnedCScore    to_c_score<Tick>(const Score<Tick>&);
template OwnedCScore    to_c_score<Quarter>(const Score<Quarter>&);
template OwnedCScore    to_c_score<Second>(const Score<Second>&);
template Score<Tick>    score_from_c_score<Tick>(const SymusicCScore&);
template Score<Quarter> score_from_c_score<Quarter>(const SymusicCScore&);
template Score<Second>  score_from_c_score<Second>(const SymusicCScore&);
template Score<Tick>    score_from_c_score<Tick>(OwnedCScore&&);
template Score<Quarter> score_from_c_score<Quarter>(OwnedCScore&&);
template Score<Second>  score_from_c_score<Second>(OwnedCScore&&);

}   // namespace symusic
