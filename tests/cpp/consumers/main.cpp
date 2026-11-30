#include <string>
#include <utility>

#ifdef SYMUSIC_CONSUMER_HOST_FMT
#include <fmt/core.h>
#endif

#include <symusic.h>

int main() {
    symusic::Score<symusic::Tick> score(480);
    symusic::Track<symusic::Tick> track("Piano", 0, false);
    track.notes.emplace_back(120, 240, 60, 90);
    score.tracks.push_back(std::move(track));

    // Exercises private {fmt} compilation inside libsymusic.a.
    const std::string repr = score.to_string();
    if (repr.empty() || score.end() != 360) { return 1; }

#ifdef SYMUSIC_CONSUMER_HOST_FMT
    const std::string host_msg = fmt::format("host-fmt: {}", repr);
    if (host_msg.find("host-fmt: ") != 0) { return 2; }
#endif

    // Exercises private minimidi v0.10 compilation inside libsymusic.a.
    const auto midi_bytes = score.to_midi();
    const auto reloaded   = symusic::Score<symusic::Tick>::from_midi(midi_bytes);
    if (reloaded.note_count() != 1 || reloaded.tpq() != 480) { return 3; }

    return 0;
}
