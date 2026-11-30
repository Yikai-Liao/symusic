#pragma once

#include <filesystem>
#include <span>

#include "symusic/mtype.h"

namespace symusic::detail {

// Repo-private binary file I/O reporting errors as std::filesystem::filesystem_error.
[[nodiscard]] vec<u8> read_binary_file(const std::filesystem::path& path);
void write_binary_file(const std::filesystem::path& path, std::span<const u8> data);

}   // namespace symusic::detail
