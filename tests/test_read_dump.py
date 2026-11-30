from operator import attrgetter
from pathlib import Path

import numpy as np
import pytest
from symusic import ControlChange, Note, Score, Track

from tests.utils import MIDI_PATHS_ALL


def _normalize_for_midi_roundtrip(score: Score) -> Score:
    """Match 0.7 MIDI export semantics: drop silent notes, empty texts, empty tracks."""
    norm = score.copy()
    norm.markers = norm.markers.filtered(lambda m: bool(m.text))
    for track in norm.tracks:
        track.notes = track.notes.filtered(lambda n: not n.is_silent())
        track.lyrics = track.lyrics.filtered(lambda ly: bool(ly.text))
    norm.tracks = norm.tracks.filtered(
        lambda t: bool(t.notes or t.controls or t.pitch_bends or t.lyrics)
    )
    return norm


@pytest.mark.parametrize("midi_path", MIDI_PATHS_ALL, ids=attrgetter("name"))
def test_load_dump(midi_path: Path, tmp_path: Path):
    """Test that a MIDI loaded and saved unchanged round-trips identically."""
    midi1 = Score.read_midi(midi_path)
    dump_path = tmp_path / midi_path.name
    midi1.write_midi(dump_path)
    midi2 = Score.read_midi(dump_path)

    midi1 = _normalize_for_midi_roundtrip(midi1)

    midi1.tempos.sort(key=lambda x: (x.time, x.qpm))
    midi2.tempos.sort(key=lambda x: (x.time, x.qpm))
    midi1.markers.sort(key=lambda x: (x.time, x.text))
    midi2.markers.sort(key=lambda x: (x.time, x.text))
    for track1, track2 in zip(midi1.tracks, midi2.tracks, strict=True):
        times = track1.notes.to_numpy()["time"]
        assert bool(np.all(np.diff(times) >= 0))
        track1.notes.sort(key=lambda x: (x.time, x.pitch, x.end, x.velocity))
        track2.notes.sort(key=lambda x: (x.time, x.pitch, x.end, x.velocity))
        track1.controls.sort(key=lambda x: (x.time, x.number, x.value))
        track2.controls.sort(key=lambda x: (x.time, x.number, x.value))
        track1.pitch_bends.sort(key=lambda x: (x.time, x.value))
        track2.pitch_bends.sort(key=lambda x: (x.time, x.value))
        track1.lyrics.sort(key=lambda x: (x.time, x.text))
        track2.lyrics.sort(key=lambda x: (x.time, x.text))

    assert midi1 == midi2
    for track1, track2 in zip(midi1.tracks, midi2.tracks, strict=True):
        assert track1.pedals() == track2.pedals()


def test_same_tick_sustain_order_and_silent_track_roundtrip():
    score = Score(
        tracks=[
            Track(
                notes=[Note(0, 2, 60)],
                controls=[
                    ControlChange(1, 64, 127),
                    ControlChange(1, 64, 0),
                ],
            ),
            Track(name="silent", program=1, notes=[Note(0, 2, 61, 0)]),
        ]
    )
    [track] = Score.from_midi(score.to_midi()).tracks
    assert [(cc.time, cc.value) for cc in track.controls] == [(1, 127), (1, 0)]
    assert [(pedal.time, pedal.duration) for pedal in track.pedals()] == [(1, 0)]
