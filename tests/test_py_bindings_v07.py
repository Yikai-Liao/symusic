from __future__ import annotations

import copy
import pickle
import re
import subprocess
import sys
import weakref
from collections.abc import MutableSequence
from types import SimpleNamespace
from typing import TYPE_CHECKING

import numpy as np
import pytest
from symusic import (
    ControlChange,
    EventList,
    KeySignature,
    Note,
    ParseError,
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
    TrackList,
)

if TYPE_CHECKING:
    from pathlib import Path

ALL_EVENTS = (
    Note,
    Pedal,
    ControlChange,
    PitchBend,
    TimeSignature,
    KeySignature,
    Tempo,
    TextEvent,
)
ALL_PUBLIC_CLASSES = (
    Tick,
    Quarter,
    Second,
    *ALL_EVENTS,
    EventList,
    TrackList,
    Track,
    Score,
)


def test_single_class_per_concept_and_data_model() -> None:
    assert issubclass(ParseError, ValueError)

    # Marker classes are non-instantiable and final.
    for marker in (Tick, Quarter, Second):
        with pytest.raises(TypeError):
            marker()  # type: ignore[call-arg]

    # Parameterized generics are non-callable and cannot be passed to isinstance.
    with pytest.raises(TypeError):
        Score[Second]()  # type: ignore[misc]
    with pytest.raises(TypeError):
        isinstance(Score(), Score[Tick])  # type: ignore[arg-type]

    # Public classes are final, have no __dict__, and are unhashable.
    for cls in ALL_PUBLIC_CLASSES:
        with pytest.raises(TypeError):
            type(f"Sub{cls.__name__}", (cls,), {})

    s = Score()
    t = Track()
    n = Note(0, 480, 60)
    el = EventList(Note)
    tl = TrackList()
    for obj in (s, t, n, el, tl):
        assert not hasattr(obj, "__dict__")
        with pytest.raises(TypeError):
            hash(obj)

    # Weakrefs supported on Score and Track.
    assert weakref.ref(s)() is s
    assert weakref.ref(t)() is t

    # Single class across units.
    n_tick = Note(0, 480, 60)
    n_sec = Note(0.0, 0.5, 60, ttype=Second)
    assert type(n_tick) is Note
    assert type(n_sec) is Note
    assert isinstance(n_tick, Note)
    assert n_tick.ttype is Tick
    assert isinstance(n_sec, Note)
    assert n_sec.ttype is Second
    assert n_tick != n_sec

    # __eq__ returns NotImplemented for unknown types.
    assert n_tick.__eq__(object()) is NotImplemented
    assert el.__eq__([]) is NotImplemented
    assert el != []

    # Pattern matching (__match_args__), including Tempo == ("time", "qpm").
    assert Tempo.__match_args__ == ("time", "qpm")
    match n_tick:
        case Note(tm, dur, pitch, vel):
            assert (tm, dur, pitch, vel) == (0, 480, 60, 64)
        case _:
            pytest.fail("Note match failed")
    match Tempo(0, 120.0):
        case Tempo(tm, qpm):
            assert tm == 0
            assert abs(qpm - 120.0) < 1e-9
        case _:
            pytest.fail("Tempo match failed")


def test_docstrings_have_clean_signatures_no_cpp_leaks() -> None:
    cpp_leak = re.compile(
        r"(symusic::|std::|pyvec::|shared_ptr|UnitValue|EventListValue|ScoreValue|TrackValue)"
    )
    for cls in ALL_PUBLIC_CLASSES:
        doc = cls.__doc__ or ""
        assert not cpp_leak.search(doc), f"C++ leak in {cls.__name__}.__doc__: {doc}"
        for name in dir(cls):
            if name.startswith("__") and name not in {
                "__init__",
                "__getitem__",
                "__setitem__",
            }:
                continue
            attr = getattr(cls, name)
            adoc = getattr(attr, "__doc__", None) or ""
            assert not cpp_leak.search(adoc), (
                f"C++ leak in {cls.__name__}.{name}: {adoc}"
            )


@pytest.mark.parametrize("unit", [Tick, Quarter, Second])
def test_note_wrapper_identity_on_index_and_append(unit: type) -> None:
    notes = EventList.from_numpy(
        Note, ttype=unit, time=[2], duration=[1], pitch=[60], velocity=[64]
    )
    assert notes[0] is notes[0]
    original = notes[0]
    assert notes[:][0] is original
    assert next(iter(notes)) is original

    appended = Note(0, 1, 61, ttype=unit)
    notes.append(appended)
    assert notes[-1] is appended
    assert notes.pop() is appended


def test_filtered_wrapper_identity() -> None:
    notes = EventList(Note, [Note(2, 1, 60), Note(0, 1, 61)])
    original = notes[0]
    seen: list[Note] = []

    def predicate(note: Note) -> bool:
        seen.append(note)
        return note.pitch == 60

    assert notes.filtered(predicate)[0] is original
    assert seen[0] is original
    assert seen[1] is notes[1]


def test_wrapper_identity_on_reorder_and_properties() -> None:
    later, earlier = Note(2, 1, 60), Note(0, 1, 61)
    lead = Track("Lead", program=1, notes=[later, earlier])
    bass = Track("Bass")
    score = Score(tracks=[lead, bass])
    tracks = score.tracks
    assert score.tracks is tracks
    assert score.tracks[0] is score.tracks[0] is lead
    assert next(iter(tracks)) is lead
    assert tracks[:][0] is lead

    notes = lead.notes
    assert score.tracks[0].notes is notes
    notes.sort()
    assert notes[0] is earlier
    seen: list[Note] = []

    def key(note: Note) -> int:
        seen.append(note)
        return note.pitch

    notes.sort(key=key)
    assert seen[0] is earlier
    assert seen[1] is later
    assert notes[0] is later
    notes.reverse()
    assert notes[0] is earlier
    assert notes[1] is later

    tracks.sort()
    assert tracks[0] is bass
    tracks.sort(key=lambda track: -track.program)
    assert tracks[0] is lead
    tracks.reverse()
    assert tracks[0] is bass
    assert tracks[1] is lead


def test_wrapper_identity_after_last_reference_is_deleted() -> None:
    script = """
import weakref
from symusic import Note, Score, Track

score = Score(tracks=[Track('Lead', notes=[Note(2, 1, 60)])])
track = score.tracks[0]
old_track = weakref.ref(track)
note = track.notes[0]
del note, track
assert old_track() is None

track = score.tracks[0]
assert weakref.ref(track)() is track and track.name == 'Lead'
assert track is score.tracks[0]
note = track.notes[0]
assert note.time == 2 and note.pitch == 60
assert note is track.notes[0]
"""
    proc = subprocess.run(
        [sys.executable, "-X", "dev", "-c", script],
        capture_output=True,
        text=True,
        check=False,
    )
    assert proc.returncode == 0, proc.stderr


def test_wrapper_identity_new_objects_for_value_results() -> None:
    note = Note(2, 1, 60)
    track = Track(notes=[note])
    score = Score(tracks=[track])
    for result in (
        score.copy(),
        copy.deepcopy(score),
        pickle.loads(pickle.dumps(score)),
        score.clip(0, 4),
        score.to(Tick),
        score.resample(score.tpq),
        score.adjust_time([0, 4], [0, 4]),
    ):
        assert result is not score
        assert result.tracks[0] is not track
        assert result.tracks[0].notes[0] is not note


def test_reference_stability_deepcopy_and_transactional_shift() -> None:
    n1 = Note(100, 200, 60, 64)
    n2 = Note(200, 200, 125, 120)
    notes = EventList(Note, [n1, n1, n2])

    # Once-per-handle shifting across duplicates.
    notes.shift_time(50)
    assert n1.time == 150
    assert n2.time == 250
    notes.shift_pitch(2)
    assert n1.pitch == 62
    assert n2.pitch == 127

    # Atomic rollback on shift_pitch overflow (n2 would become 128).
    with pytest.raises(ValueError, match="pitch"):
        notes.shift_pitch(1)
    assert n1.pitch == 62
    assert n2.pitch == 127

    # Atomic rollback on shift_time i32 overflow.
    with pytest.raises(OverflowError):
        notes.shift_time(2**31 - 1)
    assert n1.time == 150
    assert n2.time == 250

    # Score-level once-per-handle shift across shared Track / shared EventList.
    t = Track("Piano", notes=notes)
    s = Score(tracks=[t, t])
    s.shift_velocity(5)
    assert n1.velocity == 69
    assert n2.velocity == 125

    # Alias-preserving copy.deepcopy(memo) in both orders!
    s_copy, t_copy = copy.deepcopy([s, t])
    assert s_copy == s
    t_copy.name = "Changed"
    assert s_copy.tracks[0].name == "Changed"
    assert s_copy.tracks[1].name == "Changed"
    assert t.name == "Piano"
    s_copy.tracks[0].notes[0].pitch = 70
    assert s_copy.tracks[0].notes[1].pitch == 70
    assert n1.pitch == 62

    t_copy2, s_copy2 = copy.deepcopy([t, s])
    t_copy2.name = "Reverse"
    assert s_copy2.tracks[0].name == "Reverse"

    # Mutating a deep copy leaves the original event unchanged.
    plain = Score(
        tracks=[
            Track(
                "A",
                notes=EventList.from_numpy(
                    Note,
                    time=[0, 480],
                    duration=[240, 240],
                    pitch=[60, 64],
                    velocity=[64, 64],
                ),
            )
        ]
    )
    pinned = plain.tracks[0].notes[0]
    copied = plain.copy()
    assert copied == plain
    copied.tracks[0].notes[0].pitch = 72
    assert pinned.pitch == 60

    # Shallow copies share handles/containers.
    shallow_notes = notes.copy()
    shallow_notes[0].pitch = 55
    assert n1.pitch == 55
    shallow_track = copy.copy(t)
    shallow_track.notes.append(Note(300, 100, 72))
    assert len(t.notes) == 4


def test_sort_key_reentrancy_guard_and_filtered() -> None:
    n0 = Note(300, 100, 60)
    n1 = Note(100, 100, 64)
    n2 = Note(100, 100, 67)
    notes = EventList(Note, [n0, n1, n2])

    # Mutating inside sort(key=...) raises ValueError and leaves order intact.
    with pytest.raises(ValueError, match="mutate"):
        notes.sort(key=lambda n: (notes.append(n), n.time)[1])
    assert [n.pitch for n in notes] == [60, 64, 67]

    # Mutating inside filtered(...) raises ValueError.
    with pytest.raises(ValueError, match="mutate"):
        notes.filtered(lambda n: (notes.clear(), True)[1])
    assert len(notes) == 3

    # Exception inside key leaves list unchanged.
    def boom(n: Note[Tick]) -> int:
        if n.pitch == 67:
            msg = "boom"
            raise RuntimeError(msg)
        return n.time

    with pytest.raises(RuntimeError, match="boom"):
        notes.sort(key=boom)
    assert [n.pitch for n in notes] == [60, 64, 67]

    # Stable custom-key sort preserves handle identity.
    notes.sort(key=lambda n: n.time)
    assert [n.pitch for n in notes] == [64, 67, 60]
    n1.pitch = 65
    assert notes[0].pitch == 65

    # reverse=True preserves relative order of equal keys.
    notes.sort(key=lambda n: n.time, reverse=True)
    assert [n.pitch for n in notes] == [60, 65, 67]

    # filtered shares handles.
    high = notes.filtered(lambda n: n.pitch >= 65)
    assert len(high) == 2
    high[0].pitch = 71
    assert n1.pitch == 71


def test_symz_v2_header_and_validation() -> None:
    s = Score(tracks=[Track(notes=[Note(0, 480, 60, 80)])])
    unit_cls, payload = s.__getstate__()
    assert payload[:4] == b"SYMZ"
    assert int.from_bytes(payload[4:8], "little") == 2
    bad_ver = b"SYMZ" + (1).to_bytes(4, "little") + payload[8:]
    with pytest.raises(ValueError, match="version"):
        Score.__new__(Score).__setstate__((unit_cls, bad_ver))

    # Truncated / trailing / bad magic rejected with ValueError.
    with pytest.raises(ValueError, match="SYMZ"):
        Score.__new__(Score).__setstate__((unit_cls, b"BAD!" + payload[4:]))
    with pytest.raises(ValueError, match="SYMZ"):
        Score.__new__(Score).__setstate__((unit_cls, payload[:-1]))
    with pytest.raises(ValueError, match="SYMZ"):
        Score.__new__(Score).__setstate__((unit_cls, payload + b"\x00"))


def test_numpy_roundtrip_and_strict_validation() -> None:
    notes = EventList.from_numpy(
        Note,
        time=[0, 480],
        duration=[240, 480],
        pitch=[60, 64],
        velocity=[64, 80],
    )
    cols = notes.to_numpy()
    assert cols["time"].dtype == np.int32
    assert cols["duration"].dtype == np.int32
    assert cols["pitch"].dtype == np.int8
    assert cols["velocity"].dtype == np.int8
    assert EventList.from_numpy(Note, **cols) == notes

    # KeySignature minor bool column including strided bool array!
    strided_minor = np.array([True, False, False, True])[::2]
    keys = EventList.from_numpy(
        KeySignature,
        time=np.array([0.0, 1.5], dtype=np.float32),
        fifths=np.array([-1, 2], dtype=np.int8),
        minor=strided_minor,
        ttype=Second,
    )
    kcols = keys.to_numpy()
    assert kcols["time"].dtype == np.float32
    assert kcols["fifths"].dtype == np.int8
    assert kcols["minor"].dtype == np.bool_
    assert list(kcols["minor"]) == [True, False]
    assert EventList.from_numpy(KeySignature, ttype=Second, **kcols) == keys

    # TextEvent raises TypeError for both to_numpy and from_numpy.
    with pytest.raises(TypeError):
        EventList(TextEvent).to_numpy()
    with pytest.raises(TypeError):
        EventList.from_numpy(TextEvent, time=[0], text=["a"])  # type: ignore[call-overload]

    # Strict numeric input checks on from_numpy.
    with pytest.raises(TypeError):
        EventList.from_numpy(
            Note,
            time=np.array([0.0], dtype=np.float32),
            duration=[10],
            pitch=[60],
            velocity=[64],
            ttype=Tick,
        )
    with pytest.raises(TypeError):
        EventList.from_numpy(
            Note, time=[True], duration=[10], pitch=[60], velocity=[64], ttype=Tick
        )
    with pytest.raises(ValueError, match="same length"):
        EventList.from_numpy(
            Note, time=[0, 1], duration=[10], pitch=[60, 64], velocity=[64, 64]
        )
    with pytest.raises(ValueError, match="pitch"):
        EventList.from_numpy(Note, time=[0], duration=[10], pitch=[200], velocity=[64])


@pytest.mark.parametrize(
    ("ttype", "column", "values", "dtype", "error"),
    [
        (Tick, "duration", [-1], np.int32, ValueError),
        (Quarter, "duration", [-0.5], np.float32, ValueError),
        (Tick, "pitch", [-1], np.int8, ValueError),
        (Tick, "pitch", [128], np.uint8, ValueError),
        (Second, "time", [np.nan], np.float32, ValueError),
        (Second, "duration", [np.inf], np.float32, ValueError),
        (Tick, "time", [True], np.bool_, TypeError),
        (Tick, "pitch", [True], np.bool_, TypeError),
        (Tick, "time", [0.0], np.float32, TypeError),
        (Tick, "time", [0, 1], np.int32, ValueError),
        (Tick, "time", [2**31], np.int64, OverflowError),
        (Second, "time", [1e40], np.float64, OverflowError),
    ],
)
def test_from_numpy_note_validation(ttype, column, values, dtype, error) -> None:
    columns = EventList(Note, [Note(0, 10, 60, ttype=ttype)], ttype=ttype).to_numpy()
    columns[column] = np.array(values, dtype=dtype)
    with pytest.raises(error):
        EventList.from_numpy(Note, ttype=ttype, **columns)


def test_from_numpy_time_signature(monkeypatch: pytest.MonkeyPatch) -> None:
    meters = EventList(
        TimeSignature, [TimeSignature(0, 3, 4), TimeSignature(480, 5, 8)]
    )
    columns = meters.to_numpy()
    assert columns["numerator"].dtype == np.uint8
    assert columns["denominator"].dtype == np.uint8
    monkeypatch.setattr(np, "ascontiguousarray", None)
    assert EventList.from_numpy(TimeSignature, **columns) == meters
    columns["denominator"][1] = 7
    with pytest.raises(ValueError, match="denominator"):
        EventList.from_numpy(TimeSignature, **columns)


def test_from_numpy_minor_validation(monkeypatch: pytest.MonkeyPatch) -> None:
    keys = EventList(KeySignature, [KeySignature(0, 0, True)])
    columns = keys.to_numpy()
    columns["minor"] = np.array([1], dtype=np.uint8)
    with pytest.raises(TypeError, match="bool"):
        EventList.from_numpy(KeySignature, **columns)
    columns["minor"] = np.array([2], dtype=np.uint8).view(np.bool_)
    fallback = {**columns, "time": columns["time"].astype(np.int64)}
    assert EventList.from_numpy(KeySignature, **fallback)[0].minor is True
    monkeypatch.setattr(np, "ascontiguousarray", None)
    rebuilt = EventList.from_numpy(KeySignature, **columns)
    assert len(rebuilt) == 1
    assert rebuilt[0].minor is True


def test_from_numpy_non_native_byte_order() -> None:
    notes = EventList(Note, [Note(-1, 10, 60), Note(480, 10, 62)])
    columns = notes.to_numpy()
    time = columns["time"]
    columns["time"] = time.astype(time.dtype.newbyteorder("S"))
    assert EventList.from_numpy(Note, **columns) == notes


@pytest.mark.parametrize("sort", [False, True])
def test_to_numpy_with_live_reference(sort: bool) -> None:
    notes = EventList(Note, [Note(480, 10, 60), Note(0, 20, 62)])
    first = notes[0]
    if sort:
        notes.sort()
    first.pitch = 64
    columns = notes.to_numpy()
    np.testing.assert_array_equal(columns["pitch"], [62, 64] if sort else [64, 62])
    assert EventList.from_numpy(Note, **columns) == notes


def test_mutable_sequence_repr_and_strict_inputs(tmp_path: Path) -> None:
    notes = EventList(Note, [Note(0, 100, 60), Note(100, 100, 64), Note(200, 100, 67)])
    assert isinstance(notes, MutableSequence)
    assert isinstance(TrackList(), MutableSequence)

    # Self-aliasing slice replace & extend.
    notes[:] = notes
    assert len(notes) == 3
    notes += notes
    assert len(notes) == 6
    del notes[3:]
    assert len(notes) == 3
    notes.reverse()
    assert [n.pitch for n in notes] == [67, 64, 60]
    assert notes.index(Note(100, 100, 64)) == 1
    assert notes.count(Note(0, 100, 60)) == 1
    assert Note(0, 100, 60) in notes
    assert Note(0.0, 1.0, 60, ttype=Second) not in notes

    # Derived pedals return tuple[Pedal, ...].
    tr = Track(
        "Piano",
        notes=notes,
        controls=[ControlChange(0, 64, 127), ControlChange(480, 64, 0)],
    )
    pedals = tr.pedals()
    assert isinstance(pedals, tuple)
    assert len(pedals) == 1
    assert pedals[0] == Pedal(0, 480)

    # Read-only attributes raise AttributeError.
    s = Score(tpq=480, tracks=[tr])
    with pytest.raises(AttributeError):
        s.tpq = 960  # type: ignore[misc]
    with pytest.raises(AttributeError):
        notes[0].end = 999  # type: ignore[misc]
    with pytest.raises(AttributeError):
        KeySignature(0, 0).tonic = 1  # type: ignore[misc]

    # Strict bool rejection.
    with pytest.raises(TypeError):
        Note(True, 100, 60)  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        Note(0, 100, 60, velocity=False)  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        Note(1.0, 100, 60, ttype=Tick)  # type: ignore[arg-type]

    # Escaped round-trippable repr.
    ev = TextEvent(12, "hi 'there'\n\"ok\"")
    ns = {
        "EventList": EventList,
        "TextEvent": TextEvent,
        "Note": Note,
        "KeySignature": KeySignature,
        "Tempo": Tempo,
        "Tick": Tick,
        "Second": Second,
    }
    assert eval(repr(ev), ns) == ev
    assert eval(repr(tr.notes), ns) == tr.notes
    assert eval(repr(Note(0, 480, 60, 80)), ns) == Note(0, 480, 60, 80)
    assert eval(repr(KeySignature(0, -1, minor=True)), ns) == KeySignature(
        0, -1, minor=True
    )
    assert eval(repr(Tempo(0, 120.0)), ns) == Tempo(0, 120.0)

    with pytest.raises(FileNotFoundError):
        Score.read_midi(tmp_path / "does_not_exist.mid")
    with pytest.raises(ParseError):
        Score.from_midi(b"not a midi file")


@pytest.mark.parametrize("unit", [Tick, Quarter, Second])
def test_score_and_track_repr(unit: type) -> None:
    piano = Track("a'\nb", program=5, notes=[Note(0, 1, 60, ttype=unit)], ttype=unit)
    drums = Track(
        "drums",
        is_drum=True,
        notes=[Note(0, 1, 36, ttype=unit), Note(1, 1, 38, ttype=unit)],
        ttype=unit,
    )
    score = Score(tpq=480, tracks=[piano, drums], ttype=unit)

    ttype = unit.__name__
    piano_repr = f'<Track ttype={ttype} name="a\'\\nb" program=5 is_drum=False notes=1>'
    drums_repr = f"<Track ttype={ttype} name='drums' program=0 is_drum=True notes=2>"
    tracks_repr = f"TrackList([{piano_repr}, {drums_repr}], ttype={ttype})"
    assert repr(piano) == piano_repr
    assert repr(drums) == drums_repr
    assert repr(score.tracks) == tracks_repr
    assert repr(score) == f"<Score ttype={ttype} tpq=480 tracks=2 notes=3>"


def test_zero_nanobind_leak_warnings_on_exit() -> None:
    script = """
import copy, pickle
import symusic
from symusic import Score, Track, Note, Tempo, ControlChange, EventList, TrackList, Second, Tick

s = Score(
    tpq=480,
    tempos=[Tempo(0, 120.0)],
    tracks=[Track("P", notes=[Note(0, 480, 60, 80)], controls=[ControlChange(0, 64, 127), ControlChange(480, 64, 0)])],
)
_ = s.to(Second)
_ = s.copy()
_ = copy.deepcopy([s, s.tracks[0]])
_ = pickle.loads(pickle.dumps(s))
_ = s.tracks[0].notes.to_numpy()
_ = s.pianoroll()
_ = s.tracks[0].pedals()
for n in s.tracks[0].notes:
    _ = n.time
"""
    proc = subprocess.run(
        [sys.executable, "-c", script], capture_output=True, text=True, check=False
    )
    assert proc.returncode == 0, proc.stderr
    assert "leaked" not in proc.stderr.lower(), proc.stderr
    assert proc.stderr == "", proc.stderr


def test_sort_key_cannot_mutate_parent_scope() -> None:
    notes = EventList(Note, [Note(1, 1, 60), Note(0, 1, 62)])
    track = Track(
        notes=notes, controls=[ControlChange(1, 64, 127), ControlChange(0, 64, 0)]
    )
    score = Score(tracks=[track], tempos=[Tempo(1, 100), Tempo(0, 120)])
    for parent in (track, score):
        before = score.copy()
        with pytest.raises(ValueError, match="mutate"):
            notes.sort(key=lambda n: (parent.sort(), n.time)[1])
        assert score == before


def test_symz_rejects_container_count_larger_than_payload() -> None:
    notes = EventList(Note)
    event_type, unit, payload = notes.__getstate__()
    excessive_count = payload[:8] + (1024).to_bytes(8, "little")
    with pytest.raises(ValueError, match="count exceeds remaining data"):
        EventList.__new__(EventList).__setstate__((event_type, unit, excessive_count))


def test_from_numpy_rejects_bool_in_mixed_numeric_sequence() -> None:
    with pytest.raises(TypeError, match="bool"):
        EventList.from_numpy(
            Note, time=[True, 10], duration=[10, 10], pitch=[60, 62], velocity=[64, 64]
        )


def test_from_numpy_preserves_numpy_bool_scalars() -> None:
    with pytest.raises(TypeError, match="bool"):
        EventList.from_numpy(
            Note,
            time=[np.bool_(True), 10],
            duration=[10, 10],
            pitch=[60, 62],
            velocity=[64, 64],
        )
    keys = EventList.from_numpy(
        KeySignature, time=[0], fifths=[0], minor=[np.bool_(True)]
    )
    assert keys[0].minor is True


@pytest.mark.parametrize("codec", ["midi", "abc"])
def test_stream_write_rejects_oversized_count(
    codec, monkeypatch: pytest.MonkeyPatch
) -> None:
    class OverReportingStream:
        def write(self, chunk: str | bytes) -> int:
            return len(chunk) + 1

    score = Score(tracks=[Track(notes=[Note(0, 10, 60)])])
    if codec == "abc":
        monkeypatch.setitem(
            sys.modules,
            "symusic_abc",
            SimpleNamespace(midi_to_abc=lambda _: ("X:1\n", [])),
        )
    with pytest.raises(RuntimeError, match="invalid count"):
        getattr(score, f"write_{codec}")(OverReportingStream())
