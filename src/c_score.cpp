#include "symusic/c_score.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "c_score_impl.h"
#include "utils.h"

namespace symusic {

namespace {

using detail::ttype_code;
using detail::validate_text;

template<TType T>
typename T::unit decode_time(const SymusicCTimeBits bits) noexcept {
    if constexpr (std::same_as<T, Tick>) {
        return symusic_c_time_to_tick(bits);
    } else {
        return symusic_c_time_to_f32(bits);
    }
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
    return detail::export_c_score_range<T>(score, score.tpq());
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
