#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>

#include "argparse.h"
#include "symusic.h"

using namespace symusic;

int main(const int argc, const char* argv[]) {
    argparse::ArgumentParser program("note_count");
    program.add_argument("midi_path").help("Path to the MIDI file");
    program.add_argument("-n")
        .default_value(100)
        .help("Number of iterations, for profiling")
        .action([](const std::string& value) { return std::stoi(value); });

    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& err) {
        std::cerr << err.what() << '\n' << program;
        return EXIT_FAILURE;
    }

    const auto        filename = program.get<std::string>("midi_path");
    const std::size_t n        = static_cast<std::size_t>(program.get<int>("-n"));
    std::cout << "Filename: " << filename << '\n';
    std::cout << "Number of iterations: " << n << '\n';

    const auto midi_bytes = Score<Tick>::read_midi(filename).to_midi();
    for (std::size_t i = 0; i < n; ++i) {
        const auto s = Score<Tick>::from_midi(midi_bytes);
        std::cout << "Score notes: " << s.note_count() << '\n';
    }
    return 0;
}
