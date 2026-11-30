#include <cstdlib>
#include <iostream>
#include <string>

#include "argparse.h"
#include "symusic.h"

using namespace symusic;

int main(int argc, char* argv[]) {
    argparse::ArgumentParser program("dump");
    program.add_argument("midi_path").help("Path to the MIDI file");
    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& err) {
        std::cerr << err.what() << '\n' << program;
        return EXIT_FAILURE;
    }

    const auto filename = program.get<std::string>("midi_path");
    try {
        const auto s1         = Score<Tick>::read_midi(filename);
        const auto midi_bytes = s1.to_midi();
        const auto s2         = Score<Tick>::from_midi(midi_bytes);
        std::cout << "Score1: " << s1.to_string() << '\n';
        std::cout << "Score2: " << s2.to_string() << '\n';
    } catch (const std::exception& err) {
        std::cerr << err.what() << '\n';
        return EXIT_FAILURE;
    }
    return 0;
}
