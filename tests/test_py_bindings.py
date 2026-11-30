"""Test Python bindings for the C++ library and runtime API discovery."""

from __future__ import annotations

import inspect
import re
import tempfile
from pathlib import Path

import numpy as np
import pytest
import symusic
from symusic import (
    ControlChange,
    EventList,
    KeySignature,
    Note,
    Pedal,
    PitchBend,
    Quarter,
    Score,
    Second,
    Tempo,
    TextEvent,
    Tick,
    TimeSignature,
    Track,
)


def test_note_creation():
    note = Note(100, 200, 60, 80)

    assert note.time == 100
    assert note.duration == 200
    assert note.pitch == 60
    assert note.velocity == 80
    assert note.end == 300

    # Default velocity is 64 (MIDI 1.0 0x40)
    assert Note(100, 200, 60).velocity == 64

    assert not note.is_silent()
    assert Note(100, 0, 60, 80).is_silent()
    assert Note(100, 200, 60, 0).is_silent()

    # CQS mutators mutate in place and return None
    assert note.shift_time(50) is None
    assert note.shift_pitch(12) is None
    assert note.shift_velocity(10) is None
    assert note.time == 150
    assert note.pitch == 72
    assert note.velocity == 90


def test_track_creation():
    track = Track("Piano", 0, False)

    assert track.name == "Piano"
    assert track.program == 0
    assert track.is_drum is False
    assert len(track.notes) == 0
    assert track.is_empty()

    track.notes.append(Note(100, 200, 60, 80))
    track.notes.append(Note(300, 200, 64, 80))
    assert len(track.notes) == 2

    assert track.start() == 100
    assert track.end() == 500
    assert not track.is_empty()

    # clip returns a new track; shift_* mutates in place
    clipped = track.clip(200, 400)
    assert len(clipped.notes) == 1
    assert clipped.notes[0].time == 300
    assert len(track.notes) == 2

    copy_track = track.copy()
    assert copy_track.shift_time(50) is None
    assert copy_track.shift_pitch(12) is None
    assert copy_track.notes[0].time == 150
    assert copy_track.notes[0].pitch == 72
    assert track.notes[0].time == 100
    assert track.notes[0].pitch == 60


def test_score_creation():
    score = Score(tpq=480)

    assert score.tpq == 480
    assert len(score.tracks) == 0
    assert score.is_empty()

    track = Track("Piano", 0, False)
    track.notes.append(Note(480, 240, 60, 80))
    track.notes.append(Note(720, 240, 64, 80))
    score.tracks.append(track)

    score.tempos.append(Tempo(0, 120))
    score.time_signatures.append(TimeSignature(0, 4, 4))

    assert score.start() == 0
    assert score.end() == 960
    assert score.note_count() == 2
    assert len(score.tracks) == 1
    assert not score.is_empty()

    clipped = score.clip(600, 800)
    assert clipped.note_count() == 1
    assert score.tracks[0].notes[0].time == 480

    shifted = score.copy()
    assert shifted.shift_time(100) is None
    assert shifted.tracks[0].notes[0].time == 580
    assert score.tracks[0].notes[0].time == 480


def test_event_types():
    tempo = Tempo(0, 120)
    assert abs(tempo.qpm - 120.0) < 0.001
    tempo2 = Tempo(100, mspq=500000)
    assert tempo2.time == 100
    assert tempo2.qpm == 120.0
    assert tempo2.mspq == 500000

    ts = TimeSignature(200, 3, 4)
    assert ts.time == 200
    assert ts.numerator == 3
    assert ts.denominator == 4

    ks = KeySignature(300, 2, minor=False)  # D major
    assert ks.time == 300
    assert ks.fifths == 2
    assert ks.minor is False
    assert ks.tonic == 2

    cc = ControlChange(50, 7, 100)
    assert cc.time == 50
    assert cc.number == 7
    assert cc.value == 100

    pb = PitchBend(400, 0)
    assert pb.time == 400
    assert pb.value == 0

    pedal = Pedal(100, 200)
    assert pedal.time == 100
    assert pedal.duration == 200
    assert pedal.end == 300

    text = TextEvent(500, "Test Text")
    assert text.time == 500
    assert text.text == "Test Text"


def test_file_io():
    score = Score(tpq=480)
    track = Track("Piano", 0, False)
    track.notes.append(Note(480, 240, 60, 80))
    track.notes.append(Note(720, 240, 64, 80))
    track.notes.append(Note(960, 240, 67, 80))
    score.tracks.append(track)

    score.tempos.append(Tempo(0, 120))
    score.time_signatures.append(TimeSignature(0, 4, 4))

    with tempfile.TemporaryDirectory() as temp_dir:
        midi_path = Path(temp_dir) / "test.mid"
        score.write_midi(midi_path)

        read_score = Score.read_midi(midi_path)

        assert read_score.tpq == 480
        assert len(read_score.tracks) == 1
        assert len(read_score.tracks[0].notes) == 3
        assert len(read_score.tempos) == 1
        assert abs(read_score.tempos[0].qpm - 120.0) < 0.001
        assert len(read_score.time_signatures) == 1
        assert read_score.time_signatures[0].numerator == 4
        assert read_score.time_signatures[0].denominator == 4


def test_equality_comparison():
    note1 = Note(100, 200, 60, 80)
    note2 = Note(100, 200, 60, 80)
    note3 = Note(100, 200, 61, 80)
    assert note1 == note2
    assert note1 != note3

    track1 = Track("Piano", 0, False)
    track1.notes.append(Note(100, 200, 60, 80))
    track2 = Track("Piano", 0, False)
    track2.notes.append(Note(100, 200, 60, 80))
    track3 = Track("Piano", 0, False)
    track3.notes.append(Note(100, 200, 61, 80))
    assert track1 == track2
    assert track1 != track3

    score1 = Score(tpq=480, tracks=[track1])
    score2 = Score(tpq=480, tracks=[track2])
    score3 = Score(tpq=480, tracks=[track3])
    assert score1 == score2
    assert score1 != score3


def test_numpy_integration():
    track = Track("Piano", 0, False)
    for i in range(8):
        track.notes.append(Note(i * 480, 240, 60 + i, 80))

    pianoroll = track.pianoroll(modes=["frame"], encode_velocity=True)

    assert isinstance(pianoroll, np.ndarray)
    assert pianoroll.shape[0] == 1
    assert pianoroll.shape[1] == 128
    assert pianoroll.shape[2] >= 3600

    for i in range(8):
        pitch = 60 + i
        time = i * 480 + 120
        assert pianoroll[0, pitch, time] == 80


@pytest.mark.parametrize("ttype", [Tick, Quarter, Second])
def test_list_strict_equality_against_python_list(ttype):
    note = Note(0, 1, 60, 100, ttype=ttype)
    track = Track("a", 0, False, notes=[note], ttype=ttype)

    # EventList / TrackList never equate to plain Python lists in 0.7
    assert track.notes != [note]
    assert list(track.notes) == [note]
    assert track.notes == EventList(Note, [note], ttype=ttype)

    tracks = Score(tpq=480, ttype=ttype).tracks
    tracks.append(track)
    assert tracks != [track]
    assert tracks != []
    assert list(tracks) == [track]


def _sample_score() -> Score[Tick]:
    score = Score(tpq=480)
    score.tempos.append(Tempo(0, 120.0))
    track = Track(name="t", program=0, is_drum=False)
    track.notes.append(Note(0, 10, 60, 100))
    track.notes.append(Note(480, 960, 64, 100))
    score.tracks.append(track)
    return score


def test_score_copy_is_independent():
    original = _sample_score()
    copied = original.copy()
    assert copied == original
    assert copied is not original
    copied.tracks[0].notes[0].pitch = 1
    assert original.tracks[0].notes[0].pitch == 60


@pytest.mark.parametrize(
    ("ttype", "min_duration"), [(Tick, 100), (Quarter, 2.0), (Second, 0.5)]
)
def test_score_to_applies_min_duration(ttype, min_duration):
    original = _sample_score()
    expected = original.to(ttype, min_duration=min_duration)
    assert expected != original.to(ttype)
    assert expected.ttype is ttype
    assert expected.tracks[0].notes[0].duration == pytest.approx(min_duration)


def test_public_callable_docstrings_have_signatures_and_no_cpp_types():
    """Every public callable in symusic.__all__ exposes clean signatures and no C++ types."""
    cpp_leak = re.compile(
        r"(symusic::|std::|pyvec::|shared_ptr|UnitValue|EventListValue|ScoreValue|TrackValue)"
    )
    skip_types = (BaseException,)
    for symbol_name in symusic.__all__:
        obj = getattr(symusic, symbol_name)
        if isinstance(obj, type):
            if issubclass(obj, skip_types):
                continue
            doc = obj.__doc__ or ""
            assert not cpp_leak.search(doc), f"C++ leak in {symbol_name}.__doc__: {doc}"
            for member_name in dir(obj):
                if member_name.startswith("_"):
                    continue
                attr = getattr(obj, member_name)
                if not callable(attr):
                    continue
                adoc = getattr(attr, "__doc__", None) or ""
                assert not cpp_leak.search(adoc), (
                    f"C++ leak in {symbol_name}.{member_name}: {adoc}"
                )
                # Either inspect.signature succeeds (Python callable) or nanobind's
                # first docstring line carries the signature `name(...)`.
                try:
                    inspect.signature(attr)
                except (TypeError, ValueError):
                    first_line = next(
                        (line.strip() for line in adoc.splitlines() if line.strip()),
                        "",
                    )
                    assert first_line.startswith(f"{member_name}("), (
                        f"Missing signature on {symbol_name}.{member_name}: {first_line!r}"
                    )
        elif callable(obj):
            doc = getattr(obj, "__doc__", None) or ""
            assert not cpp_leak.search(doc), f"C++ leak in {symbol_name}.__doc__: {doc}"
            try:
                inspect.signature(obj)
            except (TypeError, ValueError):
                first_line = next(
                    (line.strip() for line in doc.splitlines() if line.strip()),
                    "",
                )
                assert first_line.startswith(f"{symbol_name}("), (
                    f"Missing signature on {symbol_name}: {first_line!r}"
                )
