#include <cassert>
#include <string>
#include <utility>

#ifdef SYMUSIC_CONSUMER_HOST_FMT
#include <fmt/core.h>
#endif

#include <symusic.h>
#include <symusic/c_score.h>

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

    // Exercises C99 ABI v1 C++20 bridge and pure-MIT WAV encoder.
    auto       snapshot = symusic::to_c_score(score);
    const auto restored = symusic::score_from_c_score<symusic::Tick>(std::move(snapshot));
    if (restored != score) { return 4; }

    const symusic::AudioBuffer audio{{0.0f, 0.5f, -0.5f, 1.0f}, 2, 44100};
    const auto                 wav = audio.to_wav();
    if (wav.size() != 44 + 4 * 2) { return 5; }

    return 0;
}
