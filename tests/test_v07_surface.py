"""Tests for the 0.7 Python public surface, shims, audio/C-ABI, CLI, and companions."""

from __future__ import annotations

import importlib.metadata
import importlib.util
import io
import json
import shutil
import subprocess
import sys
import wave
from pathlib import Path
from types import SimpleNamespace
from typing import Any

import numpy as np
import pytest
import symusic
from symusic import (
    ABCConversionWarning,
    ControlChange,
    Note,
    ParseError,
    Pedal,
    Quarter,
    Score,
    Second,
    Synthesizer,
    Tempo,
    Tick,
    Track,
    get_include,
    to_wav,
    write_wav,
)

HAS_ABC = importlib.util.find_spec("symusic_abc") is not None
HAS_FLUIDSYNTH = importlib.util.find_spec("symusic_fluidsynth") is not None

SIMPLE_ABC = "X:1\nT:Scale\nM:4/4\nL:1/4\nQ:1/4=120\nK:C\nC D E F|\n"


def _sample_score() -> Score[Tick]:
    return Score(
        tpq=480,
        tempos=[Tempo(0, 120.0)],
        tracks=[
            Track(
                "Piano",
                program=0,
                notes=[
                    Note(0, 480, 60, 80),
                    Note(480, 480, 64, 90),
                    Note(960, 480, 67, 100),
                ],
                controls=[ControlChange(0, 64, 127), ControlChange(960, 64, 0)],
            )
        ],
    )


class _ShortBinaryWriter:
    def __init__(self, chunk_size: int = 7) -> None:
        self._chunk_size = chunk_size
        self.buf = bytearray()
        self.closed = False

    def write(self, data: bytes | bytearray | memoryview) -> int:
        view = memoryview(data)
        n = min(len(view), self._chunk_size)
        self.buf.extend(view[:n])
        return n

    def close(self) -> None:
        self.closed = True


class _ShortTextWriter:
    def __init__(self, chunk_size: int = 5) -> None:
        self._chunk_size = chunk_size
        self.chunks: list[str] = []
        self.closed = False

    def write(self, text: str) -> int:
        part = text[: self._chunk_size]
        self.chunks.append(part)
        return len(part)

    def getvalue(self) -> str:
        return "".join(self.chunks)

    def close(self) -> None:
        self.closed = True


def test_public_all_and_get_include() -> None:
    expected = {
        "Score",
        "Track",
        "Note",
        "Pedal",
        "ControlChange",
        "PitchBend",
        "TimeSignature",
        "KeySignature",
        "Tempo",
        "TextEvent",
        "EventList",
        "TrackList",
        "Tick",
        "Quarter",
        "Second",
        "ParseError",
        "ABCConversionWarning",
        "Synthesizer",
        "to_wav",
        "write_wav",
        "download_soundfont",
        "get_include",
        "skill",
        "__version__",
    }
    assert set(symusic.__all__) == expected
    assert "FluidSynth" not in symusic.__all__
    assert symusic.__version__ == importlib.metadata.version("symusic")
    assert issubclass(ABCConversionWarning, UserWarning)

    include_dir = Path(get_include())
    abi_header = include_dir / "symusic" / "c_score_abi.h"
    assert abi_header.is_file()
    assert "SYMUSIC_C_ABI_VERSION" in abi_header.read_text(encoding="utf-8")

    # Unknown attributes raise AttributeError (PEP 562).
    with pytest.raises(AttributeError):
        _ = symusic.NoSuchSymbolInSymusic  # type: ignore[attr-defined]


def test_synthesizer_protocol_conformance() -> None:
    class DummySynth:
        @property
        def sample_rate(self) -> int:
            return 44100

        def render(
            self,
            score: Score[Any],
            *,
            channels: int = 2,
            sample_frames: int | None = None,
            tail_seconds: float = 1.0,
        ) -> np.ndarray[Any, np.dtype[np.float32]]:
            frames = sample_frames or 64
            return np.zeros((frames, channels), dtype=np.float32)

    assert isinstance(DummySynth(), Synthesizer)


def test_deprecated_shims_emit_future_warnings(tmp_path: Path) -> None:
    score = _sample_score()
    midi_path = tmp_path / "sample.mid"

    # Shim 3: dump_midi
    with pytest.warns(FutureWarning, match="write_midi"):
        score.dump_midi(midi_path)
    assert midi_path.is_file()
    with pytest.raises(TypeError):
        score.dump_midi(io.BytesIO())  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        score.dump_abc(io.StringIO())  # type: ignore[arg-type]

    # Shim 1: Score(path) & Score(path, ttype)
    with pytest.warns(FutureWarning, match="Score.read_midi"):
        loaded_tick = Score(midi_path)
    assert loaded_tick.ttype is Tick
    assert loaded_tick.note_count() == 3

    with pytest.warns(FutureWarning, match="Score.read_midi"):
        loaded_sec = Score(midi_path, Second)
    assert loaded_sec.ttype is Second
    assert loaded_sec.note_count() == 3

    with pytest.warns(FutureWarning, match="Score.read_midi"):
        loaded_qtr = Score(midi_path, ttype=Quarter)
    assert loaded_qtr.ttype is Quarter

    # Unit strings get no shim; Score(960) raises TypeError naming tpq=.
    with pytest.raises(TypeError, match="ttype"):
        Score(midi_path, "second")  # type: ignore[call-overload]
    with pytest.raises(TypeError, match="tpq="):
        Score(960)  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        Score(score)  # type: ignore[call-overload]

    # Shim 2: Score.from_file(path, ttype=Tick)
    with pytest.warns(FutureWarning, match="Score.read_midi"):
        from_file_tick = Score.from_file(midi_path)
    assert from_file_tick.ttype is Tick
    assert from_file_tick.note_count() == 3

    with pytest.warns(FutureWarning, match="Score.read_midi"):
        from_file_sec = Score.from_file(midi_path, ttype=Second)
    assert from_file_sec.ttype is Second

    with pytest.raises(TypeError):
        Score.from_file(midi_path, fmt="midi")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        Score.from_file(midi_path, Second)  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        Score.from_file(midi_path, sanitize_data=True)  # type: ignore[call-overload]
    with pytest.raises(TypeError, match="ttype"):
        Score.from_file(midi_path, ttype="tick")  # type: ignore[call-overload]

    # Shim 4: score.ticks_per_quarter (read emits FutureWarning; assign raises AttributeError)
    with pytest.warns(FutureWarning, match=r"Score\.tpq"):
        assert score.ticks_per_quarter == 480
    with pytest.raises(AttributeError):
        score.ticks_per_quarter = 960  # type: ignore[misc]

    # Shim 5: Note.start & Pedal.start (read and write emit FutureWarning)
    note = Note(120, 240, 60, 80)
    with pytest.warns(FutureWarning, match=r"Note\.time"):
        assert note.start == 120
    with pytest.warns(FutureWarning, match=r"Note\.time"):
        note.start = 360
    assert note.time == 360

    pedal = Pedal(0.5, 1.0, ttype=Second)
    with pytest.warns(FutureWarning, match=r"Pedal\.time"):
        assert abs(pedal.start - 0.5) < 1e-6
    with pytest.warns(FutureWarning, match=r"Pedal\.time"):
        pedal.start = 1.25
    assert abs(pedal.time - 1.25) < 1e-6


def test_midi_stream_io_and_short_writes() -> None:
    score = _sample_score()
    writer = _ShortBinaryWriter(chunk_size=11)
    score.write_midi(writer)
    assert not writer.closed
    assert bytes(writer.buf) == score.to_midi()

    stream = io.BytesIO(bytes(writer.buf))
    loaded = Score.read_midi(stream, ttype=Quarter)
    assert not stream.closed
    assert loaded.ttype is Quarter
    assert loaded == score.to(Quarter)


def test_to_wav_and_write_wav(tmp_path: Path) -> None:
    t = np.linspace(0.0, 0.05, 2205, endpoint=False, dtype=np.float32)
    stereo = np.stack([0.25 * np.sin(2.0 * np.pi * 440.0 * t), -0.25 * t], axis=1)

    pcm_bytes = to_wav(stereo, 44100)
    assert pcm_bytes[:4] == b"RIFF"
    assert pcm_bytes[8:12] == b"WAVE"
    with wave.open(io.BytesIO(pcm_bytes), "rb") as wf:
        assert wf.getnchannels() == 2
        assert wf.getsampwidth() == 2
        assert wf.getframerate() == 44100
        assert wf.getnframes() == 2205

    f32_bytes = to_wav(stereo[:, :1], 48000, encoding="float32")
    assert f32_bytes[:4] == b"RIFF"
    assert int.from_bytes(f32_bytes[20:22], "little") == 3  # IEEE float

    wav_path = tmp_path / "tone.wav"
    write_wav(wav_path, stereo, 44100, encoding="pcm16")
    assert wav_path.read_bytes() == pcm_bytes

    with pytest.raises(ValueError, match="encoding"):
        to_wav(stereo, 44100, encoding="alaw")  # type: ignore[arg-type]
    with pytest.raises(ValueError, match="2-D"):
        to_wav(np.zeros((10,), dtype=np.float32), 44100)
    with pytest.raises(ValueError, match="channels"):
        to_wav(np.zeros((10, 3), dtype=np.float32), 44100)
    with pytest.raises(ValueError, match="sample_rate"):
        to_wav(stereo, 0)


def test_c_score_capsule_roundtrip_and_single_consumption() -> None:
    for score in (
        _sample_score(),
        _sample_score().to(Quarter),
        _sample_score().to(Second),
    ):
        capsule = score.__symusic_c_score__()
        # Exporting is a copying snapshot: mutating source does not affect import.
        cloned_before = score.copy()
        score.tracks[0].notes[0].pitch = 72
        imported = Score.from_c_score(capsule)
        assert imported.ttype is cloned_before.ttype
        assert imported == cloned_before

        # Single-use capsule rejects double consumption with ValueError.
        with pytest.raises(ValueError, match="consumed"):
            Score.from_c_score(capsule)

        # Direct object handoff calls __symusic_c_score__() automatically.
        direct = Score.from_c_score(score)
        assert direct == score

    with pytest.raises(TypeError):
        Score.from_c_score(123)


def test_c_score_capsule_promoted_notes() -> None:
    score = _sample_score()
    notes = score.tracks[0].notes
    held = notes[1]
    assert Score.from_c_score(score.__symusic_c_score__()) == score

    notes.insert(1, Note(720, 120, 65, 90))
    del notes[0]
    notes.sort()
    held.pitch = 72

    assert Score.from_c_score(score.__symusic_c_score__()) == score
    assert notes[0] is held


@pytest.mark.skipif(HAS_FLUIDSYNTH, reason="symusic-fluidsynth is installed")
def test_missing_fluidsynth_import_error_hint() -> None:
    with pytest.raises(ImportError, match=r'pip install "symusic\[fluidsynth\]"'):
        _ = symusic.FluidSynth  # type: ignore[attr-defined]


@pytest.mark.skipif(HAS_ABC, reason="symusic-abc is installed")
def test_missing_abc_import_error_hints(tmp_path: Path) -> None:
    score = _sample_score()
    abc_path = tmp_path / "missing.abc"
    abc_path.write_text(SIMPLE_ABC, encoding="utf-8")

    with pytest.raises(ImportError, match=r'pip install "symusic\[abc\]"'):
        Score.from_abc(SIMPLE_ABC)
    with pytest.raises(ImportError, match=r'pip install "symusic\[abc\]"'):
        Score.read_abc(abc_path)
    with pytest.raises(ImportError, match=r'pip install "symusic\[abc\]"'):
        score.to_abc()
    with pytest.raises(ImportError, match=r'pip install "symusic\[abc\]"'):
        score.write_abc(tmp_path / "out.abc")
    with (
        pytest.warns(FutureWarning, match="Score.write_abc"),
        pytest.raises(ImportError, match=r'pip install "symusic\[abc\]"'),
    ):
        score.dump_abc(tmp_path / "out2.abc")


def test_abc_bridge_passes_supplied_path_parent(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    score = _sample_score()
    calls = []

    def convert(text, *, tune, base_dir):
        calls.append((text, tune, base_dir))
        return score.to_midi(), ["converter diagnostic"]

    monkeypatch.setitem(
        sys.modules, "symusic_abc", SimpleNamespace(abc_to_midi=convert)
    )
    target = tmp_path / "original" / "tune.abc"
    target.parent.mkdir()
    target.write_text(SIMPLE_ABC, encoding="utf-8")
    link = tmp_path / "tune.abc"
    link.symlink_to(target)
    with pytest.warns(ABCConversionWarning, match="converter diagnostic"):
        loaded = Score.read_abc(link, ttype=Quarter, tune=2)
    assert loaded.note_count() == score.note_count()
    assert loaded.ttype is Quarter
    assert calls == [(SIMPLE_ABC, 2, link.parent.resolve())]


def test_cli_entry_points() -> None:
    console_script = shutil.which("symusic", path=str(Path(sys.executable).parent))
    assert console_script is not None
    ver_proc = subprocess.run(
        [console_script, "version", "--json"],
        capture_output=True,
        text=True,
        check=True,
    )
    payload = json.loads(ver_proc.stdout)
    assert payload["schemaVersion"] == 1
    assert payload["version"] == "0.7.0"
    assert payload["cAbiVersion"] == 1
    assert payload["backends"]["abc"] is HAS_ABC
    assert payload["backends"]["fluidsynth"] is HAS_FLUIDSYNTH
    assert (Path(payload["includeDir"]) / "symusic" / "c_score_abi.h").is_file()

    skill_proc = subprocess.run(
        [console_script, "skill", "path"],
        capture_output=True,
        text=True,
        check=True,
    )
    skill_dir = Path(skill_proc.stdout.strip())
    assert (skill_dir / "SKILL.md").is_file()


@pytest.mark.skipif(not HAS_ABC, reason="requires symusic[abc]")
def test_companion_abc_end_to_end(tmp_path: Path) -> None:
    parsed = Score.from_abc(SIMPLE_ABC)
    assert parsed.ttype is Tick
    assert parsed.note_count() == 4

    parsed_sec = Score.from_abc(SIMPLE_ABC, ttype=Second, tune=1)
    assert parsed_sec.ttype is Second
    assert parsed_sec.note_count() == 4

    abc_text = parsed.to_abc()
    assert abc_text.startswith("X: 1\n")

    # TextIO read/write including short writes, caller-closed.
    text_in = io.StringIO(SIMPLE_ABC)
    from_stream = Score.read_abc(text_in)
    assert not text_in.closed
    assert from_stream.note_count() == 4

    short_out = _ShortTextWriter(chunk_size=7)
    parsed.write_abc(short_out)
    assert not short_out.closed
    assert short_out.getvalue().startswith("X: 1\n")

    # File read/write + deprecated shims for .abc.
    abc_file = tmp_path / "tune.abc"
    with pytest.warns(FutureWarning, match="Score.write_abc"):
        parsed.dump_abc(abc_file)
    assert abc_file.is_file()

    with pytest.warns(FutureWarning, match="Score.read_abc"):
        via_init = Score(abc_file)
    assert via_init.note_count() == 4

    with pytest.warns(FutureWarning, match="Score.read_abc"):
        via_from_file = Score.from_file(abc_file, ttype=Quarter)
    assert via_from_file.ttype is Quarter

    # Error translation: invalid ABC raises symusic.ParseError.
    with pytest.raises(ParseError):
        Score.from_abc("not valid abc without notes")
    with pytest.raises(TypeError):
        Score.from_abc(SIMPLE_ABC, tune=True)  # type: ignore[arg-type]


@pytest.mark.skipif(not HAS_FLUIDSYNTH, reason="requires symusic[fluidsynth]")
def test_companion_fluidsynth_end_to_end(tmp_path: Path) -> None:
    from symusic import FluidSynth

    sf_candidates = [
        Path("/usr/share/sounds/sf2/FluidR3_GM.sf2"),
        Path("/usr/share/sounds/sf2/default-GM.sf2"),
        Path("/usr/share/soundfonts/FluidR3_GM.sf2"),
        Path("/usr/share/soundfonts/default.sf2"),
        Path("/usr/share/soundfonts/freepats-general-midi.sf2"),
    ]
    sf_path = next((p for p in sf_candidates if p.is_file()), None)
    if sf_path is None:
        # Build a minimal valid SF2 fixture for offline synthesis testing.
        sf_path = _write_minimal_sine_sf2(tmp_path / "sine.sf2")

    synth = FluidSynth(sf_path, sample_rate=22050)
    assert isinstance(synth, Synthesizer)
    audio = synth.render(_sample_score(), channels=2, sample_frames=2048)
    assert audio.dtype == np.float32
    assert audio.shape == (2048, 2)
    assert np.all(np.isfinite(audio))
    assert float(np.max(np.abs(audio))) > 1e-4

    wav_file = tmp_path / "rendered.wav"
    write_wav(wav_file, audio, synth.sample_rate)
    assert wav_file.stat().st_size > 44


def _write_minimal_sine_sf2(path: Path) -> Path:
    """Write a tiny valid 1-preset sine-wave SoundFont 2 file for offline tests."""
    import struct

    n_samples = 256
    sr = 22050
    t = np.arange(n_samples, dtype=np.float64) / sr
    pcm = (np.sin(2.0 * np.pi * 440.0 * t) * 16000.0).astype("<i2")
    smpl_data = pcm.tobytes() + b"\x00" * (46 * 2)

    def chunk(tag: bytes, payload: bytes) -> bytes:
        pad = b"\x00" if len(payload) % 2 else b""
        return tag + struct.pack("<I", len(payload)) + payload + pad

    def list_chunk(form: bytes, body: bytes) -> bytes:
        return chunk(b"LIST", form + body)

    info = list_chunk(
        b"INFO",
        chunk(b"ifil", struct.pack("<HH", 2, 1))
        + chunk(b"isng", b"EMU8000\x00")
        + chunk(b"INAM", b"MinimalSine\x00"),
    )
    sdta = list_chunk(b"sdta", chunk(b"smpl", smpl_data))

    # phdr: 1 preset + EOP (38 bytes each)
    phdr = struct.pack("<20sHHHIII", b"Sine", 0, 0, 0, 0, 0, 0) + struct.pack(
        "<20sHHHIII", b"EOP", 0, 0, 1, 0, 0, 0
    )
    # pbag: 1 bag + terminal (4 bytes each)
    pbag = struct.pack("<HH", 0, 0) + struct.pack("<HH", 1, 0)
    pmod = b"\x00" * 10
    # pgen: instrument=0 (oper=41) + terminal
    pgen = struct.pack("<HH", 41, 0) + struct.pack("<HH", 0, 0)
    # inst: 1 instrument + EOI (22 bytes each)
    inst = struct.pack("<20sH", b"SineInst", 0) + struct.pack("<20sH", b"EOI", 1)
    # ibag: 1 bag + terminal
    ibag = struct.pack("<HH", 0, 0) + struct.pack("<HH", 2, 0)
    imod = b"\x00" * 10
    # igen: sampleModes=1 (loop, oper=54), sampleID=0 (oper=53) + terminal
    igen = (
        struct.pack("<HH", 54, 1) + struct.pack("<HH", 53, 0) + struct.pack("<HH", 0, 0)
    )
    # shdr: 1 sample + EOS (46 bytes each: 20s + 5*I + B + b + 2*H)
    shdr = struct.pack(
        "<20sIIIIIBbHH",
        b"SineWave",
        0,
        n_samples,
        0,
        n_samples,
        sr,
        69,
        0,
        0,
        1,
    ) + struct.pack("<20sIIIIIBbHH", b"EOS", 0, 0, 0, 0, 0, 0, 0, 0, 0)

    pdta = list_chunk(
        b"pdta",
        chunk(b"phdr", phdr)
        + chunk(b"pbag", pbag)
        + chunk(b"pmod", pmod)
        + chunk(b"pgen", pgen)
        + chunk(b"inst", inst)
        + chunk(b"ibag", ibag)
        + chunk(b"imod", imod)
        + chunk(b"igen", igen)
        + chunk(b"shdr", shdr),
    )
    riff_body = b"sfbk" + info + sdta + pdta
    path.write_bytes(b"RIFF" + struct.pack("<I", len(riff_body)) + riff_body)
    return path
