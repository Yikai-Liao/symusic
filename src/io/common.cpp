#include "io/common.h"

#include <array>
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

void reject_directory_or_fifo(const char* const op, const std::filesystem::path& path) {
    std::error_code ec;
    const auto      status = std::filesystem::status(path, ec);
    if (ec) { return; }
    if (std::filesystem::is_directory(status)) { throw_fs_error(op, path, EISDIR); }
    if (std::filesystem::is_fifo(status)) { throw_fs_error(op, path, ESPIPE); }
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
    reject_directory_or_fifo("read file", path);

    UniqueFile file = open_file(path, false);

    vec<u8>         buffer;
    std::error_code ec;
    const auto      file_sz = std::filesystem::file_size(path, ec);
    if (!ec && file_sz > 0 && file_sz <= buffer.max_size()) {
        buffer.reserve(static_cast<std::size_t>(file_sz));
    }

    std::array<u8, 65536> chunk{};
    for (;;) {
        errno                 = 0;
        const std::size_t got = std::fread(chunk.data(), 1, chunk.size(), file.get());
        if (got > 0) { buffer.insert(buffer.end(), chunk.data(), chunk.data() + got); }
        if (got < chunk.size()) {
            if (std::feof(file.get()) != 0) { break; }
            if (std::ferror(file.get()) != 0) {
#ifdef EINTR
                if (errno == EINTR) {
                    std::clearerr(file.get());
                    continue;
                }
#endif
                throw_fs_error("read file", path, errno);
            }
        }
    }
    return buffer;
}

void write_binary_file(const std::filesystem::path& path, const std::span<const u8> data) {
    reject_directory_or_fifo("write file", path);

    UniqueFile  file    = open_file(path, true);
    std::size_t written = 0;
    while (written < data.size()) {
        errno = 0;
        const std::size_t step
            = std::fwrite(data.data() + written, 1, data.size() - written, file.get());
        if (step > 0) {
            written += step;
            continue;
        }
#ifdef EINTR
        if (errno == EINTR) {
            std::clearerr(file.get());
            continue;
        }
#endif
        throw_fs_error("write file", path, errno);
    }

    errno                = 0;
    std::FILE* const raw = file.release();
    if (std::fclose(raw) != 0) { throw_fs_error("close file", path, errno); }
}

}   // namespace symusic::detail
