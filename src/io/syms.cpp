#include "syms.h"

namespace symusic::detail::syms {

std::size_t checked_add_size(const std::size_t a, const std::size_t b) {
    if (a > std::numeric_limits<std::size_t>::max() - b) [[unlikely]] {
        throw std::overflow_error("SYMS buffer size overflows size_t");
    }
    return a + b;
}

Header parse_header(const std::span<const u8> bytes, const std::optional<RootKind> expected_root) {
    if (bytes.size() < HEADER_SIZE) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS header is truncated: expected at least 24 bytes, got "
            + std::to_string(bytes.size())
        );
    }
    const u8* const data = bytes.data();
    if (!std::equal(MAGIC.begin(), MAGIC.end(), data)) [[unlikely]] {
        throw std::invalid_argument("SYMS magic mismatch: expected 'SYMS'");
    }
    const u32 version = load_le<u32>(data + 4);
    if (version != SYMS_VERSION) [[unlikely]] {
        throw std::invalid_argument(
            "incompatible SYMS version: expected " + std::to_string(SYMS_VERSION) + ", got "
            + std::to_string(version)
        );
    }
    const u64 total_size = load_le<u64>(data + 8);
    if (total_size != static_cast<u64>(bytes.size())) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS total_size mismatch: header says " + std::to_string(total_size) + ", buffer has "
            + std::to_string(bytes.size())
        );
    }
    const i32 tpq       = load_le<i32>(data + 16);
    const u8  raw_ttype = data[20];
    const u8  raw_root  = data[21];
    if (data[22] != 0 || data[23] != 0) [[unlikely]] {
        throw std::invalid_argument("SYMS header padding must be zero");
    }
    if (raw_ttype > static_cast<u8>(WireTType::Second)) [[unlikely]] {
        throw std::invalid_argument("SYMS ttype must be in 0..2, got " + std::to_string(raw_ttype));
    }
    if (raw_root > LAST_ROOT) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS root_kind must be in 0.." + std::to_string(LAST_ROOT) + ", got "
            + std::to_string(raw_root)
        );
    }
    const auto root = static_cast<RootKind>(raw_root);
    if (expected_root && root != *expected_root) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS root_kind mismatch: expected " + std::to_string(static_cast<u8>(*expected_root))
            + ", got " + std::to_string(raw_root)
        );
    }
    if (root == RootKind::Score) {
        static_cast<void>(checked_tpq(tpq));
    } else if (tpq != 0) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS ticks_per_quarter must be 0 for a non-Score root, got " + std::to_string(tpq)
        );
    }
    return Header{tpq, static_cast<WireTType>(raw_ttype), root};
}

const u8* Reader::take(const std::size_t size, const char* const field) {
    if (size > remaining()) [[unlikely]] {
        throw std::invalid_argument(std::string("SYMS buffer is truncated in ") + field);
    }
    const u8* const start = cursor_;
    cursor_ += size;
    return start;
}

std::size_t Reader::count(const std::size_t min_item_size, const char* const field) {
    const u64 count = get<u64>(field);
    if (count > remaining() / min_item_size) [[unlikely]] {
        throw std::invalid_argument(
            std::string("SYMS ") + field + " count " + std::to_string(count)
            + " does not fit in the remaining " + std::to_string(remaining()) + " bytes"
        );
    }
    return static_cast<std::size_t>(count);
}

std::string Reader::string(const char* const field) {
    const u64 length = get<u64>(field);
    // Compare in u64 before narrowing: on a 32-bit size_t the cast below could wrap a huge
    // length into a small one that `take` would accept.
    if (length > remaining()) [[unlikely]] {
        throw std::invalid_argument(std::string("SYMS buffer is truncated in ") + field);
    }
    const std::string_view text(
        reinterpret_cast<const char*>(take(static_cast<std::size_t>(length), field)),
        static_cast<std::size_t>(length)
    );
    if (!is_valid_utf8(text)) [[unlikely]] {
        throw std::invalid_argument(std::string("SYMS ") + field + " is not valid UTF-8");
    }
    return std::string(text);
}

void Reader::finish() const {
    if (remaining() != 0) [[unlikely]] {
        throw std::invalid_argument(
            "SYMS trailing bytes: " + std::to_string(remaining()) + " bytes after the root value"
        );
    }
}

}   // namespace symusic::detail::syms

namespace symusic {

template<TType T>
vec<u8> Score<T>::to_bytes() const {
    return detail::syms::encode<detail::syms::RootKind::Score, T>(*this, tpq_);
}

template<TType T>
Score<T> Score<T>::from_bytes(const std::span<const u8> bytes) {
    namespace sf = detail::syms;
    return sf::decode_in_stored_unit<sf::RootKind::Score>(bytes, [](auto score) -> Score<T> {
        if constexpr (std::same_as<decltype(score), Score<T>>) {
            return score;
        } else {
            return score.template to<T>();
        }
    });
}

template vec<u8>        Score<Tick>::to_bytes() const;
template vec<u8>        Score<Quarter>::to_bytes() const;
template vec<u8>        Score<Second>::to_bytes() const;
template Score<Tick>    Score<Tick>::from_bytes(std::span<const u8>);
template Score<Quarter> Score<Quarter>::from_bytes(std::span<const u8>);
template Score<Second>  Score<Second>::from_bytes(std::span<const u8>);

}   // namespace symusic
