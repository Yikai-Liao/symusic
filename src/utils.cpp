#include "utils.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

namespace symusic::detail {

namespace {

constexpr std::string_view kReplacementChar = "\xEF\xBF\xBD";

bool is_continuation(const u8 byte) noexcept { return (byte & 0xC0u) == 0x80u; }

}   // namespace

std::string decode_utf8_lossy(const std::string_view input) {
    std::string out;
    out.reserve(input.size());

    const std::size_t n = input.size();
    std::size_t       i = 0;
    while (i < n) {
        const auto b0 = static_cast<u8>(input[i]);
        if (b0 <= 0x7Fu) {
            out.push_back(static_cast<char>(b0));
            ++i;
            continue;
        }
        if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 < n && is_continuation(static_cast<u8>(input[i + 1]))) {
                out.append(input.substr(i, 2));
                i += 2;
                continue;
            }
            out.append(kReplacementChar);
            ++i;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            const u8 low  = (b0 == 0xE0u) ? 0xA0u : 0x80u;
            const u8 high = (b0 == 0xEDu) ? 0x9Fu : 0xBFu;
            if (i + 1 < n) {
                const auto b1 = static_cast<u8>(input[i + 1]);
                if (b1 >= low && b1 <= high) {
                    if (i + 2 < n && is_continuation(static_cast<u8>(input[i + 2]))) {
                        out.append(input.substr(i, 3));
                        i += 3;
                        continue;
                    }
                    // Maximal subpart is the valid 2-byte prefix [b0, b1].
                    out.append(kReplacementChar);
                    i += 2;
                    continue;
                }
            }
            out.append(kReplacementChar);
            ++i;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            const u8 low  = (b0 == 0xF0u) ? 0x90u : 0x80u;
            const u8 high = (b0 == 0xF4u) ? 0x8Fu : 0xBFu;
            if (i + 1 < n) {
                const auto b1 = static_cast<u8>(input[i + 1]);
                if (b1 >= low && b1 <= high) {
                    if (i + 2 < n && is_continuation(static_cast<u8>(input[i + 2]))) {
                        if (i + 3 < n && is_continuation(static_cast<u8>(input[i + 3]))) {
                            out.append(input.substr(i, 4));
                            i += 4;
                            continue;
                        }
                        // Maximal subpart is the valid 3-byte prefix [b0, b1, b2].
                        out.append(kReplacementChar);
                        i += 3;
                        continue;
                    }
                    // Maximal subpart is the valid 2-byte prefix [b0, b1].
                    out.append(kReplacementChar);
                    i += 2;
                    continue;
                }
            }
            out.append(kReplacementChar);
            ++i;
            continue;
        }
        // Invalid lead byte (0x80..0xC1, 0xF5..0xFF).
        out.append(kReplacementChar);
        ++i;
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

void throw_f32_overflow(const char* const field_name, const f64 value) {
    throw std::overflow_error(
        std::string("symusic: ") + field_name + " " + std::to_string(value)
        + " is out of the finite float32 range"
    );
}

void throw_non_finite(const char* const field_name) {
    throw std::invalid_argument(std::string("symusic: ") + field_name + " must be finite");
}

}   // namespace symusic::detail
