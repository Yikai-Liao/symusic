// libFuzzer target for the canonical versioned SYMS format decoder.
//
// Exercises:
// - Public Score<Tick/Quarter/Second>::from_bytes (including cross-unit conversion).
// - All five wire root kinds (Score, Track, TrackList, NumericEventList, TextEventList)
//   and all three wire time units via the internal exact decoders.
// - Canonical round-trip invariants: any buffer accepted by its exact native decoder MUST
//   re-encode to the exact input byte sequence and re-decode to an equal value.
//
// Only std::invalid_argument and std::overflow_error are caught; std::bad_alloc or any
// unexpected exception terminates so memory-amplification bugs fail fuzzing loudly.

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <stdexcept>

#include "io/syms.h"
#include "symusic/score.h"

namespace {

namespace sf = symusic::detail::syms;

using symusic::Quarter;
using symusic::Score;
using symusic::Second;
using symusic::Tick;
using symusic::u8;
using symusic::vec;

[[noreturn]] void invariant_failed() noexcept { std::abort(); }

void check_same_bytes(const vec<u8>& reencoded, const std::span<const u8> original) noexcept {
    if (reencoded.size() != original.size()) { invariant_failed(); }
    if (!original.empty() && std::memcmp(reencoded.data(), original.data(), original.size()) != 0) {
        invariant_failed();
    }
}

template<typename Decode>
[[nodiscard]] auto try_decode(Decode&& decode) -> std::optional<decltype(decode())> {
    try {
        return decode();
    } catch (const std::invalid_argument&) {
    } catch (const std::overflow_error&) {}
    return std::nullopt;
}

void check_roundtrip(std::span<const u8> bytes, auto&& decode, auto&& encode) {
    const auto decoded = try_decode([&] { return decode(bytes); });
    if (!decoded) { return; }
    const auto wire = encode(*decoded);
    check_same_bytes(wire, bytes);
    if (!(decode(wire) == *decoded)) { invariant_failed(); }
}

[[nodiscard]] vec<u8> encode(const sf::SectionLayout& layout, auto&& write) {
    vec<u8> bytes(layout.total_size);
    write(bytes);
    return bytes;
}

template<symusic::TType T>
void fuzz_exact(const sf::ParsedHeader& header, const std::span<const u8> bytes) {
    switch (header.root_kind) {
    case sf::RootKind::Score:
        check_roundtrip(
            bytes,
            [&](auto wire) { return sf::decode_score_native<T>(wire, header); },
            [](const auto& score) { return score.to_bytes(); }
        );
        return;
    case sf::RootKind::Track:
    case sf::RootKind::TrackList:
        check_roundtrip(
            bytes,
            [&](auto wire) { return sf::decode_track_range_native<T>(wire, header); },
            [&](const auto& tracks) {
                const auto layout = sf::plan_track_range<T>(tracks);
                return encode(layout, [&](auto& wire) {
                    sf::write_track_range<T>(tracks, header.root_kind, layout, wire);
                });
            }
        );
        return;
    case sf::RootKind::TextEventList:
        check_roundtrip(bytes, sf::decode_text_event_list_native<T>, [](const auto& events) {
            const auto layout = sf::plan_text_event_list<T>(events);
            return encode(layout, [&](auto& wire) {
                sf::write_text_event_list<T>(events, layout, wire);
            });
        });
        return;
    case sf::RootKind::NumericEventList:
        const auto kind = try_decode([&] { return sf::inspect_numeric_list_kind(bytes); });
        if (!kind) { return; }
        sf::dispatch_numeric_event_list<T>(*kind, [&]<typename E>() {
            check_roundtrip(bytes, sf::decode_numeric_event_list_native<E>, [](const auto& events) {
                const auto layout = sf::plan_numeric_event_list<E>(events);
                return encode(layout, [&](auto& wire) {
                    sf::write_numeric_event_list<E>(events, layout, wire);
                });
            });
        });
        return;
    }
}

template<symusic::TType TargetT>
void try_public_decode(const std::span<const u8> bytes) {
    const auto decoded = try_decode([&] { return Score<TargetT>::from_bytes(bytes); });
    if (decoded && !(Score<TargetT>::from_bytes(decoded->to_bytes()) == *decoded)) {
        invariant_failed();
    }
}

}   // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, std::size_t size) {
    const std::span<const u8> bytes{data, size};
    const auto                header = try_decode([&] { return sf::parse_header(bytes); });
    if (!header) { return 0; }
    sf::dispatch_wire_ttype(*header, [&](auto unit) {
        fuzz_exact<decltype(unit)>(*header, bytes);
    });
    if (header->root_kind == sf::RootKind::Score) {
        try_public_decode<Tick>(bytes);
        try_public_decode<Quarter>(bytes);
        try_public_decode<Second>(bytes);
    }
    return 0;
}
