#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>

#include "argparse.h"
#include "symusic.h"

using namespace symusic;

int main(int argc, char* argv[]) {
    argparse::ArgumentParser program("io_bench");
    program.add_argument("path").help("Path to the MIDI file");
    program.add_argument("-n")
        .default_value(100)
        .help("Number of iterations")
        .action([](const std::string& value) { return std::stoi(value); });

    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& err) {
        std::cerr << err.what() << '\n' << program;
        return EXIT_FAILURE;
    }

    const auto        filename   = program.get<std::string>("path");
    const std::size_t iterations = static_cast<std::size_t>(program.get<int>("-n"));

    const auto  midi_bytes = Score<Tick>::read_midi(filename).to_midi();
    std::size_t total      = 0;
    const auto  t0         = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < iterations; ++i) {
        total += Score<Tick>::from_midi(midi_bytes).note_count();
    }
    const auto   t1 = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    std::cout << "Parsed " << iterations << "x (" << midi_bytes.size() << " bytes, " << total
              << " total notes) in " << ms << " ms\n";
    return 0;
}
