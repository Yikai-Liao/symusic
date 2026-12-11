#include "io/common.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace symusic::detail {

namespace {

[[noreturn]] void throw_fs_error(
    const char* const op, const std::filesystem::path& path, const int err_num
) {
    throw std::filesystem::filesystem_error(
        op, path, std::error_code(err_num != 0 ? err_num : EIO, std::generic_category())
    );
}

class FdGuard {
public:
    explicit FdGuard(const int fd) noexcept : fd_(fd) {}
    FdGuard(const FdGuard&)            = delete;
    FdGuard& operator=(const FdGuard&) = delete;

    ~FdGuard() {
        if (fd_ >= 0) { close_descriptor(); }
    }

    int get() const noexcept { return fd_; }

    void close(const std::filesystem::path& path) {
        // Never retry close() on EINTR: Linux closes the descriptor even on EINTR, so retrying
        // could close a descriptor reused by another thread.
        if (close_descriptor() != 0 && errno != EINTR) {
            throw_fs_error("close file", path, errno);
        }
    }

private:
    int close_descriptor() noexcept {
        const int fd = std::exchange(fd_, -1);
        errno        = 0;
#ifdef _WIN32
        return ::_close(fd);
#else
        return ::close(fd);
#endif
    }

    int fd_;
};

#ifdef _WIN32
using FileStat = struct ::_stat64;
#else
using FileStat = struct ::stat;
#endif

int non_regular_file_error(const FileStat& st) {
#ifdef _WIN32
    const auto mode = st.st_mode & _S_IFMT;
    if (mode == _S_IFDIR) { return EISDIR; }
    return mode == _S_IFREG ? 0 : ESPIPE;
#else
    if (S_ISDIR(st.st_mode)) { return EISDIR; }
    return S_ISREG(st.st_mode) ? 0 : ESPIPE;
#endif
}

int open_file(const std::filesystem::path& path, const bool for_write) {
    int fd;
#ifdef _WIN32
    const int flags = for_write ? _O_WRONLY | _O_CREAT | _O_TRUNC : _O_RDONLY;
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
    fd = ::_wopen(path.c_str(), flags | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#else
    const int flags = for_write ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY;
    do {
        // O_NONBLOCK prevents open() from blocking on a FIFO with no peer.
        fd = ::open(path.c_str(), flags | O_CLOEXEC | O_NONBLOCK, 0666);
    } while (fd < 0 && errno == EINTR);
#endif
    if (fd >= 0) { return fd; }

    int err = errno;
#ifdef _WIN32
    // Windows _wopen reports EACCES for directories; normalize to EISDIR for parity with POSIX.
    std::error_code ec;
    if (err == EACCES && std::filesystem::is_directory(path, ec)) { err = EISDIR; }
#else
    // Normalize open() failures on non-regular files (e.g. ENXIO for a write-only FIFO with no
    // reader) to EISDIR or ESPIPE.
    FileStat st{};
    if (::stat(path.c_str(), &st) == 0) {
        if (const int type_err = non_regular_file_error(st); type_err != 0) { err = type_err; }
    }
#endif
    throw_fs_error(for_write ? "open file for writing" : "open file for reading", path, err);
}

// Check the open descriptor rather than the path to avoid a TOCTOU race between stat and open.
FileStat regular_file_status(const int fd, const std::filesystem::path& path) {
    FileStat st{};
#ifdef _WIN32
    const int result = ::_fstat64(fd, &st);
#else
    const int result = ::fstat(fd, &st);
#endif
    if (result != 0) { throw_fs_error("stat file", path, errno); }
    if (const int err = non_regular_file_error(st); err != 0) {
        throw_fs_error("stat file", path, err);
    }
    return st;
}

}   // namespace

vec<u8> read_binary_file(const std::filesystem::path& path) {
    FdGuard    file(open_file(path, false));
    const auto st = regular_file_status(file.get(), path);

    vec<u8> buffer;
    if (st.st_size > 0) {
        const auto capacity
            = std::min<std::uintmax_t>(static_cast<std::uintmax_t>(st.st_size), buffer.max_size());
        buffer.reserve(static_cast<std::size_t>(capacity));
    }

    std::array<u8, 65536> chunk;
    for (;;) {
#ifdef _WIN32
        const auto got = ::_read(file.get(), chunk.data(), static_cast<unsigned int>(chunk.size()));
#else
        const auto got = ::read(file.get(), chunk.data(), chunk.size());
#endif
        if (got < 0) {
            if (errno == EINTR) { continue; }
            throw_fs_error("read file", path, errno);
        }
        if (got == 0) { break; }
        buffer.insert(buffer.end(), chunk.data(), chunk.data() + got);
    }
    file.close(path);
    return buffer;
}

void write_binary_file(const std::filesystem::path& path, const std::span<const u8> data) {
    FdGuard file(open_file(path, true));
    regular_file_status(file.get(), path);

    // Cap each write at 1 GiB so count fits in Windows unsigned int and POSIX SSIZE_MAX.
    constexpr auto MAX_WRITE_CHUNK = std::size_t{1} << 30;
    std::size_t    written         = 0;
    while (written < data.size()) {
        const auto count = std::min(data.size() - written, MAX_WRITE_CHUNK);
#ifdef _WIN32
        const auto step
            = ::_write(file.get(), data.data() + written, static_cast<unsigned int>(count));
#else
        const auto step = ::write(file.get(), data.data() + written, count);
#endif
        if (step < 0) {
            if (errno == EINTR) { continue; }
            throw_fs_error("write file", path, errno);
        }
        if (step == 0) { throw_fs_error("write file", path, EIO); }
        written += static_cast<std::size_t>(step);
    }
    file.close(path);
}

}   // namespace symusic::detail
