"""Offline tests for WAV export and optional FluidSynth rendering."""

from __future__ import annotations

import math
import struct
import wave
from typing import TYPE_CHECKING

import numpy as np
import pytest
from symusic import Note, Quarter, Score, Second, Tick, Track, to_wav, write_wav

if TYPE_CHECKING:
    from pathlib import Path

SAMPLE_RATE = 22050
SAMPLE_COUNT = 22050


def _chunk(tag: bytes, payload: bytes) -> bytes:
    assert len(payload) % 2 == 0
    return tag + struct.pack("<I", len(payload)) + payload


def _list(kind: bytes, *chunks: bytes) -> bytes:
    return _chunk(b"LIST", kind + b"".join(chunks))


def _name(text: str) -> bytes:
    return text.encode("ascii").ljust(20, b"\0")


def write_minimal_sf2(path: Path) -> None:
    """Write a one-preset SF2 whose only sample is an unlooped 440 Hz sine."""
    pcm = np.round(
        12000 * np.sin(2 * math.pi * 440 * np.arange(SAMPLE_COUNT) / SAMPLE_RATE)
    ).astype("<i2")
    smpl = pcm.tobytes() + bytes(46 * 2)

    info = _list(b"INFO", _chunk(b"ifil", struct.pack("<HH", 2, 1)))
    sdta = _list(b"sdta", _chunk(b"smpl", smpl))

    def phdr(name, preset, bank, bag):
        return _name(name) + struct.pack("<HHHIII", preset, bank, bag, 0, 0, 0)

    def gen(oper, amount):
        return struct.pack("<HH", oper, amount)

    key_pitch = 69
    shdr = (
        _name("sine")
        + struct.pack(
            "<IIIIIBbHH",
            0,
            SAMPLE_COUNT,
            0,
            SAMPLE_COUNT,
            SAMPLE_RATE,
            key_pitch,
            0,
            0,
            1,
        )
        + _name("EOS")
        + struct.pack("<IIIIIBbHH", 0, 0, 0, 0, 0, 0, 0, 0, 0)
    )

    pdta = _list(
        b"pdta",
        _chunk(b"phdr", phdr("piano", 0, 0, 0) + phdr("EOP", 0, 0, 1)),
        _chunk(b"pbag", struct.pack("<HHHH", 0, 0, 1, 0)),
        _chunk(b"pmod", bytes(10)),
        _chunk(b"pgen", gen(41, 0) + gen(0, 0)),
        _chunk(
            b"inst",
            _name("sine") + struct.pack("<H", 0) + _name("EOI") + struct.pack("<H", 1),
        ),
        _chunk(b"ibag", struct.pack("<HHHH", 0, 0, 1, 0)),
        _chunk(b"imod", bytes(10)),
        _chunk(b"igen", gen(53, 0) + gen(0, 0)),
        _chunk(b"shdr", shdr),
    )
    body = b"sfbk" + info + sdta + pdta
    path.write_bytes(b"RIFF" + struct.pack("<I", len(body)) + body)


def test_core_write_wav_round_trip(tmp_path: Path) -> None:
    t = np.arange(SAMPLE_RATE // 4, dtype=np.float32) / SAMPLE_RATE
    sine = 0.25 * np.sin(2.0 * np.pi * 440.0 * t)
    stereo = np.stack([sine, -sine], axis=1)

    wav_bytes = to_wav(stereo, SAMPLE_RATE, encoding="pcm16")
    out = tmp_path / "core.wav"
    write_wav(out, stereo, SAMPLE_RATE, encoding="pcm16")
    assert out.read_bytes() == wav_bytes

    with wave.open(str(out), "rb") as wav:
        assert wav.getnchannels() == 2
        assert wav.getframerate() == SAMPLE_RATE
        assert wav.getsampwidth() == 2
        assert wav.getnframes() == stereo.shape[0]
        assert any(wav.readframes(wav.getnframes()))


@pytest.fixture(scope="module")
def synth(tmp_path_factory: pytest.TempPathFactory):
    pytest.importorskip("symusic_fluidsynth")
    from symusic import FluidSynth

    sf2 = tmp_path_factory.mktemp("sf2") / "sine.sf2"
    write_minimal_sf2(sf2)
    return FluidSynth(sf2, sample_rate=SAMPLE_RATE)


@pytest.fixture
def score() -> Score[Tick]:
    s = Score(tpq=480)
    track = Track(program=0, is_drum=False, name="t")
    track.notes.append(Note(0, 480, 69, 100))
    s.tracks.append(track)
    return s


@pytest.mark.parametrize("channels", [2, 1])
def test_render_shape_and_dtype(synth, score: Score[Tick], channels: int) -> None:
    audio = synth.render(score, channels=channels)
    assert isinstance(audio, np.ndarray)
    assert audio.dtype == np.float32
    assert audio.ndim == 2
    assert audio.shape[0] > 0
    assert audio.shape[1] == channels
    assert np.abs(audio).max() > 0


def test_render_other_time_units(synth, score: Score[Tick]) -> None:
    for unit in (Quarter, Second):
        audio = synth.render(score.to(unit), channels=2)
        assert audio.shape[1] == 2
        assert np.abs(audio).max() > 0


def test_fluidsynth_write_wav_round_trip(
    synth, score: Score[Tick], tmp_path: Path
) -> None:
    audio = synth.render(score, channels=2)
    out = tmp_path / "out.wav"
    write_wav(out, audio, SAMPLE_RATE, encoding="pcm16")
    with wave.open(str(out), "rb") as wav:
        assert wav.getnchannels() == 2
        assert wav.getframerate() == SAMPLE_RATE
        assert wav.getsampwidth() == 2
        assert wav.getnframes() == audio.shape[0]
        assert any(wav.readframes(wav.getnframes()))


def test_invalid_interpolation_raises(tmp_path: Path) -> None:
    pytest.importorskip("symusic_fluidsynth")
    from symusic import FluidSynth

    sf2 = tmp_path / "sine.sf2"
    write_minimal_sf2(sf2)
    with pytest.raises(ValueError, match="interpolation"):
        FluidSynth(sf2, sample_rate=SAMPLE_RATE, interpolation="invalid")
