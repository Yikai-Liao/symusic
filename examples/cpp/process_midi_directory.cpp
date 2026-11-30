#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "symusic/score.h"

namespace fs = std::filesystem;

namespace {

void print_progress(
    const std::size_t current, const std::size_t total, const std::string& current_file_name
) {
    if (total == 0) { return; }
    float     percentage = 100.0f * static_cast<float>(current) / static_cast<float>(total);
    const int bar_width  = 40;
    int       pos        = std::min(static_cast<int>(bar_width * percentage / 100.0f), bar_width);
    if (current == total) {
        pos        = bar_width;
        percentage = 100.0f;
    }

    std::cout << "\r[";
    for (int i = 0; i < bar_width; ++i) {
        if (i < pos) {
            std::cout << '=';
        } else if (i == pos && current != total) {
            std::cout << '>';
        } else {
            std::cout << ' ';
        }
    }
    std::cout << "] " << std::fixed << std::setprecision(1) << percentage << "% (" << current << '/'
              << total << ") ";

    constexpr std::size_t kMaxFilenameLen  = 25;
    std::string           display_filename = current_file_name;
    if (current_file_name.length() > kMaxFilenameLen) {
        display_filename
            = "..." + current_file_name.substr(current_file_name.length() - (kMaxFilenameLen - 3));
    }
    std::cout << std::left << std::setw(static_cast<int>(kMaxFilenameLen + 5))
              << ("Processing: " + display_filename) << std::flush;
}

void print_usage(const char* prog_name) {
    std::cerr << "Usage: " << prog_name << " <input_directory> [-o <output_csv_file>]\n"
              << "  <input_directory> : Directory to scan for MIDI files (required).\n"
              << "  -o, --output      : Output CSV file path (default: ./midi_note_counts.csv).\n";
}

}   // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    const std::string input_dir_path  = argv[1];
    std::string       output_csv_path = "midi_note_counts.csv";

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            output_csv_path = argv[++i];
        } else {
            std::cerr << "Error: Invalid option " << arg << '\n';
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!fs::exists(input_dir_path) || !fs::is_directory(input_dir_path)) {
        std::cerr << "Error: Input directory '" << input_dir_path << "' does not exist.\n";
        return 1;
    }

    const fs::path        root_dir(input_dir_path);
    std::vector<fs::path> midi_files;
    try {
        for (const auto& entry : fs::recursive_directory_iterator(
                 root_dir, fs::directory_options::skip_permission_denied
             )) {
            if (!entry.is_regular_file()) { continue; }
            std::string ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            if (ext == ".mid" || ext == ".midi") { midi_files.push_back(entry.path()); }
        }
    } catch (const fs::filesystem_error& e) {
        std::cerr << "Filesystem error while scanning directory: " << e.what() << '\n';
        return 1;
    }

    if (midi_files.empty()) {
        std::cout << "No MIDI files found.\n";
        return 0;
    }

    std::ofstream csv_file(output_csv_path);
    if (!csv_file.is_open()) {
        std::cerr << "Error: Could not open output CSV file: " << output_csv_path << '\n';
        return 1;
    }
    csv_file << "AbsolutePath,RelativePath,FileName,NoteCount\n";

    std::size_t processed_count = 0;
    for (const auto& midi_path : midi_files) {
        ++processed_count;
        std::string       abs_str  = fs::absolute(midi_path).string();
        const std::string name_str = midi_path.filename().string();
        std::string       rel_str  = name_str;
        try {
            const fs::path rel = fs::relative(midi_path, root_dir);
            if (!rel.empty()) { rel_str = rel.string(); }
        } catch (const fs::filesystem_error&) {}
        std::replace(abs_str.begin(), abs_str.end(), '\\', '/');
        std::replace(rel_str.begin(), rel_str.end(), '\\', '/');

        print_progress(processed_count, midi_files.size(), name_str);

        try {
            const auto score = symusic::Score<symusic::Tick>::read_midi(
                midi_path, {.overflow = symusic::ByteOverflow::Clamp}
            );
            csv_file << '"' << abs_str << "\",\"" << rel_str << "\",\"" << name_str << "\","
                     << score.note_count() << '\n';
        } catch (const std::exception& e) {
            std::cout << '\n';
            std::cerr << "Error processing file " << abs_str << ": " << e.what() << '\n';
            csv_file << '"' << abs_str << "\",\"" << rel_str << "\",\"" << name_str << "\",ERROR\n";
        }
    }

    std::cout << "\nProcessing complete. " << processed_count << " files processed.\n";
    return 0;
}
