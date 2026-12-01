"""Offline tests for symusic-fluidsynth over canonical SYMS binary score snapshots."""

from __future__ import annotations

import concurrent.futures
import math
import os
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest
from symusic import (
    ControlChange,
    Note,
    PitchBend,
    Quarter,
    Score,
    Second,
    Tempo,
    Tick,
    Track,
)
from symusic_fluidsynth import FluidSynth

SAMPLE_RATE = 22050
SAMPLE_COUNT = 22050


# ---------------------------------------------------------------------------
# Synthetic SF2 / SF3 SoundFont builder
# ---------------------------------------------------------------------------


def _chunk(tag: bytes, payload: bytes) -> bytes:
    assert len(payload) % 2 == 0
    return tag + struct.pack("<I", len(payload)) + payload


def _list(kind: bytes, *chunks: bytes) -> bytes:
    return _chunk(b"LIST", kind + b"".join(chunks))


def _name(text: str) -> bytes:
    return text.encode("ascii").ljust(20, b"\0")


def write_test_soundfont(
    path: Path,
    presets: list[tuple[int, int, int]] | None = None,
) -> None:
    """Write SF2 or SF3 presets backed by a 440 Hz sine wave."""
    pcm = np.round(
        12000 * np.sin(2 * math.pi * 440 * np.arange(SAMPLE_COUNT) / SAMPLE_RATE)
    ).astype("<i2")
    # SF2 requires 46 zero samples after each sample.
    smpl = pcm.tobytes() + bytes(46 * 2)

    sample_end = SAMPLE_COUNT
    sample_type = 1
    version = (2, 1)
    if path.suffix == ".sf3":
        vorbis = (
            Path(__file__).resolve().parent.parent / "testcases/soundfonts/sine.ogg"
        ).read_bytes()
        smpl = vorbis + bytes(len(vorbis) % 2)
        sample_end = len(vorbis)
        sample_type |= 0x10
        version = (3, 0)

    info = _list(b"INFO", _chunk(b"ifil", struct.pack("<HH", *version)))
    sdta = _list(b"sdta", _chunk(b"smpl", smpl))

    def phdr(name: str, preset: int, bank: int, bag: int) -> bytes:
        return _name(name) + struct.pack("<HHHIII", preset, bank, bag, 0, 0, 0)

    def gen(oper: int, amount: int) -> bytes:
        return struct.pack("<HH", oper, amount)

    key_pitch = 69
    shdr = (
        _name("sine")
        + struct.pack(
            "<IIIIIBbHH",
            0,
            sample_end,
            0,
            SAMPLE_COUNT,
            SAMPLE_RATE,
            key_pitch,
            0,
            0,
            sample_type,
        )
        + _name("EOS")
        + struct.pack("<IIIIIBbHH", 0, 0, 0, 0, 0, 0, 0, 0, 0)
    )

    if presets is None:
        # (bank, program, coarseTune semitones)
        presets = [(0, 0, 0), (0, 1, 12), (1, 0, -12), (128, 0, 3), (128, 1, 7)]
    headers = b"".join(
        phdr("sine", program, bank, index)
        for index, (bank, program, _) in enumerate(presets)
    )
    bags = b"".join(
        struct.pack("<HH", index * 2, 0) for index in range(len(presets) + 1)
    )
    generators = b"".join(gen(51, tune & 0xFFFF) + gen(41, 0) for _, _, tune in presets)
    pdta = _list(
        b"pdta",
        _chunk(b"phdr", headers + phdr("EOP", 0, 0, len(presets))),
        _chunk(b"pbag", bags),
        _chunk(b"pmod", bytes(10)),
        _chunk(b"pgen", generators + gen(0, 0)),
        _chunk(
            b"inst",
            _name("sine") + struct.pack("<H", 0) + _name("EOI") + struct.pack("<H", 1),
        ),
        _chunk(b"ibag", struct.pack("<HHHH", 0, 0, 1, 0)),
        _chunk(b"imod", bytes(10)),
        _chunk(b"igen", gen(53, 0) + gen(0, 0)),  # SampleID 0, terminal
        _chunk(b"shdr", shdr),
    )
    body = b"sfbk" + info + sdta + pdta
    path.write_bytes(b"RIFF" + struct.pack("<I", len(body)) + body)


def _frequency(audio: np.ndarray, start: int = 2048, end: int = 8192) -> float:
    channel = audio[start:end, 0]
    bins = np.abs(np.fft.rfft(channel * np.hanning(len(channel))))
    return float(np.argmax(bins) * SAMPLE_RATE / len(channel))


@pytest.fixture(scope="module")
def soundfont(tmp_path_factory: pytest.TempPathFactory) -> Path:
    path = tmp_path_factory.mktemp("sf2") / "sine.sf2"
    write_test_soundfont(path)
    return path


@pytest.fixture(scope="module")
def synth(soundfont: Path) -> FluidSynth:
    return FluidSynth(soundfont, sample_rate=SAMPLE_RATE)


@pytest.fixture
def score() -> Score[Tick]:
    return Score(
        tpq=480,
        tracks=[Track(name="sine", program=0, notes=[Note(0, 480, 69, 100)])],
    )


# ---------------------------------------------------------------------------
# Core rendering, channels, time units, SF2/SF3, settings
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("channels", [1, 2])
def test_render_shape_and_dtype(
    synth: FluidSynth, score: Score[Tick], channels: int
) -> None:
    audio = synth.render(score, channels=channels)  # type: ignore[arg-type]
    assert audio.dtype == np.float32
    assert audio.flags.c_contiguous
    # 0.5 s note ends at frame 11025, block-aligned to 11072, plus 1.0 s tail.
    assert audio.shape == (11072 + SAMPLE_RATE, channels)
    assert np.abs(audio).max() > 0.01


def test_render_mono_downmix(synth: FluidSynth, score: Score[Tick]) -> None:
    score.tracks[0].controls.append(ControlChange(0, 10, 100))
    stereo = synth.render(score, channels=2)
    mono = synth.render(score, channels=1)
    assert np.max(np.abs(stereo[:, 0] - stereo[:, 1])) > 0.01
    np.testing.assert_allclose(mono[:, 0], stereo.mean(axis=1), atol=1e-6)


def test_render_time_units_and_tempo_changes(synth: FluidSynth) -> None:
    tick_score = Score(
        tpq=480,
        ttype=Tick,
        tempos=[Tempo(0, 120.0), Tempo(480, 60.0)],
        tracks=[Track(notes=[Note(0, 960, 69, 100)])],
    )
    qtr_score = Score(
        tpq=480,
        ttype=Quarter,
        tempos=[Tempo(0.0, 120.0, ttype=Quarter), Tempo(1.0, 60.0, ttype=Quarter)],
        tracks=[Track(notes=[Note(0.0, 2.0, 69, 100, ttype=Quarter)], ttype=Quarter)],
    )
    sec_score = Score(
        tpq=480,
        ttype=Second,
        tracks=[Track(notes=[Note(0.0, 1.5, 69, 100, ttype=Second)], ttype=Second)],
    )
    expected = math.ceil(1.5 * SAMPLE_RATE / 64) * 64 + SAMPLE_RATE
    a_tick = synth.render(tick_score)
    a_qtr = synth.render(qtr_score)
    a_sec = synth.render(sec_score)
    assert a_tick.shape == (expected, 2)
    np.testing.assert_array_equal(a_tick, a_qtr)
    np.testing.assert_array_equal(a_tick, a_sec)


def test_sf3_render(score: Score[Tick], tmp_path: Path) -> None:
    sf3 = tmp_path / "sine.sf3"
    write_test_soundfont(sf3)
    audio = FluidSynth(sf3, sample_rate=SAMPLE_RATE).render(score, tail_seconds=0.0)
    assert audio.shape == (11072, 2)
    assert audio.dtype == np.float32
    assert np.abs(audio).max() > 0.01


def test_settings_gain_interpolation_cpu_cores_effects(
    soundfont: Path, score: Score[Tick]
) -> None:
    low = FluidSynth(soundfont, sample_rate=SAMPLE_RATE, gain=0.2).render(
        score, tail_seconds=0.0
    )
    high = FluidSynth(soundfont, sample_rate=SAMPLE_RATE, gain=0.4).render(
        score, tail_seconds=0.0
    )
    np.testing.assert_allclose(high, low * 2.0, rtol=1e-4, atol=1e-5)

    for interp in ("none", "linear", "fourth_order", "mid", "high", "highest"):
        fs = FluidSynth(
            soundfont,
            sample_rate=SAMPLE_RATE,
            interpolation=interp,
            cpu_cores=2,
            reverb=True,
            chorus=True,
        )
        assert fs.interpolation == interp
        assert fs.sample_rate == SAMPLE_RATE
        assert fs.cpu_cores == 2
        assert fs.reverb is True
        assert fs.chorus is True
        out = fs.render(score, sample_frames=512)
        assert out.shape == (512, 2)
        assert np.abs(out).max() > 0.01


# ---------------------------------------------------------------------------
# Pitch bend, controls, 256-track isolation, mid-track Bank Select, GM fallback
# ---------------------------------------------------------------------------


def test_pitch_bend(synth: FluidSynth, score: Score[Tick]) -> None:
    plain = synth.render(score)
    score.tracks[0].pitch_bends.append(PitchBend(0, 8191))
    bent = synth.render(score)
    assert _frequency(bent) / _frequency(plain) == pytest.approx(
        2 ** (2 / 12), rel=0.02
    )


def test_track_isolation_and_channel_mode_local(
    synth: FluidSynth, score: Score[Tick]
) -> None:
    plain = synth.render(score)
    muted = Track(
        notes=[Note(0, 480, 76, 100)],
        controls=[ControlChange(0, 7, 0)],
    )
    score.tracks.append(muted)
    np.testing.assert_allclose(synth.render(score), plain, atol=1e-6)

    # CC124..127 must stay track-local.
    for cc_num in (124, 125, 126, 127):
        s_ref = Score(
            tpq=480,
            tracks=[
                Track(notes=[Note(0, 120, 69, 100)]),
                Track(notes=[Note(0, 480, 76, 100)]),
            ],
        )
        s_cc = Score(
            tpq=480,
            tracks=[
                Track(
                    notes=[Note(0, 480, 69, 100)],
                    controls=[ControlChange(120, cc_num, 0)],
                ),
                Track(notes=[Note(0, 480, 76, 100)]),
            ],
        )
        np.testing.assert_allclose(synth.render(s_cc), synth.render(s_ref), atol=1e-6)


def test_256_tracks_allowed_and_257_rejected(synth: FluidSynth) -> None:
    ok_score = Score(
        tpq=480,
        tracks=[Track(notes=[Note(0, 60, 69, 10)]) for _ in range(256)],
    )
    assert synth.render(ok_score, sample_frames=128).shape == (128, 2)

    too_many = Score(
        tpq=480,
        tracks=[Track(notes=[Note(0, 60, 69, 10)]) for _ in range(257)],
    )
    with pytest.raises(ValueError, match="256"):
        synth.render(too_many, sample_frames=128)


@pytest.mark.parametrize(
    ("program", "is_drum", "controls", "semitones"),
    [
        (0, False, [], 0),
        (1, False, [], 12),
        (0, False, [(0, 1)], -12),
        # CC32 is forwarded without shifting SoundFont bank (bank stays CC0 = 1).
        (0, False, [(0, 1), (32, 2)], -12),
        # GM fallback: missing (1, 1) -> (0, 1) (+12 semitones).
        (1, False, [(0, 1)], 12),
        # GM fallback: missing (5, 99) -> (0, 99) -> (0, 0) (0 semitones).
        (99, False, [(0, 5)], 0),
        # Drum bank locked to 128 regardless of CC0/CC32.
        (0, True, [(0, 1), (32, 5)], 3),
        (1, True, [], 7),
        # Drum fallback: missing (128, 42) -> (128, 0) (+3 semitones).
        (42, True, [], 3),
    ],
)
def test_bank_selection_and_gm_fallback(
    synth: FluidSynth,
    score: Score[Tick],
    program: int,
    is_drum: bool,
    controls: list[tuple[int, int]],
    semitones: int,
) -> None:
    tr = score.tracks[0]
    tr.program = program
    tr.is_drum = is_drum
    for num, val in controls:
        tr.controls.append(ControlChange(0, num, val))
    assert _frequency(synth.render(score)) == pytest.approx(
        440 * 2 ** (semitones / 12), rel=0.02
    )


def test_mid_track_bank_select_triggers_program_change(synth: FluidSynth) -> None:
    # First note in bank 0 (440 Hz), mid-track CC0=1 at tick 480 switches to bank 1 (220 Hz).
    s = Score(
        tpq=480,
        tracks=[
            Track(
                program=0,
                notes=[Note(0, 480, 69, 100), Note(480, 480, 69, 100)],
                controls=[ControlChange(480, 0, 1)],
            )
        ],
    )
    audio = synth.render(s, tail_seconds=0.0)
    assert _frequency(audio, 2048, 8192) == pytest.approx(440.0, rel=0.03)
    assert _frequency(audio, 13000, 19144) == pytest.approx(220.0, rel=0.03)


def test_missing_drum_standard_kit_is_silent_and_missing_melodic_gm_raises(
    tmp_path: Path,
) -> None:
    sf_no_drum = tmp_path / "melodic_only.sf2"
    write_test_soundfont(sf_no_drum, presets=[(0, 0, 0)])
    fs_no_drum = FluidSynth(sf_no_drum, sample_rate=SAMPLE_RATE)
    drum_score = Score(
        tpq=480,
        tracks=[Track(is_drum=True, program=0, notes=[Note(0, 480, 69, 100)])],
    )
    audio = fs_no_drum.render(drum_score, tail_seconds=0.0)
    assert audio.shape == (11072, 2)
    assert np.abs(audio).max() == 0.0

    sf_no_gm = tmp_path / "drum_only.sf2"
    write_test_soundfont(sf_no_gm, presets=[(128, 0, 0)])
    fs_no_gm = FluidSynth(sf_no_gm, sample_rate=SAMPLE_RATE)
    # Rendering a drum track works even without (0, 0).
    assert np.abs(fs_no_gm.render(drum_score, tail_seconds=0.0)).max() > 0.01
    # Rendering a melodic track with no (0, 0) fallback raises ValueError.
    melodic_score = Score(
        tpq=480,
        tracks=[Track(is_drum=False, program=5, notes=[Note(0, 480, 69, 100)])],
    )
    with pytest.raises(ValueError, match="GM fallback"):
        fs_no_gm.render(melodic_score, tail_seconds=0.0)


# ---------------------------------------------------------------------------
# CC64 sustain, unclosed sustain tail, sample_frames, short notes, retrigger
# ---------------------------------------------------------------------------


def test_sustain_closed_and_unclosed_horizon(
    synth: FluidSynth, score: Score[Tick]
) -> None:
    # Closed CC64: release at tick 720 (0.75 s) extends horizon and holds note past 0.25 s.
    tr = score.tracks[0]
    tr.notes[0].duration = 240  # 0.25 s
    tr.controls.append(ControlChange(720, 64, 0))
    plain = synth.render(score, tail_seconds=0.5)
    # Insert press out of order to verify stable time sort.
    tr.controls.append(ControlChange(120, 64, 127))
    held = synth.render(score, tail_seconds=0.5)
    assert held.shape == (math.ceil(0.75 * SAMPLE_RATE / 64) * 64 + SAMPLE_RATE // 2, 2)
    assert np.abs(held[9500:13000]).max() > 0.01
    assert np.abs(plain[9500:13000]).max() < 0.001
    assert np.abs(held[19000:20000]).max() < 0.001

    # Unclosed CC64 >= 64 is NOT auto-released at end(): note rings through tail_seconds.
    unclosed = Score(
        tpq=480,
        tracks=[
            Track(
                notes=[Note(0, 240, 69, 100)],
                controls=[ControlChange(120, 64, 127)],
            )
        ],
    )
    ringing = synth.render(unclosed, tail_seconds=0.5)
    assert np.abs(ringing[10000:14000]).max() > 0.01


def test_sample_frames_exact_length_and_truncation(
    synth: FluidSynth, score: Score[Tick]
) -> None:
    # Exact non-block-aligned length, ignoring tail_seconds.
    cut = synth.render(score, sample_frames=100, tail_seconds=10.0)
    assert cut.shape == (100, 2)
    assert np.abs(cut).max() > 0.01

    # Events at or after sample_frames do not sound.
    late = Score(
        tpq=480,
        ttype=Second,
        tracks=[Track(notes=[Note(0.5, 0.5, 69, 100, ttype=Second)], ttype=Second)],
    )
    early_cut = synth.render(late, sample_frames=1024)
    assert early_cut.shape == (1024, 2)
    assert np.abs(early_cut).max() == 0.0

    # Empty score: 0 frames without sample_frames, N silent frames with sample_frames.
    empty = Score(tpq=480)
    assert synth.render(empty, channels=2).shape == (0, 2)
    assert synth.render(empty, channels=1).shape == (0, 1)
    silent = synth.render(empty, channels=1, sample_frames=250)
    assert silent.shape == (250, 1)
    assert np.all(silent == 0.0)
    assert synth.render(score, sample_frames=0).shape == (0, 2)


def test_short_note_gets_one_block_and_retrigger(synth: FluidSynth) -> None:
    short = Score(
        tpq=480,
        ttype=Second,
        tracks=[Track(notes=[Note(0.0, 0.00001, 69, 100, ttype=Second)], ttype=Second)],
    )
    audio = synth.render(short, tail_seconds=0.0)
    assert audio.shape == (64, 2)
    assert np.abs(audio).max() > 0.0

    retrig = Score(
        tpq=480,
        tracks=[Track(notes=[Note(0, 480, 69, 100), Note(240, 480, 69, 100)])],
    )
    out = synth.render(retrig)
    assert np.abs(out[13000:15000]).max() > 0.01
    assert np.abs(out[19000:20000]).max() < 0.001


# ---------------------------------------------------------------------------
# SYMS wire bytes protocol, version validation, GIL concurrency, error contracts
# ---------------------------------------------------------------------------


def test_syms_bytes_protocol_and_version_validation(
    synth: FluidSynth, score: Score[Tick]
) -> None:
    wire = score.to_bytes()
    expected = synth.render(score, tail_seconds=0.0)

    # Accepts raw bytes, bytearray, and memoryview directly.
    np.testing.assert_array_equal(synth.render(wire, tail_seconds=0.0), expected)
    np.testing.assert_array_equal(
        synth.render(bytearray(wire), tail_seconds=0.0), expected
    )
    with memoryview(wire) as view:
        np.testing.assert_array_equal(synth.render(view, tail_seconds=0.0), expected)

    # Version mismatch is rejected at runtime with both versions named.
    bad_ver = bytearray(wire)
    struct.pack_into("<I", bad_ver, 4, 99)
    with pytest.raises(ValueError, match=r"1.*99"):
        synth.render(bytes(bad_ver), tail_seconds=0.0)

    # Bad magic and truncated buffers raise ValueError.
    with pytest.raises(ValueError, match="magic"):
        synth.render(b"BAD!" + wire[4:], tail_seconds=0.0)
    with pytest.raises(ValueError, match="total_size"):
        synth.render(wire[:-1], tail_seconds=0.0)

    # Non-protocol, non-buffer object raises TypeError.
    with pytest.raises(TypeError, match="bytes-like"):
        synth.render(12345)

    class Producer:
        def to_bytes(self) -> bytes:
            pytest.fail("render must not call a custom producer")

    with pytest.raises(TypeError, match="bytes-like"):
        synth.render(Producer())


def test_concurrent_python_renders_release_gil(
    synth: FluidSynth, score: Score[Tick]
) -> None:
    expected = synth.render(score, tail_seconds=0.25)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        futures = [
            pool.submit(synth.render, score, tail_seconds=0.25) for _ in range(8)
        ]
        for fut in futures:
            np.testing.assert_array_equal(fut.result(), expected)


def test_strict_numeric_and_type_validation(
    soundfont: Path, synth: FluidSynth, score: Score[Tick]
) -> None:
    # Reject bool for numeric args (bool subclasses int in Python's type system).
    with pytest.raises(TypeError):
        FluidSynth(soundfont, sample_rate=True)
    with pytest.raises(TypeError):
        FluidSynth(soundfont, gain=True)
    with pytest.raises(TypeError):
        FluidSynth(soundfont, polyphony=True)
    with pytest.raises(TypeError):
        FluidSynth(soundfont, cpu_cores=True)
    with pytest.raises(TypeError):
        synth.render(score, channels=True)  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        synth.render(score, sample_frames=True)
    with pytest.raises(TypeError):
        synth.render(score, tail_seconds=True)

    # Range checks.
    with pytest.raises(ValueError, match="sample_rate"):
        FluidSynth(soundfont, sample_rate=0)
    with pytest.raises(ValueError, match="gain"):
        FluidSynth(soundfont, gain=-0.5)
    with pytest.raises(ValueError, match="polyphony"):
        FluidSynth(soundfont, polyphony=0)
    with pytest.raises(ValueError, match="interpolation"):
        FluidSynth(soundfont, interpolation="invalid")  # type: ignore[arg-type]
    with pytest.raises(ValueError, match="cpu_cores"):
        FluidSynth(soundfont, cpu_cores=0)
    with pytest.raises(ValueError, match="channels"):
        synth.render(score, channels=3)  # type: ignore[arg-type]
    with pytest.raises(ValueError, match="sample_frames"):
        synth.render(score, sample_frames=-1)
    with pytest.raises(ValueError, match="tail_seconds"):
        synth.render(score, tail_seconds=-1.0)
    with pytest.raises(ValueError, match="absolute"):
        FluidSynth(soundfont, library_path="relative.so")
    with pytest.raises(RuntimeError, match="Cannot load FluidSynth"):
        FluidSynth(soundfont, library_path="/nonexistent/libfluidsynth.so.3")


def test_soundfont_filesystem_errors(
    soundfont: Path, score: Score[Tick], tmp_path: Path
) -> None:
    with pytest.raises(FileNotFoundError):
        FluidSynth(tmp_path / "missing.sf2")

    removed = tmp_path / "removed.sf2"
    removed.write_bytes(soundfont.read_bytes())
    fs = FluidSynth(removed)
    removed.unlink()
    with pytest.raises(FileNotFoundError) as exc_info:
        fs.render(score)
    assert exc_info.value.filename == str(removed)

    malformed = tmp_path / "malformed.sf2"
    malformed.write_bytes(b"not a soundfont")
    with pytest.raises(RuntimeError, match="Cannot load SoundFont") as err:
        FluidSynth(malformed).render(score)
    assert str(malformed) in str(err.value)

    if hasattr(os, "mkfifo"):
        fifo = tmp_path / "pipe.sf2"
        os.mkfifo(fifo)
        program = """
import errno, sys
from symusic import Score
from symusic_fluidsynth import FluidSynth

path = sys.argv[1]
try:
    FluidSynth(path).render(Score(tpq=480))
except OSError as e:
    assert e.errno == errno.EINVAL, e
    assert e.filename == path, e
else:
    raise AssertionError("Expected OSError on FIFO")
"""
        subprocess.run(
            [sys.executable, "-c", program, str(fifo)], check=True, timeout=5
        )


def test_cwd_is_never_searched_for_fluidsynth(
    soundfont: Path,
    score: Score[Tick],
    tmp_path: Path,
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    # Place a bogus libfluidsynth.so.3 in CWD; FluidSynth must ignore it and load system library.
    (tmp_path / "libfluidsynth.so.3").write_text("corrupt", encoding="utf-8")
    monkeypatch.chdir(tmp_path)
    fs = FluidSynth(soundfont, sample_rate=SAMPLE_RATE)
    assert fs.render(score, sample_frames=128).shape == (128, 2)
