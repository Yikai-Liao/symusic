#include "symusic/c_score.h"

#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace symusic {

namespace {

constexpr std::size_t kArenaAlign = alignof(std::max_align_t);

static_assert(alignof(SymusicCTrack) <= kArenaAlign);
static_assert(alignof(SymusicCNote) <= kArenaAlign);
static_assert(alignof(SymusicCControl) <= kArenaAlign);
static_assert(alignof(SymusicCPitchBend) <= kArenaAlign);
static_assert(alignof(SymusicCTempo) <= kArenaAlign);
static_assert(alignof(SymusicCTimeSignature) <= kArenaAlign);
static_assert(alignof(SymusicCKeySignature) <= kArenaAlign);
static_assert(alignof(SymusicCTimeBits) <= kArenaAlign);
static_assert(alignof(std::size_t) <= kArenaAlign);

struct ArenaDeleter {
    void operator()(std::byte* ptr) const noexcept {
        if (ptr != nullptr) { ::operator delete(ptr, std::align_val_t{kArenaAlign}); }
    }
};

void release_c_score_arena(SymusicCScore* self) noexcept {
    if (self == nullptr) { return; }
    if (self->private_data != nullptr) {
        ::operator delete(self->private_data, std::align_val_t{kArenaAlign});
    }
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

// Strict RFC 3629 UTF-8 validation (rejects overlong forms, UTF-16 surrogates, > U+10FFFF,
// and truncated or unexpected continuation bytes).
bool is_valid_utf8(const std::uint8_t* data, const std::size_t len) noexcept {
    std::size_t i = 0;
    while (i < len) {
        const std::uint8_t b0 = data[i];
        if (b0 <= 0x7fu) {
            i += 1;
        } else if (b0 >= 0xc2u && b0 <= 0xdfu) {
            if (i + 1 >= len || (data[i + 1] & 0xc0u) != 0x80u) { return false; }
            i += 2;
        } else if (b0 == 0xe0u) {
            if (i + 2 >= len || data[i + 1] < 0xa0u || data[i + 1] > 0xbfu
                || (data[i + 2] & 0xc0u) != 0x80u) {
                return false;
            }
            i += 3;
        } else if ((b0 >= 0xe1u && b0 <= 0xecu) || (b0 >= 0xeeu && b0 <= 0xefu)) {
            if (i + 2 >= len || (data[i + 1] & 0xc0u) != 0x80u || (data[i + 2] & 0xc0u) != 0x80u) {
                return false;
            }
            i += 3;
        } else if (b0 == 0xedu) {
            if (i + 2 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x9fu
                || (data[i + 2] & 0xc0u) != 0x80u) {
                return false;
            }
            i += 3;
        } else if (b0 == 0xf0u) {
            if (i + 3 >= len || data[i + 1] < 0x90u || data[i + 1] > 0xbfu
                || (data[i + 2] & 0xc0u) != 0x80u || (data[i + 3] & 0xc0u) != 0x80u) {
                return false;
            }
            i += 4;
        } else if (b0 >= 0xf1u && b0 <= 0xf3u) {
            if (i + 3 >= len || (data[i + 1] & 0xc0u) != 0x80u || (data[i + 2] & 0xc0u) != 0x80u
                || (data[i + 3] & 0xc0u) != 0x80u) {
                return false;
            }
            i += 4;
        } else if (b0 == 0xf4u) {
            if (i + 3 >= len || data[i + 1] < 0x80u || data[i + 1] > 0x8fu
                || (data[i + 2] & 0xc0u) != 0x80u || (data[i + 3] & 0xc0u) != 0x80u) {
                return false;
            }
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

bool is_valid_utf8_sv(const std::string_view sv) noexcept {
    if (sv.empty()) { return true; }
    // std::string_view bytes reinterpreted as unsigned bytes for RFC 3629 range checks.
    return is_valid_utf8(reinterpret_cast<const std::uint8_t*>(sv.data()), sv.size());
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

class ArenaPlanner {
public:
    template<typename Elem>
    void reserve(const std::size_t count) {
        if (count == 0) { return; }
        std::size_t bytes = 0;
        if (symusic_c_mul_overflow(count, sizeof(Elem), &bytes) != 0) {
            throw std::overflow_error("C score arena array size overflows size_t");
        }
        size_ = add_checked(align_up_checked(size_, alignof(Elem)), bytes);
    }

    [[nodiscard]] std::size_t total_size() const noexcept { return size_; }

private:
    std::size_t size_ = 0;
};

class ArenaWriter {
public:
    ArenaWriter(std::byte* base, const std::size_t capacity) noexcept :
        base_(base), capacity_(capacity) {}

    template<typename Elem>
    Elem* alloc(const std::size_t count) noexcept {
        if (count == 0) { return nullptr; }
        const std::size_t aligned = (offset_ + (alignof(Elem) - 1)) & ~(alignof(Elem) - 1);
        const std::size_t bytes   = count * sizeof(Elem);
        offset_                   = aligned + bytes;
        // Placement array-new begins lifetime of implicit-lifetime C ABI structs in aligned
        // storage.
        return ::new (base_ + aligned) Elem[count]{};
    }

    [[nodiscard]] std::size_t bytes_written() const noexcept { return offset_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

private:
    std::byte*  base_     = nullptr;
    std::size_t capacity_ = 0;
    std::size_t offset_   = 0;
};

template<TType T>
SymusicCTimeBits encode_time(const typename T::unit value, const char* field_name) {
    if constexpr (std::same_as<T, Tick>) {
        (void)field_name;
        return symusic_c_time_from_tick(value);
    } else {
        if (!std::isfinite(value)) {
            throw std::invalid_argument(std::string(field_name) + " must be finite");
        }
        return symusic_c_time_from_f32(value);
    }
}

template<TType T>
SymusicCTimeBits encode_duration(const typename T::unit value) {
    if constexpr (std::same_as<T, Tick>) {
        if (value < 0) {
            throw std::invalid_argument(
                "note duration must be non-negative, got " + std::to_string(value)
            );
        }
        return symusic_c_time_from_tick(value);
    } else {
        if (!std::isfinite(value)) { throw std::invalid_argument("note duration must be finite"); }
        if (value < 0.0f) {
            throw std::invalid_argument(
                "note duration must be non-negative, got " + std::to_string(value)
            );
        }
        return symusic_c_time_from_f32(value);
    }
}

template<TType T>
typename T::unit decode_time(const SymusicCTimeBits bits, const char* field_name) {
    if constexpr (std::same_as<T, Tick>) {
        (void)field_name;
        return symusic_c_time_to_tick(bits);
    } else {
        const float value = symusic_c_time_to_f32(bits);
        if (!std::isfinite(value)) {
            throw std::invalid_argument(std::string(field_name) + " must be finite");
        }
        return value;
    }
}

template<TType T>
typename T::unit decode_duration(const SymusicCTimeBits bits) {
    const auto value = decode_time<T>(bits, "note duration");
    if (value < static_cast<typename T::unit>(0)) {
        throw std::invalid_argument(
            "note duration must be non-negative, got " + std::to_string(value)
        );
    }
    return value;
}

template<TType T>
void plan_texts(const vec<TextEvent<T>>& events, ArenaPlanner& planner, const char* field_name) {
    if (events.empty()) { return; }
    if (events.size() == std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error(std::string(field_name) + " count overflows size_t");
    }
    std::size_t total_utf8 = 0;
    for (const auto& ev : events) {
        (void)encode_time<T>(ev.time, field_name);
        if (!is_valid_utf8_sv(ev.text)) {
            throw std::invalid_argument(std::string(field_name) + " contains invalid UTF-8");
        }
        total_utf8 = add_checked(total_utf8, ev.text.size());
    }
    planner.reserve<SymusicCTimeBits>(events.size());
    planner.reserve<std::size_t>(events.size() + 1);
    planner.reserve<std::uint8_t>(total_utf8);
}

template<TType T>
SymusicCTexts write_texts(const vec<TextEvent<T>>& events, ArenaWriter& writer) {
    SymusicCTexts out{};
    if (events.empty()) { return out; }

    std::size_t total_utf8 = 0;
    for (const auto& ev : events) { total_utf8 += ev.text.size(); }

    auto* times   = writer.alloc<SymusicCTimeBits>(events.size());
    auto* offsets = writer.alloc<std::size_t>(events.size() + 1);
    auto* data    = writer.alloc<std::uint8_t>(total_utf8);

    std::size_t cursor = 0;
    offsets[0]         = 0;
    for (std::size_t i = 0; i < events.size(); ++i) {
        times[i] = encode_time<T>(events[i].time, "text event time");
        if (!events[i].text.empty()) {
            std::memcpy(data + cursor, events[i].text.data(), events[i].text.size());
            cursor += events[i].text.size();
        }
        offsets[i + 1] = cursor;
    }

    out.count        = events.size();
    out.time_bits    = times;
    out.utf8_data    = data;
    out.utf8_offsets = offsets;
    return out;
}

template<typename Elem>
void validate_typed_array(const Elem* ptr, const std::size_t count, const char* name) {
    if (count == 0) { return; }
    if (ptr == nullptr) {
        throw std::invalid_argument(std::string(name) + " pointer is null with non-zero count");
    }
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
    for (std::size_t i = 0; i < texts.count; ++i) {
        const auto        time  = decode_time<T>(texts.time_bits[i], name);
        const std::size_t start = texts.utf8_offsets[i];
        const std::size_t len   = texts.utf8_offsets[i + 1] - start;
        std::string       text;
        if (len > 0) {
            const std::uint8_t* slice = texts.utf8_data + start;
            if (!is_valid_utf8(slice, len)) {
                throw std::invalid_argument(std::string(name) + " contains invalid UTF-8");
            }
            // Validated UTF-8 byte range copied into std::string.
            text.assign(reinterpret_cast<const char*>(slice), len);
        }
        TextEvent<T> ev;
        ev.time = time;
        ev.text = std::move(text);
        out.push_back(std::move(ev));
    }
    return out;
}

template<TType T>
void validate_score_for_export(const Score<T>& score) {
    if (score.tpq() < 1) {
        throw std::invalid_argument("tpq must be >= 1, got " + std::to_string(score.tpq()));
    }

    for (const auto& tempo : score.tempos) {
        (void)encode_time<T>(tempo.time, "tempo time");
        if (tempo.mspq <= 0) {
            throw std::invalid_argument(
                "tempo mspq must be positive, got " + std::to_string(tempo.mspq)
            );
        }
    }
    for (const auto& ts : score.time_signatures) {
        (void)encode_time<T>(ts.time, "time signature time");
        if (!symusic_is_valid_time_sig(ts.numerator, ts.denominator)) {
            throw std::invalid_argument(
                "invalid time signature " + std::to_string(ts.numerator) + "/"
                + std::to_string(ts.denominator)
            );
        }
    }
    for (const auto& ks : score.key_signatures) {
        (void)encode_time<T>(ks.time, "key signature time");
        if (!symusic_is_valid_key_fifths(ks.fifths)) {
            throw std::invalid_argument(
                "key signature fifths must be in [-7, 7], got " + std::to_string(ks.fifths)
            );
        }
    }

    for (const auto& track : score.tracks) {
        if (!is_valid_utf8_sv(track.name)) {
            throw std::invalid_argument("track name contains invalid UTF-8");
        }
        if (!symusic_is_valid_midi7(track.program)) {
            throw std::invalid_argument(
                "track program must be in [0, 127], got " + std::to_string(track.program)
            );
        }
        for (const auto& note : track.notes) {
            (void)encode_time<T>(note.time, "note time");
            (void)encode_duration<T>(note.duration);
            if (!symusic_is_valid_midi7(note.pitch)) {
                throw std::invalid_argument(
                    "note pitch must be in [0, 127], got " + std::to_string(note.pitch)
                );
            }
            if (!symusic_is_valid_midi7(note.velocity)) {
                throw std::invalid_argument(
                    "note velocity must be in [0, 127], got " + std::to_string(note.velocity)
                );
            }
        }
        for (const auto& cc : track.controls) {
            (void)encode_time<T>(cc.time, "control time");
            if (!symusic_is_valid_midi7(cc.number)) {
                throw std::invalid_argument(
                    "control number must be in [0, 127], got " + std::to_string(cc.number)
                );
            }
            if (!symusic_is_valid_midi7(cc.value)) {
                throw std::invalid_argument(
                    "control value must be in [0, 127], got " + std::to_string(cc.value)
                );
            }
        }
        for (const auto& pb : track.pitch_bends) {
            (void)encode_time<T>(pb.time, "pitch bend time");
            if (!symusic_is_valid_pitch_bend(pb.value)) {
                throw std::invalid_argument(
                    "pitch bend value must be in [-8192, 8191], got " + std::to_string(pb.value)
                );
            }
        }
    }
}

}   // namespace

OwnedCScore OwnedCScore::from_raw(SymusicCScore&& raw) noexcept {
    OwnedCScore out;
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
    validate_score_for_export(score);

    ArenaPlanner planner;
    planner.reserve<SymusicCTrack>(score.tracks.size());
    planner.reserve<SymusicCTempo>(score.tempos.size());
    planner.reserve<SymusicCTimeSignature>(score.time_signatures.size());
    planner.reserve<SymusicCKeySignature>(score.key_signatures.size());
    plan_texts(score.markers, planner, "markers");

    for (const auto& track : score.tracks) {
        planner.reserve<char>(track.name.size());
        planner.reserve<SymusicCNote>(track.notes.size());
        planner.reserve<SymusicCControl>(track.controls.size());
        planner.reserve<SymusicCPitchBend>(track.pitch_bends.size());
        plan_texts(track.lyrics, planner, "lyrics");
    }

    const std::size_t                        total_bytes = planner.total_size();
    std::unique_ptr<std::byte, ArenaDeleter> arena_guard;
    if (total_bytes > 0) {
        auto* raw_buf
            = static_cast<std::byte*>(::operator new(total_bytes, std::align_val_t{kArenaAlign}));
        arena_guard.reset(raw_buf);
        std::memset(raw_buf, 0, total_bytes);
    }

    ArenaWriter   writer(arena_guard.get(), total_bytes);
    SymusicCScore out{};
    out.struct_size = sizeof(SymusicCScore);
    out.abi_version = SYMUSIC_C_ABI_VERSION;
    out.flags       = 0;
    out.tpq         = score.tpq();
    out.ttype       = ttype_code<T>();

    auto* c_tracks = writer.alloc<SymusicCTrack>(score.tracks.size());
    auto* c_tempos = writer.alloc<SymusicCTempo>(score.tempos.size());
    auto* c_ts     = writer.alloc<SymusicCTimeSignature>(score.time_signatures.size());
    auto* c_ks     = writer.alloc<SymusicCKeySignature>(score.key_signatures.size());

    out.tracks               = c_tracks;
    out.track_count          = score.tracks.size();
    out.tempos               = c_tempos;
    out.tempo_count          = score.tempos.size();
    out.time_signatures      = c_ts;
    out.time_signature_count = score.time_signatures.size();
    out.key_signatures       = c_ks;
    out.key_signature_count  = score.key_signatures.size();
    out.markers              = write_texts(score.markers, writer);

    for (std::size_t i = 0; i < score.tempos.size(); ++i) {
        c_tempos[i].time_bits = encode_time<T>(score.tempos[i].time, "tempo time");
        c_tempos[i].mspq      = score.tempos[i].mspq;
    }
    for (std::size_t i = 0; i < score.time_signatures.size(); ++i) {
        c_ts[i].time_bits   = encode_time<T>(score.time_signatures[i].time, "time signature time");
        c_ts[i].numerator   = score.time_signatures[i].numerator;
        c_ts[i].denominator = score.time_signatures[i].denominator;
    }
    for (std::size_t i = 0; i < score.key_signatures.size(); ++i) {
        c_ks[i].time_bits = encode_time<T>(score.key_signatures[i].time, "key signature time");
        c_ks[i].fifths    = score.key_signatures[i].fifths;
        c_ks[i].minor     = score.key_signatures[i].minor ? 1u : 0u;
    }

    for (std::size_t ti = 0; ti < score.tracks.size(); ++ti) {
        const auto& src = score.tracks[ti];
        auto&       dst = c_tracks[ti];

        if (!src.name.empty()) {
            char* name_buf = writer.alloc<char>(src.name.size());
            std::memcpy(name_buf, src.name.data(), src.name.size());
            dst.name     = name_buf;
            dst.name_len = src.name.size();
        }
        dst.program = src.program;
        dst.is_drum = src.is_drum ? 1u : 0u;

        auto* c_notes = writer.alloc<SymusicCNote>(src.notes.size());
        for (std::size_t i = 0; i < src.notes.size(); ++i) {
            c_notes[i].time_bits     = encode_time<T>(src.notes[i].time, "note time");
            c_notes[i].duration_bits = encode_duration<T>(src.notes[i].duration);
            c_notes[i].pitch         = src.notes[i].pitch;
            c_notes[i].velocity      = src.notes[i].velocity;
        }
        dst.notes      = c_notes;
        dst.note_count = src.notes.size();

        auto* c_controls = writer.alloc<SymusicCControl>(src.controls.size());
        for (std::size_t i = 0; i < src.controls.size(); ++i) {
            c_controls[i].time_bits = encode_time<T>(src.controls[i].time, "control time");
            c_controls[i].number    = src.controls[i].number;
            c_controls[i].value     = src.controls[i].value;
        }
        dst.controls      = c_controls;
        dst.control_count = src.controls.size();

        auto* c_bends = writer.alloc<SymusicCPitchBend>(src.pitch_bends.size());
        for (std::size_t i = 0; i < src.pitch_bends.size(); ++i) {
            c_bends[i].time_bits = encode_time<T>(src.pitch_bends[i].time, "pitch bend time");
            c_bends[i].value     = src.pitch_bends[i].value;
        }
        dst.pitch_bends      = c_bends;
        dst.pitch_bend_count = src.pitch_bends.size();

        dst.lyrics = write_texts(src.lyrics, writer);
    }

    out.release      = &release_c_score_arena;
    out.private_data = arena_guard.release();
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

    validate_typed_array(c.tracks, c.track_count, "tracks");
    validate_typed_array(c.tempos, c.tempo_count, "tempos");
    validate_typed_array(c.time_signatures, c.time_signature_count, "time_signatures");
    validate_typed_array(c.key_signatures, c.key_signature_count, "key_signatures");

    vec<Tempo<T>> tempos;
    tempos.reserve(c.tempo_count);
    for (std::size_t i = 0; i < c.tempo_count; ++i) {
        const auto& src = c.tempos[i];
        if (src.mspq <= 0) {
            throw std::invalid_argument(
                "tempo mspq must be positive, got " + std::to_string(src.mspq)
            );
        }
        Tempo<T> ev;
        ev.time = decode_time<T>(src.time_bits, "tempo time");
        ev.mspq = src.mspq;
        tempos.push_back(ev);
    }

    vec<TimeSignature<T>> time_signatures;
    time_signatures.reserve(c.time_signature_count);
    for (std::size_t i = 0; i < c.time_signature_count; ++i) {
        const auto& src = c.time_signatures[i];
        if (!symusic_is_valid_time_sig(src.numerator, src.denominator)) {
            throw std::invalid_argument(
                "invalid time signature " + std::to_string(src.numerator) + "/"
                + std::to_string(src.denominator)
            );
        }
        TimeSignature<T> ev;
        ev.time        = decode_time<T>(src.time_bits, "time signature time");
        ev.numerator   = src.numerator;
        ev.denominator = src.denominator;
        time_signatures.push_back(ev);
    }

    vec<KeySignature<T>> key_signatures;
    key_signatures.reserve(c.key_signature_count);
    for (std::size_t i = 0; i < c.key_signature_count; ++i) {
        const auto& src = c.key_signatures[i];
        if (!symusic_is_valid_key_fifths(src.fifths)) {
            throw std::invalid_argument(
                "key signature fifths must be in [-7, 7], got " + std::to_string(src.fifths)
            );
        }
        if (src.minor > 1u) {
            throw std::invalid_argument(
                "key signature minor must be 0 or 1, got " + std::to_string(src.minor)
            );
        }
        KeySignature<T> ev;
        ev.time   = decode_time<T>(src.time_bits, "key signature time");
        ev.fifths = src.fifths;
        ev.minor  = src.minor != 0u;
        key_signatures.push_back(ev);
    }

    auto markers = import_texts<T>(c.markers, "markers");

    vec<Track<T>> tracks;
    tracks.reserve(c.track_count);
    for (std::size_t ti = 0; ti < c.track_count; ++ti) {
        const auto& src = c.tracks[ti];

        std::string name;
        if (src.name_len > 0) {
            if (src.name == nullptr) {
                throw std::invalid_argument("track name is null with non-zero name_len");
            }
            if (!is_valid_utf8(reinterpret_cast<const std::uint8_t*>(src.name), src.name_len)) {
                throw std::invalid_argument("track name contains invalid UTF-8");
            }
            name.assign(src.name, src.name_len);
        }
        if (!symusic_is_valid_midi7(src.program)) {
            throw std::invalid_argument(
                "track program must be in [0, 127], got " + std::to_string(src.program)
            );
        }
        if (src.is_drum > 1u) {
            throw std::invalid_argument(
                "track is_drum must be 0 or 1, got " + std::to_string(src.is_drum)
            );
        }

        validate_typed_array(src.notes, src.note_count, "notes");
        validate_typed_array(src.controls, src.control_count, "controls");
        validate_typed_array(src.pitch_bends, src.pitch_bend_count, "pitch_bends");

        vec<Note<T>> notes;
        notes.reserve(src.note_count);
        for (std::size_t i = 0; i < src.note_count; ++i) {
            const auto& n = src.notes[i];
            if (!symusic_is_valid_midi7(n.pitch)) {
                throw std::invalid_argument(
                    "note pitch must be in [0, 127], got " + std::to_string(n.pitch)
                );
            }
            if (!symusic_is_valid_midi7(n.velocity)) {
                throw std::invalid_argument(
                    "note velocity must be in [0, 127], got " + std::to_string(n.velocity)
                );
            }
            Note<T> ev;
            ev.time     = decode_time<T>(n.time_bits, "note time");
            ev.duration = decode_duration<T>(n.duration_bits);
            ev.pitch    = n.pitch;
            ev.velocity = n.velocity;
            notes.push_back(ev);
        }

        vec<ControlChange<T>> controls;
        controls.reserve(src.control_count);
        for (std::size_t i = 0; i < src.control_count; ++i) {
            const auto& cc = src.controls[i];
            if (!symusic_is_valid_midi7(cc.number)) {
                throw std::invalid_argument(
                    "control number must be in [0, 127], got " + std::to_string(cc.number)
                );
            }
            if (!symusic_is_valid_midi7(cc.value)) {
                throw std::invalid_argument(
                    "control value must be in [0, 127], got " + std::to_string(cc.value)
                );
            }
            ControlChange<T> ev;
            ev.time   = decode_time<T>(cc.time_bits, "control time");
            ev.number = cc.number;
            ev.value  = cc.value;
            controls.push_back(ev);
        }

        vec<PitchBend<T>> pitch_bends;
        pitch_bends.reserve(src.pitch_bend_count);
        for (std::size_t i = 0; i < src.pitch_bend_count; ++i) {
            const auto& pb = src.pitch_bends[i];
            if (!symusic_is_valid_pitch_bend(pb.value)) {
                throw std::invalid_argument(
                    "pitch bend value must be in [-8192, 8191], got " + std::to_string(pb.value)
                );
            }
            PitchBend<T> ev;
            ev.time  = decode_time<T>(pb.time_bits, "pitch bend time");
            ev.value = pb.value;
            pitch_bends.push_back(ev);
        }

        auto lyrics = import_texts<T>(src.lyrics, "lyrics");

        tracks.emplace_back(
            std::move(name),
            src.program,
            src.is_drum != 0u,
            std::move(notes),
            std::move(controls),
            std::move(pitch_bends),
            std::move(lyrics)
        );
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
