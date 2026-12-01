// libFuzzer target for the canonical versioned SYMS format decoder.
//
// Exercises:
// - Public Score<Tick/Quarter/Second>::from_bytes (including cross-unit conversion).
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

template<sf::RootKind Root, symusic::TType T>
void fuzz_root(const std::span<const u8> bytes) {
    check_roundtrip(bytes, sf::decode<Root, T>, [](const auto& value) {
        if constexpr (Root == sf::RootKind::Score) {
            return value.to_bytes();
        } else {
            return sf::encode<Root, T>(value);
        }
    });
}

template<symusic::TType T>
void fuzz_exact(const sf::RootKind root, const std::span<const u8> bytes) {
    switch (root) {
    case sf::RootKind::Score: return fuzz_root<sf::RootKind::Score, T>(bytes);
    case sf::RootKind::Track: return fuzz_root<sf::RootKind::Track, T>(bytes);
    case sf::RootKind::TrackList: return fuzz_root<sf::RootKind::TrackList, T>(bytes);
    default:
        sf::dispatch_event_root<T>(root, [&]<typename E>() {
            fuzz_root<sf::EVENT_ROOT<E>, T>(bytes);
        });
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
    sf::dispatch_ttype(header->ttype, [&](auto unit) {
        fuzz_exact<decltype(unit)>(header->root, bytes);
    });
    if (header->root == sf::RootKind::Score) {
        try_public_decode<Tick>(bytes);
        try_public_decode<Quarter>(bytes);
        try_public_decode<Second>(bytes);
    }
    return 0;
}
