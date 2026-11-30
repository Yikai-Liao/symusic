#include "io/common.h"

#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <system_error>
#include <utility>

namespace symusic::detail {

namespace {

struct FileCloser {
    void operator()(std::FILE* const file) const noexcept {
        if (file != nullptr) { std::fclose(file); }
    }
};

using UniqueFile = std::unique_ptr<std::FILE, FileCloser>;

[[noreturn]] void throw_fs_error(
    const char* const op, const std::filesystem::path& path, const int err_num
) {
    throw std::filesystem::filesystem_error(
        op, path, std::error_code(err_num != 0 ? err_num : EIO, std::generic_category())
    );
}

UniqueFile open_file(const std::filesystem::path& path, const bool for_write) {
#ifdef _WIN32
    std::FILE*    raw = nullptr;
    const errno_t err = _wfopen_s(&raw, path.c_str(), for_write ? L"wb" : L"rb");
    if (err != 0 || raw == nullptr) {
        throw_fs_error(for_write ? "open file for writing" : "open file for reading", path, err);
    }
    return UniqueFile(raw);
#else
    errno          = 0;
    std::FILE* raw = std::fopen(path.c_str(), for_write ? "wb" : "rb");
    if (raw == nullptr) {
        throw_fs_error(for_write ? "open file for writing" : "open file for reading", path, errno);
    }
    return UniqueFile(raw);
#endif
}

}   // namespace

vec<u8> read_binary_file(const std::filesystem::path& path) {
    std::error_code ec;
    const auto      status = std::filesystem::status(path, ec);
    if (!ec && std::filesystem::is_directory(status)) { throw_fs_error("read file", path, EISDIR); }

    UniqueFile file = open_file(path, false);

    if (std::fseek(file.get(), 0, SEEK_END) != 0) { throw_fs_error("seek file", path, errno); }
    const long end_pos = std::ftell(file.get());
    if (end_pos < 0 || !std::in_range<std::size_t>(end_pos)) {
        throw_fs_error("determine file size", path, errno != 0 ? errno : EOVERFLOW);
    }
    if (std::fseek(file.get(), 0, SEEK_SET) != 0) { throw_fs_error("seek file", path, errno); }

    const auto size = static_cast<std::size_t>(end_pos);
    vec<u8>    buffer(size);
    if (size != 0 && std::fread(buffer.data(), 1, size, file.get()) != size) {
        throw_fs_error("read file", path, errno);
    }
    return buffer;
}

void write_binary_file(const std::filesystem::path& path, const std::span<const u8> data) {
    std::error_code ec;
    const auto      status = std::filesystem::status(path, ec);
    if (!ec && std::filesystem::is_directory(status)) {
        throw_fs_error("write file", path, EISDIR);
    }

    UniqueFile file = open_file(path, true);
    if (!data.empty() && std::fwrite(data.data(), 1, data.size(), file.get()) != data.size()) {
        throw_fs_error("write file", path, errno);
    }
    if (std::fflush(file.get()) != 0) { throw_fs_error("flush file", path, errno); }
}

}   // namespace symusic::detail
