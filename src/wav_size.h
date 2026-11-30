#pragma once

#include <cstddef>
#include <limits>
#include <stdexcept>

#include "symusic/mtype.h"

namespace symusic::detail {

inline constexpr u32 PCM_WAV_HEADER_BYTES   = 44;
inline constexpr u32 FLOAT_WAV_HEADER_BYTES = 58;
inline constexpr u32 RIFF_PREFIX_BYTES      = 8;   // "RIFF" and uint32 chunk size

// Check sizes before multiplying the sample count or touching any sample bytes.
[[nodiscard]] inline std::size_t checked_wav_size(
    const std::size_t sample_count,
    const u16         bytes_per_sample,
    const u32         header_bytes = PCM_WAV_HEADER_BYTES
) {
    const auto max_data = std::numeric_limits<u32>::max() - (header_bytes - RIFF_PREFIX_BYTES);
    if (sample_count > max_data / bytes_per_sample) {
        throw std::overflow_error("WAV output exceeds 4 GiB RIFF limit");
    }
    const u64 total = header_bytes + static_cast<u64>(sample_count) * bytes_per_sample;
    if (total > std::numeric_limits<std::size_t>::max()) {
        throw std::overflow_error("WAV output size exceeds addressable memory");
    }
    return static_cast<std::size_t>(total);
}

}   // namespace symusic::detail
