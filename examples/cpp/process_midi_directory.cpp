#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>

#include "symusic/score.h"

int main() {
    namespace fs = std::filesystem;
    for (const auto& entry : fs::recursive_directory_iterator(
             fs::current_path(), fs::directory_options::skip_permission_denied
         )) {
        if (!entry.is_regular_file()) { continue; }
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (ext != ".mid" && ext != ".midi") { continue; }
        try {
            const auto score = symusic::Score<symusic::Tick>::read_midi(
                entry.path(), {.overflow = symusic::ByteOverflow::Clamp}
            );
            std::cout << entry.path() << ": " << score.note_count() << " notes\n";
        } catch (const std::exception& error) {
            std::cerr << entry.path() << ": " << error.what() << '\n';
        }
    }
}
