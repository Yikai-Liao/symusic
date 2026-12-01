from __future__ import annotations

import array
import mmap
import struct
from typing import TYPE_CHECKING

import numpy as np
import pytest
from symusic import (
    ControlChange,
    EventList,
    KeySignature,
    Note,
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


def _sample_score(ttype):
    t = 480 if ttype is Tick else 1.0
    d = 240 if ttype is Tick else 0.5
    score = Score(tpq=480, ttype=ttype)
    score.tempos.append(Tempo(0, mspq=500000, ttype=ttype))
    score.time_signatures.append(TimeSignature(0, 4, 4, ttype=ttype))
    score.key_signatures.append(KeySignature(0, -2, minor=True, ttype=ttype))
    score.markers.append(TextEvent(0, "Intro\x00♪", ttype=ttype))

    track = Track("Piano ♪", 0, False, ttype=ttype)
    track.notes.append(Note(0, t, 60, 80, ttype=ttype))
    track.notes.append(Note(t, d, 64, 96, ttype=ttype))
    track.controls.append(ControlChange(0, 64, 127, ttype=ttype))
    track.pitch_bends.append(PitchBend(t, 2048, ttype=ttype))
    track.lyrics.append(TextEvent(0, "♪la", ttype=ttype))
    score.tracks.append(track)
    return score


@pytest.mark.parametrize("ttype", [Tick, Quarter, Second])
def test_score_to_bytes_from_bytes_roundtrip_preserves_unit(ttype) -> None:
    score = _sample_score(ttype)
    wire = score.to_bytes()
    assert isinstance(wire, bytes)
    assert wire[:4] == b"SYMS"

    restored = Score.from_bytes(wire)
    assert restored.ttype is ttype
    assert restored == score
    assert restored.to_bytes() == wire


def test_score_from_bytes_explicit_ttype_converts() -> None:
    tick_score = _sample_score(Tick)
    wire = tick_score.to_bytes()

    as_quarter = Score.from_bytes(wire, ttype=Quarter)
    assert as_quarter.ttype is Quarter
    assert as_quarter == tick_score.to(Quarter)

    as_second = Score.from_bytes(wire, ttype=Second)
    assert as_second.ttype is Second
    assert as_second == tick_score.to(Second)

    back_to_tick = Score.from_bytes(as_quarter.to_bytes(), ttype=Tick)
    assert back_to_tick.ttype is Tick
    assert back_to_tick == as_quarter.to(Tick)


def test_score_to_bytes_matches_worked_example_length() -> None:
    score = Score(tpq=480)
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 60, 80))
    track.notes.append(Note(480, 240, 64, 96))
    track.lyrics.append(TextEvent(0, "♪la"))
    score.tracks.append(track)
    score.tempos.append(Tempo(0, mspq=500000))

    wire = score.to_bytes()
    assert len(wire) == 506
    assert wire[:4] == b"SYMS"
    assert wire[-10:] == "Piano♪la".encode()
    assert Score.from_bytes(wire) == score


def test_score_to_bytes_promoted_and_indirect_pyvec_storage() -> None:
    score = _sample_score(Tick)
    flat_wire = score.to_bytes()

    # Pinning an element promotes PyVec to paged storage; reversing exercises indirect storage.
    pinned = score.tracks[0].notes[0]
    assert score.to_bytes() == flat_wire

    score.tracks[0].notes[:] = list(reversed(score.tracks[0].notes))
    restored = Score.from_bytes(score.to_bytes())
    assert restored == score
    assert restored.tracks[0].notes[-1] == pinned


def test_score_from_bytes_accepts_buffer_protocol_objects(tmp_path: Path) -> None:
    score = _sample_score(Tick)
    wire = score.to_bytes()

    assert Score.from_bytes(bytearray(wire)) == score
    assert Score.from_bytes(memoryview(wire)) == score
    assert Score.from_bytes(array.array("B", wire)) == score
    assert Score.from_bytes(np.frombuffer(wire, dtype=np.uint8)) == score

    # Sliced contiguous memoryview with unaligned offset 1.
    padded = bytearray(b"\xaa" + wire + b"\xbb")
    assert Score.from_bytes(memoryview(padded)[1:-1]) == score

    # mmap buffer.
    path = tmp_path / "score.syms"
    path.write_bytes(wire)
    with (
        path.open("rb") as fp,
        mmap.mmap(fp.fileno(), 0, access=mmap.ACCESS_READ) as mm,
    ):
        assert Score.from_bytes(mm) == score

    # Non-contiguous memoryview and non-buffer objects are rejected.
    with pytest.raises((BufferError, TypeError)):
        Score.from_bytes(memoryview(wire)[::2])
    with pytest.raises(TypeError):
        Score.from_bytes("not-bytes")  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        Score.from_bytes(123)  # type: ignore[arg-type]


def test_score_from_bytes_validation_and_version_errors() -> None:
    wire = bytearray(_sample_score(Tick).to_bytes())

    bad_ver = bytearray(wire)
    struct.pack_into("<I", bad_ver, 4, 99)
    with pytest.raises(ValueError, match=r"1.*99"):
        Score.from_bytes(bad_ver)

    bad_magic = bytearray(wire)
    bad_magic[:4] = b"SYMZ"
    with pytest.raises(ValueError, match="magic"):
        Score.from_bytes(bad_magic)

    with pytest.raises(ValueError, match="total_size"):
        Score.from_bytes(wire[:-1])


def test_only_score_exposes_public_bytes_methods() -> None:
    assert not hasattr(Track, "to_bytes")
    assert not hasattr(Track, "from_bytes")
    assert not hasattr(TrackList, "to_bytes")
    assert not hasattr(TrackList, "from_bytes")
    assert not hasattr(EventList, "to_bytes")
    assert not hasattr(EventList, "from_bytes")
