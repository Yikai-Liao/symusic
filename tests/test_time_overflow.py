"""Tick arithmetic and float-to-tick conversion at the edges of the int32 range."""

from __future__ import annotations

import math

import pytest
from symusic import Note, Pedal, Quarter, Score, Second, Tempo, Tick, Track

from tests.test_malformed_midi import build_single_track_midi

INT_MAX = 2**31 - 1
INT_MIN = -(2**31)


def tick_score(*notes: Note) -> Score[Tick]:
    score = Score(tpq=480)
    score.tracks.append(Track(notes=list(notes), ttype=Tick))
    return score


def test_end_overflow():
    assert Note(INT_MAX - 5, 5, 60, 80, ttype=Tick).end == INT_MAX
    with pytest.raises(OverflowError):
        _ = Note(INT_MAX - 5, 6, 60, 80, ttype=Tick).end
    with pytest.raises(OverflowError):
        _ = Pedal(INT_MAX, 1, ttype=Tick).end


@pytest.mark.parametrize("ttype", [Quarter, Second])
def test_end_float_units_overflow_raises(ttype):
    with pytest.raises(OverflowError):
        _ = Note(3.0e38, 3.0e38, 60, 80, ttype=ttype).end


def test_end_is_read_only():
    note = Note(INT_MIN, 1, 60, 80, ttype=Tick)
    with pytest.raises(AttributeError):
        note.end = INT_MAX  # type: ignore[misc]
    assert note.duration == 1


@pytest.mark.parametrize("make", [Note, Pedal])
def test_shift_time_overflow(make):
    args = (INT_MAX, 1, 60, 80) if make is Note else (INT_MAX, 1)
    event = make(*args, ttype=Tick)
    with pytest.raises(OverflowError):
        event.shift_time(1)
    assert event.time == INT_MAX
    assert event.shift_time(-1) is None
    assert event.time == INT_MAX - 1


def test_shift_time_event_is_applied():
    note = Note(10, 5, 60, 80, ttype=Tick)
    assert note.shift_time(5) is None
    assert note.time == 15


def test_track_score_overflow():
    note = Note(INT_MAX, 1, 60, 80, ttype=Tick)
    score = tick_score(note)
    with pytest.raises(OverflowError):
        score.tracks[0].end()
    with pytest.raises(OverflowError):
        score.end()
    with pytest.raises(OverflowError):
        score.shift_time(1)
    with pytest.raises(OverflowError):
        score.to(Second)
    with pytest.raises(OverflowError):
        score.to_midi()


def test_clip_extreme():
    track = Track(
        notes=[
            Note(INT_MAX - 10, 100, 60, 80, ttype=Tick),
            Note(0, 10, 60, 80, ttype=Tick),
        ],
        ttype=Tick,
    )
    clipped = track.clip(0, INT_MAX, tail="drop")
    assert [n.time for n in clipped.notes] == [0]

    cut = track.clip(0, INT_MAX, head="keep", tail="cut")
    assert sorted((n.time, n.duration) for n in cut.notes) == [
        (0, 10),
        (INT_MAX - 10, 10),
    ]


def test_adjust_time_anchors_at_tick_limits():
    track = Track(notes=[Note(0, 0, 60), Note(1, 0, 62)], ttype=Tick)
    adjusted = track.adjust_time([0, 1], [INT_MIN, INT_MAX])
    assert [(note.time, note.duration) for note in adjusted.notes] == [
        (INT_MIN, 0),
        (INT_MAX, 0),
    ]


def _spacer() -> bytes:
    # Maximal 28-bit delta (0x0FFFFFFF) followed by an empty text meta event.
    return bytes([0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0x01, 0x00])


def test_midi_event_time_overflow():
    # Nine maximal deltas pass INT32_MAX.
    body = _spacer() * 9 + bytes([0x00, 0xFF, 0x2F, 0x00])
    with pytest.raises(OverflowError):
        Score.from_midi(build_single_track_midi(body))


@pytest.mark.parametrize("deltas", [7, 9])
def test_midi_duration_range(deltas: int):
    body = (
        bytes.fromhex("00 90 3c 40")
        + _spacer() * deltas
        + bytes.fromhex("00 80 3c 40 00 ff 2f 00")
    )
    midi = build_single_track_midi(body)
    if deltas == 9:
        with pytest.raises(OverflowError):
            Score.from_midi(midi)
    else:
        [note] = Score.from_midi(midi).tracks[0].notes
        assert note.duration == deltas * 0x0FFFFFFF


@pytest.mark.parametrize("event", [Note, Pedal])
@pytest.mark.parametrize("ttype", [Tick, Quarter, Second])
def test_negative_duration_rejected(event, ttype):
    args = (60,) if event is Note else ()
    with pytest.raises(ValueError, match="duration"):
        event(0, -1, *args, ttype=ttype)
    obj = event(0, 1, *args, ttype=ttype)
    with pytest.raises(ValueError, match="duration"):
        obj.duration = -1
    assert obj.duration == 1


def test_second_conversion_at_range_edges():
    score = tick_score(
        Note(INT_MAX, 0, 60, 80, ttype=Tick), Note(-480, 480, 60, 80, ttype=Tick)
    )
    score.tempos.append(Tempo(0, mspq=500000))
    notes = score.to(Second).tracks[0].notes
    assert notes[1].time == pytest.approx(-0.5)
    assert notes[1].duration == pytest.approx(0.5)
    assert notes[0].duration == 0


@pytest.mark.parametrize("ttype", [Quarter, Second])
@pytest.mark.parametrize("bad", [1.0e10, -1.0e10])
def test_to_tick_out_of_range(ttype, bad: float):
    score = Score(tpq=480, ttype=ttype)
    score.tracks.append(Track(notes=[Note(bad, 1.0, 60, 80, ttype=ttype)], ttype=ttype))
    with pytest.raises(OverflowError):
        score.to(Tick)


@pytest.mark.parametrize("ttype", [Quarter, Second])
@pytest.mark.parametrize("bad", [math.nan, math.inf, -math.inf])
def test_float_note_rejects_non_finite(ttype, bad: float):
    with pytest.raises(ValueError, match=r"finite|NaN"):
        Note(bad, 1.0, 60, 80, ttype=ttype)


def test_tempo_zero_mspq_rejected():
    with pytest.raises(ValueError, match="mspq"):
        Tempo(0.0, mspq=0, ttype=Second)


@pytest.mark.parametrize("qpm", [0, -1, -math.inf, math.inf, math.nan, 1e300, 1e9])
def test_tempo_qpm_invalid(qpm: float):
    with pytest.raises(ValueError, match="qpm"):
        Tempo(0, qpm)
    tempo = Tempo(0, 120)
    with pytest.raises(ValueError, match="qpm"):
        tempo.qpm = qpm
    assert tempo.mspq == 500000


@pytest.mark.parametrize("qpm", [1e-3, 1e-300])
def test_tempo_qpm_tiny(qpm: float):
    with pytest.raises(OverflowError):
        Tempo(0, qpm)


def test_tempo_qpm_bounds():
    assert Tempo(0, 120).mspq == 500000
    assert Tempo(0, 60_000_000).mspq == 1


@pytest.mark.parametrize("time", [1_000_000, -1_000_000])
def test_resample_extreme_factor(time: int):
    score = tick_score(Note(time, 10, 60, 80, ttype=Tick))
    with pytest.raises(OverflowError):
        score.resample(INT_MAX)
    assert (
        tick_score(Note(2, 480, 60, 80, ttype=Tick))
        .resample(960)
        .tracks[0]
        .notes[0]
        .time
        == 4
    )
