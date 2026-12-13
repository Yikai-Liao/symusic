"""Smoke-test an installed symusic wheel without requiring NumPy.

Used on platforms without pre-built NumPy wheels (such as musllinux riscv64
and CPython 3.15 manylinux riscv64) to verify extension loading, stable-ABI
compatibility, MIDI round-tripping, Arrow C Stream export/import, pickle, and
bundled skill metadata.
"""

from __future__ import annotations

import pickle
import sys

import symusic
from symusic import Note, Quarter, Score, Second, Track


def main() -> int:
    assert symusic.__version__, "empty __version__"

    score = Score(tpq=480)
    track = Track(name="piano", program=0, is_drum=False)
    track.notes.append(Note(time=0, duration=480, pitch=60, velocity=100))
    track.notes.append(Note(time=480, duration=240, pitch=64, velocity=90))
    score.tracks.append(track)

    # MIDI bytes round-trip
    midi_bytes = score.to_midi()
    restored = Score.from_midi(midi_bytes)
    assert len(restored.tracks) == 1
    assert len(restored.tracks[0].notes) == 2
    assert restored.tracks[0].notes[0].pitch == 60

    # Time conversions and transforms
    q_score = restored.to(Quarter)
    s_score = restored.to(Second)
    assert len(q_score.tracks[0].notes) == 2
    assert len(s_score.tracks[0].notes) == 2
    clipped = restored.clip(0, 480)
    assert len(clipped.tracks[0].notes) == 1

    # Zero-copy Arrow C Stream round-trip (no pyarrow required)
    arrow_restored = Score.from_arrow(restored)
    assert len(arrow_restored.tracks) == 1
    assert len(arrow_restored.tracks[0].notes) == 2

    # Pickle round-trip
    unpickled = pickle.loads(pickle.dumps(restored))
    assert len(unpickled.tracks[0].notes) == 2

    # Bundled skill directory
    skill_dir = symusic.skill.path()
    assert (skill_dir / "SKILL.md").is_file()

    print(
        f"smoke ok: symusic {symusic.__version__} on "
        f"Python {sys.version.split()[0]}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
