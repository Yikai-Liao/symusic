#include "utils.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

namespace symusic::detail {

namespace {

constexpr std::string_view kReplacementChar = "\xEF\xBF\xBD";

// Valid sequences return their width. Invalid sequences return the negative length of
// their maximal valid prefix, or -1 for an invalid leading byte.
int utf8_width(const std::string_view bytes) noexcept {
    const auto lead = static_cast<u8>(bytes.front());
    if (lead < 0x80) { return 1; }
    if (lead < 0xc2 || lead > 0xf4) { return -1; }
    const int width = lead < 0xe0 ? 2 : (lead < 0xf0 ? 3 : 4);
    for (int i = 1; i < width; ++i) {
        const auto index = static_cast<std::size_t>(i);
        if (index == bytes.size()) { return -i; }
        const auto byte = static_cast<u8>(bytes[index]);
        // First continuation bounds reject overlong forms, surrogates and > U+10FFFF.
        const u8 low  = i == 1 && lead == 0xe0 ? 0xa0 : (i == 1 && lead == 0xf0 ? 0x90 : 0x80);
        const u8 high = i == 1 && lead == 0xed ? 0x9f : (i == 1 && lead == 0xf4 ? 0x8f : 0xbf);
        if (byte < low || byte > high) { return -i; }
    }
    return width;
}

}   // namespace

bool is_valid_utf8(std::string_view input) noexcept {
    while (!input.empty()) {
        const int width = utf8_width(input);
        if (width < 0) { return false; }
        input.remove_prefix(static_cast<std::size_t>(width));
    }
    return true;
}

std::string decode_utf8_lossy(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    while (!input.empty()) {
        const int width = utf8_width(input);
        if (width < 0) {
            out.append(kReplacementChar);
            input.remove_prefix(static_cast<std::size_t>(-width));
        } else {
            const auto size = static_cast<std::size_t>(width);
            out.append(input.substr(0, size));
            input.remove_prefix(size);
        }
    }
    return out;
}

void throw_i32_overflow(const i64 value) {
    throw std::overflow_error(
        "symusic: time value " + std::to_string(value) + " is out of the 32-bit tick range"
    );
}

void throw_f64_not_i32(const f64 value) {
    if (std::isnan(value)) { throw std::invalid_argument("symusic: time value is NaN"); }
    throw std::overflow_error(
        "symusic: time value " + std::to_string(value) + " is out of the 32-bit tick range"
    );
}

void throw_non_finite(const char* const field_name) {
    throw std::invalid_argument(std::string("symusic: ") + field_name + " must be finite");
}

}   // namespace symusic::detail
