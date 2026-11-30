#include <array>
#include <cstdlib>
#include <iostream>
#include <span>
#include <string>

#include "argparse.h"
#include "symusic.h"

using namespace symusic;

int main(const int argc, const char* argv[]) {
    argparse::ArgumentParser program("adjust_time");
    program.add_argument("midi_path").help("Path to the MIDI file");
    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& err) {
        std::cerr << err.what() << '\n' << program;
        return EXIT_FAILURE;
    }

    const auto midi_path = program.get<std::string>("midi_path");
    const auto score     = Score<Tick>::read_midi(midi_path);
    const auto end_tick  = score.end();
    if (end_tick <= 1) {
        std::cout << score.summary() << '\n';
        return 0;
    }

    const std::array<i32, 3> original = {0, end_tick / 2, end_tick};
    const std::array<i32, 3> target   = {0, end_tick, end_tick + end_tick / 2};
    const auto               warped   = score.adjust_time(std::span(original), std::span(target));
    std::cout << "Before: " << score.summary() << '\n';
    std::cout << "After:  " << warped.summary() << '\n';
    return 0;
}
