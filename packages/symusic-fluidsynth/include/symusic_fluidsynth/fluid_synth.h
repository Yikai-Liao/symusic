#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <symusic/arrow.h>
#include <symusic/mtype.h>
#include <symusic/score.h>

namespace symusic::fluidsynth {

/// Output channel configuration for offline synthesis.
enum class AudioChannels : std::uint8_t {
    Mono   = 1,
    Stereo = 2,
};

/// FluidSynth 2.6+ sample interpolation methods (matching FLUID_INTERP_*).
enum class Interpolation : std::uint8_t {
    None        = 0,
    Linear      = 1,
    FourthOrder = 4,
    Mid         = 5,
    High        = 6,
    Highest     = 7,
};

/// Rendered audio as 32-bit float samples, interleaved by frame.
/// Stereo buffers store left then right per frame; mono buffers store one sample per frame.
struct AudioBuffer {
    std::vector<float> samples;
    std::size_t        channels    = 0;
    int                sample_rate = 0;

    [[nodiscard]] std::size_t sample_frames() const noexcept {
        return channels == 0 ? 0 : samples.size() / channels;
    }
};

/// Per-render options shared across symusic synthesizer backends.
/// When sample_frames is set, output has that exact length and tail_seconds is ignored.
/// Otherwise the backend renders tail_seconds (finite, >= 0) after the last scheduled event.
struct RenderOptions {
    AudioChannels              channels      = AudioChannels::Stereo;
    std::optional<std::size_t> sample_frames = std::nullopt;
    double                     tail_seconds  = 1.0;
};

/// FluidSynth synthesizer configuration validated on construction.
/// sample_rate is in 8000..96000 Hz; gain is finite in 0.0..10.0; polyphony is in 1..65535;
/// cpu_cores is in 1..256. library_path, when provided, must be an absolute path to libfluidsynth.
struct FluidSynthSettings {
    int                                  sample_rate   = 44100;
    double                               gain          = 0.2;
    int                                  polyphony     = 256;
    Interpolation                        interpolation = Interpolation::FourthOrder;
    int                                  cpu_cores     = 1;
    bool                                 reverb        = false;
    bool                                 chorus        = false;
    std::optional<std::filesystem::path> library_path  = std::nullopt;
};

/**
 * Offline FluidSynth 2.6+ renderer consuming ``symusic::Score`` values or Apache Arrow C Data
 * Interface 1-row ``Score`` batches.
 *
 * Every render starts from fresh synthesizer state, so concurrent renders on one instance are
 * safe while nothing mutates the input score or Arrow buffers.
 *
 * Throws
 * ------
 * std::invalid_argument
 *     For invalid settings/options/score data, malformed Arrow ``Score`` batches, or missing
 *     melodic ``(0, 0)`` preset fallback.
 * std::overflow_error
 *     When audio length overflows buffer limits.
 * std::filesystem::filesystem_error
 *     For missing, unreadable, or non-regular SoundFont files.
 * std::runtime_error
 *     When ``libfluidsynth`` cannot be loaded, lacks symbols, or reports an error.
 */
class FluidSynth {
public:
    explicit FluidSynth(
        const std::filesystem::path& soundfont, const FluidSynthSettings& settings = {}
    );

    [[nodiscard]] int                          sample_rate() const noexcept;
    [[nodiscard]] const FluidSynthSettings&    settings() const noexcept;
    [[nodiscard]] const std::filesystem::path& soundfont() const noexcept;

    [[nodiscard]] AudioBuffer render(
        const symusic::Score<symusic::Tick>& score, const RenderOptions& options = {}
    ) const;
    [[nodiscard]] AudioBuffer render(
        const symusic::Score<symusic::Quarter>& score, const RenderOptions& options = {}
    ) const;
    [[nodiscard]] AudioBuffer render(
        const symusic::Score<symusic::Second>& score, const RenderOptions& options = {}
    ) const;
    [[nodiscard]] AudioBuffer render(
        const ArrowSchema& schema, const ArrowArray& array, const RenderOptions& options = {}
    ) const;

private:
    struct Backend;

    std::shared_ptr<const Backend> backend_;
    std::filesystem::path          soundfont_;
    FluidSynthSettings             settings_;
};

}   // namespace symusic::fluidsynth
