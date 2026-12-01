from __future__ import annotations

import pickle
import struct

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


@pytest.fixture(params=[Tick, Quarter, Second])
def ttype(request: pytest.FixtureRequest):
    return request.param


def _time_pair(ttype) -> tuple[int | float, int | float]:
    if ttype is Tick:
        return 480, 240
    return 1.25, 0.5


def _event_cases(ttype) -> list[tuple[str, object]]:
    time, duration = _time_pair(ttype)
    return [
        ("note", Note(time, duration, 60, 96, ttype=ttype)),
        ("control_change", ControlChange(time, 64, 127, ttype=ttype)),
        ("pitch_bend", PitchBend(time, 4096, ttype=ttype)),
        ("pedal", Pedal(time, duration, ttype=ttype)),
        ("text_event", TextEvent(time, 'Café\'s "marker"\n♪', ttype=ttype)),
        ("tempo", Tempo(time, mspq=500000, ttype=ttype)),
        ("time_signature", TimeSignature(time, 7, 8, ttype=ttype)),
        ("key_signature", KeySignature(time, -3, minor=True, ttype=ttype)),
    ]


def _build_track(ttype):
    time, duration = _time_pair(ttype)
    track = Track("Pickle Track", 8, True, ttype=ttype)
    track.notes.append(Note(time, duration, 60, 96, ttype=ttype))
    track.notes.append(Note(time + duration, duration, 64, 88, ttype=ttype))
    track.controls.append(ControlChange(time, 64, 127, ttype=ttype))
    track.controls.append(ControlChange(time + duration * 2, 64, 0, ttype=ttype))
    track.pitch_bends.append(PitchBend(time + duration, 2048, ttype=ttype))
    track.lyrics.append(TextEvent(time + duration, "lyric", ttype=ttype))
    return track


def _build_score(ttype):
    score = Score(tpq=960, ttype=ttype)
    score.tracks.append(_build_track(ttype))

    other_track = Track("Backing", 32, False, ttype=ttype)
    time, duration = _time_pair(ttype)
    other_track.notes.append(Note(time * 2, duration, 67, 72, ttype=ttype))
    score.tracks.append(other_track)

    score.tempos.append(Tempo(time, mspq=500000, ttype=ttype))
    score.time_signatures.append(TimeSignature(time, 7, 8, ttype=ttype))
    score.key_signatures.append(KeySignature(time, -3, minor=True, ttype=ttype))
    score.markers.append(TextEvent(time + duration, "section-a", ttype=ttype))
    return score


def _assert_pickle_roundtrip(obj: object) -> object:
    data = pickle.dumps(obj, protocol=pickle.HIGHEST_PROTOCOL)
    restored = pickle.loads(data)
    assert type(restored) is type(obj)
    assert restored == obj
    assert pickle.dumps(restored, protocol=pickle.HIGHEST_PROTOCOL) == data
    return restored


@pytest.mark.parametrize(("label", "event"), _event_cases(Tick))
def test_pickle_event_roundtrip_tick(label: str, event: object):
    del label
    restored = _assert_pickle_roundtrip(event)
    assert restored == event
    assert restored.ttype is event.ttype
    assert not hasattr(symusic._core, "_restore_event")
    assert not hasattr(symusic, "_restore_event")
    assert "_restore_event" not in symusic.__all__


@pytest.mark.parametrize("ttype", [Quarter, Second])
def test_pickle_event_roundtrip_float_ttypes(ttype):
    for _, event in _event_cases(ttype):
        restored = _assert_pickle_roundtrip(event)
        assert restored == event
        assert restored.ttype is event.ttype


def test_pickle_event_lists_roundtrip(ttype):
    score = _build_score(ttype)
    track = score.tracks[0]
    time, duration = _time_pair(ttype)
    pedal_list = EventList(Pedal, [Pedal(time, duration, ttype=ttype)], ttype=ttype)
    event_lists = [
        track.notes,
        track.controls,
        track.pitch_bends,
        pedal_list,
        score.tempos,
        score.time_signatures,
        score.key_signatures,
        track.lyrics,
        EventList(Note, ttype=ttype),
        EventList(TextEvent, ttype=ttype),
    ]

    for event_list in event_lists:
        state = event_list.__getstate__()
        assert isinstance(state, bytes)
        assert state[:4] == b"SYMS"
        restored = _assert_pickle_roundtrip(event_list)
        assert restored == event_list
        assert restored.ttype is event_list.ttype


def test_pickle_track_roundtrip(ttype):
    track = _build_track(ttype)
    state = track.__getstate__()
    assert isinstance(state, bytes)
    assert state[:4] == b"SYMS"
    restored = _assert_pickle_roundtrip(track)

    assert restored == track
    assert restored.ttype is track.ttype
    assert restored.notes == track.notes
    assert restored.controls == track.controls
    assert restored.pitch_bends == track.pitch_bends
    assert restored.pedals() == track.pedals()
    assert restored.lyrics == track.lyrics


def test_pickle_track_list_roundtrip(ttype):
    track_a = _build_track(ttype)
    track_b = Track("Harmony", 24, False, ttype=ttype)
    time, duration = _time_pair(ttype)
    track_b.notes.append(Note(time + duration, duration, 69, 80, ttype=ttype))

    score = Score(tpq=960, ttype=ttype)
    score.tracks.extend([track_a, track_b])

    state = score.tracks.__getstate__()
    assert isinstance(state, bytes)
    assert state[:4] == b"SYMS"
    restored = _assert_pickle_roundtrip(score.tracks)
    assert restored == score.tracks
    assert restored.ttype is score.tracks.ttype


def test_pickle_score_roundtrip(ttype):
    score = _build_score(ttype)
    state = score.__getstate__()
    assert state == score.to_bytes()
    restored = _assert_pickle_roundtrip(score)

    assert restored == score
    assert restored.ttype is score.ttype
    assert restored.tracks == score.tracks
    assert restored.tempos == score.tempos
    assert restored.time_signatures == score.time_signatures
    assert restored.key_signatures == score.key_signatures
    assert restored.markers == score.markers


def test_pickle_promoted_lists(ttype):
    score = _build_score(ttype)
    time, duration = _time_pair(ttype)
    score.tracks[0].name = "Café\x00♪"
    score.markers.extend(
        [
            TextEvent(time, "", ttype=ttype),
            TextEvent(time + duration, "Café\x00♪", ttype=ttype),
        ]
    )
    flat_score_bytes = pickle.dumps(score)
    score = pickle.loads(flat_score_bytes)
    flat_track_list_bytes = pickle.dumps(score.tracks)
    flat_track_bytes = pickle.dumps(score.tracks[0])

    track = score.tracks[0]
    notes = track.notes
    flat_note_list_bytes = pickle.dumps(notes)
    flat_marker_list_bytes = pickle.dumps(score.markers)
    note = notes[0]
    marker = score.markers[-1]
    reversed_notes = notes[::-1]

    assert pickle.dumps(notes) == flat_note_list_bytes
    assert pickle.dumps(score.markers) == flat_marker_list_bytes
    assert pickle.dumps(track) == flat_track_bytes
    assert pickle.dumps(score.tracks) == flat_track_list_bytes
    assert pickle.dumps(score) == flat_score_bytes
    restored = _assert_pickle_roundtrip(reversed_notes)
    assert restored[-1] == note
    assert marker.text == "Café\x00♪"


def test_pickle_rejects_wrong_version_and_legacy_symz() -> None:
    score = _build_score(Tick)
    wire = bytearray(score.__getstate__())
    struct.pack_into("<I", wire, 4, 7)

    with pytest.raises(ValueError, match=r"1.*7"):
        Score.__new__(Score).__setstate__(bytes(wire))

    with pytest.raises(ValueError, match="magic"):
        Score.__new__(Score).__setstate__(b"SYMZ\x02\x00\x00\x00" + b"\x00" * 32)

    old_state = (Tick, b"SYMZ\x02\x00\x00\x00" + b"\x00" * 32)
    with pytest.raises(ValueError, match="pickle state"):
        Score.__new__(Score).__setstate__(old_state)


def test_pickle_large_score() -> None:
    count = 50_000
    notes = EventList.from_numpy(
        Note,
        time=np.arange(count, dtype=np.int32),
        duration=np.ones(count, dtype=np.int32),
        pitch=np.full(count, 60, dtype=np.int8),
        velocity=np.full(count, 96, dtype=np.int8),
    )
    score = Score(tracks=[Track(notes=notes)])
    restored = pickle.loads(pickle.dumps(score, protocol=pickle.HIGHEST_PROTOCOL))
    assert restored == score
    assert len(restored.tracks[0].notes) == count
