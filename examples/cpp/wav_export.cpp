#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <string>

#include "argparse.h"
#include "symusic.h"
#include "symusic/c_score.h"

using namespace symusic;

int main(const int argc, const char* argv[]) {
    argparse::ArgumentParser program("wav_export");
    program.add_argument("-o", "--output")
        .default_value(std::string{"./tone.wav"})
        .help("Output WAV file path");
    program.add_argument("-r", "--sample-rate")
        .default_value(44100)
        .action([](const std::string& value) { return std::stoi(value); })
        .help("Sample rate in Hz");

    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& err) {
        std::cerr << err.what() << '\n' << program;
        return EXIT_FAILURE;
    }

    const auto output_path = program.get<std::string>("--output");
    const int  sample_rate = program.get<int>("--sample-rate");

    // Demonstrate creating a Score, exporting a frozen v1 C99 snapshot, and writing a WAV file.
    Score<Tick> score(480);
    Track<Tick> track("Sine", 0, false);
    track.notes.emplace_back(0, 480, 69, 100);   // A4 (440 Hz)
    score.tracks.push_back(std::move(track));

    const auto snapshot = to_c_score(score);
    std::cout << "Snapshot ABI v" << snapshot.get()->abi_version
              << ", tracks=" << snapshot.get()->track_count << '\n';

    const std::size_t frames = static_cast<std::size_t>(sample_rate) / 2;
    AudioBuffer       audio;
    audio.channels    = 2;
    audio.sample_rate = sample_rate;
    audio.samples.resize(frames * audio.channels);
    for (std::size_t i = 0; i < frames; ++i) {
        const double t    = static_cast<double>(i) / static_cast<double>(sample_rate);
        const float value = static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 440.0 * t));
        audio.samples[i * 2]     = value;
        audio.samples[i * 2 + 1] = value;
    }

    write_wav(output_path, audio, AudioEncoding::Pcm16);
    std::cout << "Wrote " << output_path << " (" << audio.sample_frames() << " frames)\n";
    return 0;
}
