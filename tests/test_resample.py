"""`Score.resample` rescales both endpoints to a new tpq and rounds half away from zero."""

import pytest
from symusic import (
    ControlChange,
    Note,
    Quarter,
    Score,
    Second,
    Tempo,
    Tick,
    TimeSignature,
    Track,
)


def make_score(tpq, notes, ttype=Tick):
    score = Score(tpq=tpq, ttype=ttype)
    score.tempos.append(Tempo(0, mspq=500000, ttype=ttype))
    score.time_signatures.append(TimeSignature(0, 4, 4, ttype=ttype))
    track = Track("Piano", 3, False, ttype=ttype)
    for time, duration in notes:
        track.notes.append(Note(time, duration, 60, 100, ttype=ttype))
    score.tracks.append(track)
    return score


def note_times(score):
    return [(n.time, n.duration) for n in score.tracks[0].notes]


def test_resample_upsample_exact():
    out = make_score(480, [(480, 480)]).resample(960)
    assert out.tpq == 960
    assert note_times(out) == [(960, 960)]
    note = out.tracks[0].notes[0]
    assert (note.pitch, note.velocity) == (60, 100)
    assert out.tempos[0].time == 0
    assert out.time_signatures[0].time == 0
    assert (out.tracks[0].name, out.tracks[0].program) == ("Piano", 3)


def test_resample_downsample_exact():
    out = make_score(480, [(480, 480)]).resample(240)
    assert out.tpq == 240
    assert note_times(out) == [(240, 240)]


def test_resample_upsample_rounds_endpoints_half_away_from_zero():
    # 4 -> 6 scales by 1.5; onset and end map independently:
    # (1, end=4) -> onset 1.5->2, end 6.0->6 => dur=4
    # (3, end=4) -> onset 4.5->5, end 6.0->6 => dur=1
    out = make_score(4, [(1, 3), (3, 1)]).resample(6)
    assert note_times(out) == [(2, 4), (5, 1)]


def test_resample_downsample_rounds_endpoints_half_away_from_zero():
    # 480 -> 100 scales by 5/24:
    # (12, end=23) -> onset 2.5->3, end 4.79->5 => dur=2
    # (14, end=38) -> onset 2.92->3, end 7.92->8 => dur=5
    out = make_score(480, [(12, 11), (14, 24)]).resample(100)
    assert note_times(out) == [(3, 2), (3, 5)]


def test_resample_downsample_min_duration():
    # Durations that round to zero are raised to `min_duration`; onsets are untouched.
    notes = [(100, 1), (480, 3)]
    assert note_times(make_score(480, notes).resample(100)) == [(21, 0), (100, 1)]
    out = make_score(480, notes).resample(100, min_duration=1)
    assert note_times(out) == [(21, 1), (100, 1)]
    out = make_score(480, notes).resample(100, min_duration=5)
    assert note_times(out) == [(21, 5), (100, 5)]


def test_resample_keeps_source():
    score = make_score(480, [(480, 480)])
    score.resample(960)
    assert score.tpq == 480
    assert note_times(score) == [(480, 480)]


def test_resample_other_events():
    score = make_score(4, [])
    score.tempos.append(Tempo(1, mspq=400000))
    score.tracks[0].controls.append(ControlChange(3, 7, 100, ttype=Tick))
    out = score.resample(6)
    assert [t.time for t in out.tempos] == [0, 2]
    assert [c.time for c in out.tracks[0].controls] == [5]
    assert out.tempos[1].mspq == 400000


@pytest.mark.parametrize("ttype", [Quarter, Second])
def test_resample_other_units_returns_ticks(ttype):
    # At 120 BPM one quarter lasts 0.5 s; the result is always Score[Tick].
    time, duration = (1.0, 2.0) if ttype is Quarter else (0.5, 1.0)
    out = make_score(480, [(time, duration)], ttype).resample(960)
    assert out.ttype is Tick
    assert out.tpq == 960
    assert note_times(out) == [(960, 1920)]


@pytest.mark.parametrize("tpq", [0, -480])
def test_resample_rejects_tpq(tpq):
    with pytest.raises(ValueError, match=r"tpq|ticks_per_quarter"):
        make_score(480, [(0, 1)]).resample(tpq)


def test_resample_rejects_negative_min_duration():
    with pytest.raises(ValueError, match=r"min_duration|negative"):
        make_score(480, [(0, 1)]).resample(960, min_duration=-1)
