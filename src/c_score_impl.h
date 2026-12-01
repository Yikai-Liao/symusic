#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "symusic/c_score.h"
#include "track_impl.h"
#include "utils.h"

namespace symusic::detail {

inline void release_c_score_arena(SymusicCScore* self) noexcept {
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

inline std::size_t align_up_checked(const std::size_t offset, const std::size_t alignment) {
    const std::size_t mask = alignment - 1;
    if (offset > std::numeric_limits<std::size_t>::max() - mask) {
        throw std::overflow_error("C score arena size overflows size_t");
    }
    return (offset + mask) & ~mask;
}

inline std::size_t add_checked(const std::size_t a, const std::size_t b) {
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

template<typename Range>
void for_each_event(const Range& range, auto&& fn) {
    using Value = typename Range::value_type;
    if constexpr (requires { range.for_each_segment([](std::span<const Value>) {}); }) {
        range.for_each_segment([&](std::span<const Value> seg) {
            for (const auto& item : seg) { fn(item); }
        });
    } else if constexpr (requires { range.for_each([](const Value&) {}); }) {
        range.for_each(fn);
    } else {
        for (const auto& item : range) { fn(item); }
    }
}

inline void validate_text(const std::string_view text, const char* name) {
    if (!detail::is_valid_utf8(text)) {
        throw std::invalid_argument(std::string(name) + " contains invalid UTF-8");
    }
}

template<TType T>
std::size_t text_size(const auto& events, const char* name) {
    if (events.size() == std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error(std::string(name) + " count overflows size_t");
    }
    std::size_t total = 0;
    for_each_event(events, [&](const auto& event) {
        (void)detail::checked_event_field<TextEvent<T>, 0>(event.time);
        validate_text(event.text, name);
        total = add_checked(total, event.text.size());
    });
    return total;
}

template<TType T>
SymusicCTexts pack_texts(const auto& events, std::size_t total, Arena& arena) {
    if (events.empty()) { return {}; }
    auto* times   = arena.array<SymusicCTimeBits>(events.size());
    auto* offsets = arena.array<std::size_t>(events.size() + 1);
    auto* data    = arena.array<u8>(total);
    if (times != nullptr) {
        offsets[0]         = 0;
        std::size_t index  = 0;
        std::size_t cursor = 0;
        for_each_event(events, [&](const auto& event) {
            times[index] = encode_time<T>(event.time);
            if (!event.text.empty()) {
                std::memcpy(data + cursor, event.text.data(), event.text.size());
                cursor += event.text.size();
            }
            offsets[++index] = cursor;
        });
    }
    return {events.size(), times, data, offsets};
}

// Validate and copy numeric fields with the same field authority as event constructors.
template<typename Elem, typename Range>
Elem* pack_events(const Range& events, Arena& arena, auto&& write) {
    using E   = typename Range::value_type;
    auto* out = arena.array<Elem>(events.size());
    if (out != nullptr) {
        auto* dst = out;
        for_each_event(events, [&](const E& event) {
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                ((void)detail::checked_event_field<E, I>(
                     event.*std::get<I>(detail::event_fields<E>).second
                 ),
                 ...);
            }(std::make_index_sequence<detail::event_field_count<E>>{});
            write(*dst, event);
            ++dst;
        });
    }
    return out;
}

template<TType T>
SymusicCScore pack_score(
    const auto& score, i32 tpq, const vec<std::size_t>& text_sizes, Arena& arena
) {
    const auto&   src_tracks      = stored_range(score.tracks);
    const auto&   tempos          = stored_range(score.tempos);
    const auto&   time_signatures = stored_range(score.time_signatures);
    const auto&   key_signatures  = stored_range(score.key_signatures);
    const auto&   markers         = stored_range(score.markers);
    SymusicCScore out{};
    out.struct_size = sizeof(SymusicCScore);
    out.abi_version = SYMUSIC_C_ABI_VERSION;
    out.tpq         = tpq;
    out.ttype       = ttype_code<T>();
    out._pad[0]     = 0;
    out._pad[1]     = 0;
    out._pad[2]     = 0;
    auto* tracks    = arena.array<SymusicCTrack>(src_tracks.size());
    out.tracks      = tracks;
    out.track_count = src_tracks.size();
    out.tempos      = pack_events<SymusicCTempo>(tempos, arena, [](auto& dst, const auto& ev) {
        dst.time_bits = encode_time<T>(ev.time);
        dst.mspq      = ev.mspq;
    });
    out.tempo_count = tempos.size();
    out.time_signatures
        = pack_events<SymusicCTimeSignature>(time_signatures, arena, [](auto& dst, const auto& ev) {
              dst.time_bits   = encode_time<T>(ev.time);
              dst.numerator   = ev.numerator;
              dst.denominator = ev.denominator;
              dst._pad[0]     = 0;
              dst._pad[1]     = 0;
          });
    out.time_signature_count = time_signatures.size();
    out.key_signatures
        = pack_events<SymusicCKeySignature>(key_signatures, arena, [](auto& dst, const auto& ev) {
              dst.time_bits = encode_time<T>(ev.time);
              dst.fifths    = ev.fifths;
              dst.minor     = static_cast<u8>(ev.minor);
              dst._pad[0]   = 0;
              dst._pad[1]   = 0;
          });
    out.key_signature_count = key_signatures.size();
    out.markers             = pack_texts<T>(markers, text_sizes.front(), arena);

    std::size_t track_index = 0;
    for_each_event(src_tracks, [&](const auto& src) {
        const auto& src_notes    = stored_range(src.notes);
        const auto& src_controls = stored_range(src.controls);
        const auto& src_bends    = stored_range(src.pitch_bends);
        const auto& src_lyrics   = stored_range(src.lyrics);
        auto*       name         = arena.array<char>(src.name.size());
        const auto* notes
            = pack_events<SymusicCNote>(src_notes, arena, [](auto& dst, const auto& ev) {
                  dst.time_bits     = encode_time<T>(ev.time);
                  dst.duration_bits = encode_time<T>(ev.duration);
                  dst.pitch         = ev.pitch;
                  dst.velocity      = ev.velocity;
                  dst._pad[0]       = 0;
                  dst._pad[1]       = 0;
              });
        const auto* controls
            = pack_events<SymusicCControl>(src_controls, arena, [](auto& dst, const auto& ev) {
                  dst.time_bits = encode_time<T>(ev.time);
                  dst.number    = ev.number;
                  dst.value     = ev.value;
                  dst._pad[0]   = 0;
                  dst._pad[1]   = 0;
              });
        const auto* bends
            = pack_events<SymusicCPitchBend>(src_bends, arena, [](auto& dst, const auto& ev) {
                  dst.time_bits = encode_time<T>(ev.time);
                  dst.value     = ev.value;
              });
        const auto lyrics = pack_texts<T>(src_lyrics, text_sizes[track_index + 1], arena);
        if (tracks != nullptr) {
            validate_text(src.name, "track name");
            (void)detail::checked_int_range<u8>(src.program, 0, 127, "program");
            if (name != nullptr) { std::memcpy(name, src.name.data(), src.name.size()); }
            auto& track = tracks[track_index];
            std::memset(&track, 0, sizeof(track));
            track.name             = name;
            track.name_len         = src.name.size();
            track.program          = src.program;
            track.is_drum          = static_cast<u8>(src.is_drum);
            track.notes            = notes;
            track.note_count       = src_notes.size();
            track.controls         = controls;
            track.control_count    = src_controls.size();
            track.pitch_bends      = bends;
            track.pitch_bend_count = src_bends.size();
            track.lyrics           = lyrics;
        }
        ++track_index;
    });
    return out;
}

template<TType T>
OwnedCScore export_c_score_range(const auto& score, i32 tpq) {
    vec<std::size_t> text_sizes{text_size<T>(stored_range(score.markers), "markers")};
    for_each_event(stored_range(score.tracks), [&](const auto& track) {
        text_sizes.push_back(text_size<T>(stored_range(track.lyrics), "lyrics"));
    });

    // Two-pass packing: null-base sizing pass, then single-arena write pass so release frees
    // everything in one delete[]. Transfer arena ownership only after all throws can occur.
    Arena planner;
    (void)pack_score<T>(score, tpq, text_sizes, planner);
    std::unique_ptr<std::byte[]> arena;
    if (planner.size() != 0) {
        arena = std::make_unique_for_overwrite<std::byte[]>(planner.size());
    }
    Arena writer(arena.get());
    auto  out        = pack_score<T>(score, tpq, text_sizes, writer);
    out.release      = &release_c_score_arena;
    out.private_data = arena.release();
    return OwnedCScore::from_raw(std::move(out));
}

}   // namespace symusic::detail
