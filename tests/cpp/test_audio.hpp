#pragma once

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#ifndef _WIN32
#include <cerrno>
#include <future>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <catch2/catch_all.hpp>

#include "symusic/audio.h"

namespace symusic_test_audio {

inline std::uint16_t read_u16_le(const std::span<const std::uint8_t> buf, const std::size_t off) {
    return static_cast<std::uint16_t>(buf[off])
           | static_cast<std::uint16_t>(static_cast<std::uint16_t>(buf[off + 1]) << 8u);
}

inline std::uint32_t read_u32_le(const std::span<const std::uint8_t> buf, const std::size_t off) {
    return static_cast<std::uint32_t>(buf[off]) | (static_cast<std::uint32_t>(buf[off + 1]) << 8u)
           | (static_cast<std::uint32_t>(buf[off + 2]) << 16u)
           | (static_cast<std::uint32_t>(buf[off + 3]) << 24u);
}

inline std::int16_t read_i16_le(const std::span<const std::uint8_t> buf, const std::size_t off) {
    return static_cast<std::int16_t>(read_u16_le(buf, off));
}

inline float read_f32_le(const std::span<const std::uint8_t> buf, const std::size_t off) {
    return std::bit_cast<float>(read_u32_le(buf, off));
}

inline std::string read_tag(const std::span<const std::uint8_t> buf, const std::size_t off) {
    return {
        static_cast<char>(buf[off]),
        static_cast<char>(buf[off + 1]),
        static_cast<char>(buf[off + 2]),
        static_cast<char>(buf[off + 3])
    };
}

inline std::vector<std::uint8_t> read_all_bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.is_open());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct TempDirGuard {
    std::filesystem::path path;

    TempDirGuard() {
        const auto base = std::filesystem::temp_directory_path();
        for (int attempt = 0; attempt < 64; ++attempt) {
            auto            candidate = base / ("symusic_audio_test_" + std::to_string(attempt));
            std::error_code ec;
            if (std::filesystem::create_directory(candidate, ec)) {
                path = std::move(candidate);
                return;
            }
        }
        FAIL("could not create temporary directory for audio tests");
    }

    ~TempDirGuard() {
        if (!path.empty()) {
            std::error_code ec;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(path, ec)) {
                std::filesystem::permissions(
                    entry.path(),
                    std::filesystem::perms::owner_all,
                    std::filesystem::perm_options::add,
                    ec
                );
            }
            std::filesystem::remove_all(path, ec);
        }
    }
};

}   // namespace symusic_test_audio

TEST_CASE("AudioBuffer and RenderOptions defaults", "[symusic][audio]") {
    symusic::RenderOptions opts;
    REQUIRE(opts.channels == symusic::AudioChannels::Stereo);
    REQUIRE(!opts.sample_frames.has_value());
    REQUIRE(opts.tail_seconds == 1.0);

    symusic::AudioBuffer empty;
    REQUIRE(empty.channels == 0);
    REQUIRE(empty.sample_rate == 0);
    REQUIRE(empty.sample_frames() == 0);

    symusic::AudioBuffer mono{{0.1f, 0.2f, 0.3f}, 1, 44100};
    REQUIRE(mono.sample_frames() == 3);

    symusic::AudioBuffer stereo{{0.1f, -0.1f, 0.2f, -0.2f}, 2, 48000};
    REQUIRE(stereo.sample_frames() == 2);
}

TEST_CASE(
    "WAV PCM16 encoding, clamping, and double half-away-from-zero rounding", "[symusic][audio]"
) {
    using namespace symusic_test_audio;

    SECTION("Stereo header and sample values") {
        const float below_half = std::nextafter(0.5f, 0.0f);
        // 0.5 * 32767.0 = 16383.5 -> 16384 (half away from zero).
        // nextafter(0.5f, 0.0f) * 32767.0 in double = 16383.499023... -> 16383 (no f32 tie drift).
        const std::vector<float> samples
            = {0.0f,
               -0.0f,
               1.0f,
               -1.0f,
               1.5f,
               -2.5f,
               0.5f,
               -0.5f,
               below_half,
               -below_half,
               1e20f,
               -1e20f};
        const auto bytes = symusic::to_wav(
            samples, 48000, symusic::AudioChannels::Stereo, symusic::AudioEncoding::Pcm16
        );

        REQUIRE(bytes.size() == 44 + samples.size() * 2);
        REQUIRE(read_tag(bytes, 0) == "RIFF");
        REQUIRE(read_u32_le(bytes, 4) == 36u + samples.size() * 2u);
        REQUIRE(read_tag(bytes, 8) == "WAVE");
        REQUIRE(read_tag(bytes, 12) == "fmt ");
        REQUIRE(read_u32_le(bytes, 16) == 16u);
        REQUIRE(read_u16_le(bytes, 20) == 1u);
        REQUIRE(read_u16_le(bytes, 22) == 2u);
        REQUIRE(read_u32_le(bytes, 24) == 48000u);
        REQUIRE(read_u32_le(bytes, 28) == 48000u * 4u);
        REQUIRE(read_u16_le(bytes, 32) == 4u);
        REQUIRE(read_u16_le(bytes, 34) == 16u);
        REQUIRE(read_tag(bytes, 36) == "data");
        REQUIRE(read_u32_le(bytes, 40) == samples.size() * 2u);

        const std::vector<std::int16_t> expected
            = {0, 0, 32767, -32767, 32767, -32767, 16384, -16384, 16383, -16383, 32767, -32767};
        for (std::size_t i = 0; i < expected.size(); ++i) {
            REQUIRE(read_i16_le(bytes, 44 + i * 2) == expected[i]);
        }

        const symusic::AudioBuffer buf{samples, 2, 48000};
        REQUIRE(buf.to_wav() == bytes);
    }

    SECTION("Mono and empty 0-frame buffers") {
        const std::vector<float> empty_samples;
        const auto bytes = symusic::to_wav(empty_samples, 44100, symusic::AudioChannels::Mono);
        REQUIRE(bytes.size() == 44);
        REQUIRE(read_u32_le(bytes, 4) == 36u);
        REQUIRE(read_u16_le(bytes, 20) == 1u);
        REQUIRE(read_u16_le(bytes, 22) == 1u);
        REQUIRE(read_u32_le(bytes, 24) == 44100u);
        REQUIRE(read_u32_le(bytes, 28) == 88200u);
        REQUIRE(read_u16_le(bytes, 32) == 2u);
        REQUIRE(read_u16_le(bytes, 34) == 16u);
        REQUIRE(read_u32_le(bytes, 40) == 0u);
    }
}

TEST_CASE("WAV Float32 IEEE-754 encoding", "[symusic][audio]") {
    using namespace symusic_test_audio;

    const std::vector<float> samples = {0.0f, -0.0f, 1.5f, -3.25f, 1e-30f, -1e30f};
    const auto               bytes   = symusic::to_wav(
        samples, 44100, symusic::AudioChannels::Stereo, symusic::AudioEncoding::Float32
    );

    REQUIRE(bytes.size() == 58 + samples.size() * 4);
    REQUIRE(read_tag(bytes, 0) == "RIFF");
    REQUIRE(read_u32_le(bytes, 4) == 50u + samples.size() * 4u);
    REQUIRE(read_tag(bytes, 8) == "WAVE");
    REQUIRE(read_tag(bytes, 12) == "fmt ");
    REQUIRE(read_u32_le(bytes, 16) == 18u);
    REQUIRE(read_u16_le(bytes, 20) == 3u);
    REQUIRE(read_u16_le(bytes, 22) == 2u);
    REQUIRE(read_u32_le(bytes, 24) == 44100u);
    REQUIRE(read_u32_le(bytes, 28) == 44100u * 8u);
    REQUIRE(read_u16_le(bytes, 32) == 8u);
    REQUIRE(read_u16_le(bytes, 34) == 32u);
    REQUIRE(read_u16_le(bytes, 36) == 0u);
    REQUIRE(read_tag(bytes, 38) == "fact");
    REQUIRE(read_u32_le(bytes, 42) == 4u);
    REQUIRE(read_u32_le(bytes, 46) == samples.size() / 2u);
    REQUIRE(read_tag(bytes, 50) == "data");
    REQUIRE(read_u32_le(bytes, 54) == samples.size() * 4u);

    for (std::size_t i = 0; i < samples.size(); ++i) {
        const std::uint32_t expected_bits = std::bit_cast<std::uint32_t>(samples[i]);
        const std::uint32_t actual_bits   = read_u32_le(bytes, 58 + i * 4);
        REQUIRE(actual_bits == expected_bits);
        REQUIRE(read_f32_le(bytes, 58 + i * 4) == samples[i]);
    }

    const symusic::AudioBuffer buf{samples, 2, 44100};
    REQUIRE(buf.to_wav(symusic::AudioEncoding::Float32) == bytes);
}

TEST_CASE("WAV input validation errors", "[symusic][audio]") {
    const std::vector<float> valid_stereo = {0.0f, 0.0f};

    SECTION("Invalid channels") {
        symusic::AudioBuffer zero_ch{valid_stereo, 0, 44100};
        REQUIRE_THROWS_AS(zero_ch.to_wav(), std::invalid_argument);

        symusic::AudioBuffer three_ch{{0.0f, 0.0f, 0.0f}, 3, 44100};
        REQUIRE_THROWS_AS(three_ch.to_wav(), std::invalid_argument);

        REQUIRE_THROWS_AS(
            symusic::to_wav(valid_stereo, 44100, static_cast<symusic::AudioChannels>(0)),
            std::invalid_argument
        );
        REQUIRE_THROWS_AS(
            symusic::to_wav(valid_stereo, 44100, static_cast<symusic::AudioChannels>(3)),
            std::invalid_argument
        );
    }

    SECTION("Invalid encoding") {
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                valid_stereo,
                44100,
                symusic::AudioChannels::Stereo,
                static_cast<symusic::AudioEncoding>(99)
            ),
            std::invalid_argument
        );
    }

    SECTION("Non-positive sample rate") {
        REQUIRE_THROWS_AS(
            symusic::to_wav(valid_stereo, 0, symusic::AudioChannels::Stereo), std::invalid_argument
        );
        REQUIRE_THROWS_AS(
            symusic::to_wav(valid_stereo, -44100, symusic::AudioChannels::Stereo),
            std::invalid_argument
        );
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                valid_stereo, std::numeric_limits<int>::min(), symusic::AudioChannels::Stereo
            ),
            std::invalid_argument
        );
    }

    SECTION("Partial stereo frame") {
        const std::vector<float> odd_samples = {0.0f, 0.5f, -0.5f};
        REQUIRE_THROWS_AS(
            symusic::to_wav(odd_samples, 44100, symusic::AudioChannels::Stereo),
            std::invalid_argument
        );
        symusic::AudioBuffer odd_buf{odd_samples, 2, 44100};
        REQUIRE_THROWS_AS(odd_buf.to_wav(), std::invalid_argument);
    }

    SECTION("Non-finite samples rejected in both Pcm16 and Float32") {
        const float qnan = std::numeric_limits<float>::quiet_NaN();
        const float pinf = std::numeric_limits<float>::infinity();
        const float ninf = -std::numeric_limits<float>::infinity();

        for (const float bad : {qnan, pinf, ninf}) {
            const std::vector<float> buf = {0.25f, bad};
            REQUIRE_THROWS_AS(
                symusic::to_wav(
                    buf, 44100, symusic::AudioChannels::Stereo, symusic::AudioEncoding::Pcm16
                ),
                std::invalid_argument
            );
            REQUIRE_THROWS_AS(
                symusic::to_wav(
                    buf, 44100, symusic::AudioChannels::Stereo, symusic::AudioEncoding::Float32
                ),
                std::invalid_argument
            );
        }
    }
}

TEST_CASE("WAV byte-rate and 4 GiB RIFF overflow checks", "[symusic][audio]") {
    const std::vector<float> empty_samples;

    SECTION("Byte-rate UINT32_MAX boundaries") {
        // Stereo Float32: block_align = 8 -> threshold 2^29 = 536870912
        REQUIRE_NOTHROW(
            symusic::to_wav(
                empty_samples,
                536870911,
                symusic::AudioChannels::Stereo,
                symusic::AudioEncoding::Float32
            )
        );
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                empty_samples,
                536870912,
                symusic::AudioChannels::Stereo,
                symusic::AudioEncoding::Float32
            ),
            std::overflow_error
        );

        // Stereo Pcm16: block_align = 4 -> threshold 2^30 = 1073741824
        REQUIRE_NOTHROW(
            symusic::to_wav(
                empty_samples,
                1073741823,
                symusic::AudioChannels::Stereo,
                symusic::AudioEncoding::Pcm16
            )
        );
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                empty_samples,
                1073741824,
                symusic::AudioChannels::Stereo,
                symusic::AudioEncoding::Pcm16
            ),
            std::overflow_error
        );

        // Mono Float32: block_align = 4 -> threshold 2^30 = 1073741824
        REQUIRE_NOTHROW(
            symusic::to_wav(
                empty_samples,
                1073741823,
                symusic::AudioChannels::Mono,
                symusic::AudioEncoding::Float32
            )
        );
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                empty_samples,
                1073741824,
                symusic::AudioChannels::Mono,
                symusic::AudioEncoding::Float32
            ),
            std::overflow_error
        );
    }

    SECTION("RIFF 4 GiB size limit throws before reading sample payload") {
        constexpr auto MAX_RIFF_SIZE = std::numeric_limits<std::uint32_t>::max();
        const float    dummy         = std::numeric_limits<float>::quiet_NaN();
        const auto     pcm16_over    = static_cast<std::size_t>((MAX_RIFF_SIZE - 36u) / 2u + 1u);
        const std::span<const float> pcm16_span(&dummy, pcm16_over);
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                pcm16_span, 44100, symusic::AudioChannels::Mono, symusic::AudioEncoding::Pcm16
            ),
            std::overflow_error
        );

        const auto f32_over = static_cast<std::size_t>(((MAX_RIFF_SIZE - 50u) / 8u + 1u) * 2u);
        const std::span<const float> f32_span(&dummy, f32_over);
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                f32_span, 44100, symusic::AudioChannels::Stereo, symusic::AudioEncoding::Float32
            ),
            std::overflow_error
        );

        // Ensure multiplication itself cannot wrap on huge counts.
        const std::size_t huge_even
            = (std::numeric_limits<std::size_t>::max() / 2u) & ~std::size_t{1u};
        const std::span<const float> huge_span(&dummy, huge_even);
        REQUIRE_THROWS_AS(
            symusic::to_wav(
                huge_span, 44100, symusic::AudioChannels::Stereo, symusic::AudioEncoding::Float32
            ),
            std::overflow_error
        );
    }
}

TEST_CASE("write_wav file output and filesystem_error handling", "[symusic][audio]") {
    using namespace symusic_test_audio;

    TempDirGuard tmp;

    SECTION("Writes exact bytes for both overloads and truncates overwrites") {
        const symusic::AudioBuffer buf{{0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 0.25f}, 2, 48000};
        const auto                 pcm_path = tmp.path / "out_pcm16.wav";
        const auto                 f32_path = tmp.path / "out_float32.wav";

        symusic::write_wav(pcm_path, buf, symusic::AudioEncoding::Pcm16);
        REQUIRE(read_all_bytes(pcm_path) == buf.to_wav(symusic::AudioEncoding::Pcm16));

        symusic::write_wav(
            f32_path,
            buf.samples,
            buf.sample_rate,
            symusic::AudioChannels::Stereo,
            symusic::AudioEncoding::Float32
        );
        REQUIRE(read_all_bytes(f32_path) == buf.to_wav(symusic::AudioEncoding::Float32));

        // Overwrite with smaller WAV and verify truncation leaves no trailing bytes.
        const std::vector<float> shorter = {0.25f};
        symusic::write_wav(
            pcm_path, shorter, 44100, symusic::AudioChannels::Mono, symusic::AudioEncoding::Pcm16
        );
        REQUIRE(
            read_all_bytes(pcm_path)
            == symusic::to_wav(
                shorter, 44100, symusic::AudioChannels::Mono, symusic::AudioEncoding::Pcm16
            )
        );
    }

    SECTION("Directory path throws filesystem_error") {
        const std::vector<float> samples = {0.0f, 0.0f};
        try {
            symusic::write_wav(tmp.path, samples, 44100, symusic::AudioChannels::Stereo);
            FAIL("expected std::filesystem::filesystem_error");
        } catch (const std::filesystem::filesystem_error& e) {
            REQUIRE(e.code() == std::errc::is_a_directory);
        }
    }

    SECTION("Missing parent directory throws filesystem_error") {
        const std::vector<float> samples = {0.0f, 0.0f};
        const auto               missing = tmp.path / "does_not_exist" / "out.wav";
        try {
            symusic::write_wav(missing, samples, 44100, symusic::AudioChannels::Stereo);
            FAIL("expected std::filesystem::filesystem_error");
        } catch (const std::filesystem::filesystem_error& e) {
            REQUIRE(e.code() == std::errc::no_such_file_or_directory);
        }
    }

#ifndef _WIN32
    SECTION("Closed FIFO reader throws broken_pipe") {
        const auto               fifo_path = tmp.path / "out.fifo";
        const std::vector<float> samples(1u << 20u);
        REQUIRE(::mkfifo(fifo_path.c_str(), 0600) == 0);

        auto reader = std::async(std::launch::async, [&fifo_path] {
            int fd;
            do { fd = ::open(fifo_path.c_str(), O_RDONLY); } while (fd < 0 && errno == EINTR);
            return fd < 0 ? -1 : ::close(fd);
        });
        try {
            symusic::write_wav(fifo_path, samples, 44100, symusic::AudioChannels::Mono);
            FAIL("expected std::filesystem::filesystem_error");
        } catch (const std::filesystem::filesystem_error& e) {
            REQUIRE(e.code() == std::errc::broken_pipe);
        }
        REQUIRE(reader.get() == 0);
    }

    SECTION("Read-only file throws filesystem_error") {
        if (::geteuid() != 0) {
            const auto ro_path = tmp.path / "readonly.wav";
            {
                std::ofstream f(ro_path, std::ios::binary);
                REQUIRE(f.is_open());
            }
            std::filesystem::permissions(
                ro_path,
                std::filesystem::perms::owner_read | std::filesystem::perms::group_read
                    | std::filesystem::perms::others_read,
                std::filesystem::perm_options::replace
            );

            const std::vector<float> samples = {0.0f, 0.0f};
            REQUIRE_THROWS_AS(
                symusic::write_wav(ro_path, samples, 44100, symusic::AudioChannels::Stereo),
                std::filesystem::filesystem_error
            );
        }
    }
#endif

    SECTION("Validation failure does not create target file") {
        const auto               target = tmp.path / "should_not_exist.wav";
        const std::vector<float> bad    = {std::numeric_limits<float>::quiet_NaN(), 0.0f};
        REQUIRE_THROWS_AS(
            symusic::write_wav(target, bad, 44100, symusic::AudioChannels::Stereo),
            std::invalid_argument
        );
        REQUIRE(!std::filesystem::exists(target));
    }
}
