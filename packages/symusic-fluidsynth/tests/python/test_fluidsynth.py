"""Offline tests for standalone symusic-fluidsynth over frozen v1 c_score_abi.h."""

from __future__ import annotations

import concurrent.futures
import ctypes
import math
import os
import struct
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

import numpy as np
import pytest
from symusic_fluidsynth import FluidSynth

SAMPLE_RATE = 22050
SAMPLE_COUNT = 22050

SYMUSIC_C_ABI_VERSION = 1
SYMUSIC_TTYPE_TICK = 0
SYMUSIC_TTYPE_QUARTER = 1
SYMUSIC_TTYPE_SECOND = 2


# ---------------------------------------------------------------------------
# Pure-Python frozen v1 SymusicCScore PyCapsule("symusic_c_score") fixture
# ---------------------------------------------------------------------------


class _CNote(ctypes.Structure):
    _fields_ = [
        ("time_bits", ctypes.c_uint32),
        ("duration_bits", ctypes.c_uint32),
        ("pitch", ctypes.c_int8),
        ("velocity", ctypes.c_int8),
        ("_pad", ctypes.c_uint8 * 2),
    ]


class _CControl(ctypes.Structure):
    _fields_ = [
        ("time_bits", ctypes.c_uint32),
        ("number", ctypes.c_uint8),
        ("value", ctypes.c_uint8),
        ("_pad", ctypes.c_uint8 * 2),
    ]


class _CPitchBend(ctypes.Structure):
    _fields_ = [
        ("time_bits", ctypes.c_uint32),
        ("value", ctypes.c_int32),
    ]


class _CTempo(ctypes.Structure):
    _fields_ = [
        ("time_bits", ctypes.c_uint32),
        ("mspq", ctypes.c_int32),
    ]


class _CTimeSig(ctypes.Structure):
    _fields_ = [
        ("time_bits", ctypes.c_uint32),
        ("numerator", ctypes.c_uint8),
        ("denominator", ctypes.c_uint8),
        ("_pad", ctypes.c_uint8 * 2),
    ]


class _CKeySig(ctypes.Structure):
    _fields_ = [
        ("time_bits", ctypes.c_uint32),
        ("fifths", ctypes.c_int8),
        ("minor", ctypes.c_uint8),
        ("_pad", ctypes.c_uint8 * 2),
    ]


class _CTexts(ctypes.Structure):
    _fields_ = [
        ("count", ctypes.c_size_t),
        ("time_bits", ctypes.POINTER(ctypes.c_uint32)),
        ("utf8_data", ctypes.POINTER(ctypes.c_uint8)),
        ("utf8_offsets", ctypes.POINTER(ctypes.c_size_t)),
    ]


class _CTrack(ctypes.Structure):
    _fields_ = [
        ("name", ctypes.c_char_p),
        ("name_len", ctypes.c_size_t),
        ("program", ctypes.c_uint8),
        ("is_drum", ctypes.c_uint8),
        ("notes", ctypes.POINTER(_CNote)),
        ("note_count", ctypes.c_size_t),
        ("controls", ctypes.POINTER(_CControl)),
        ("control_count", ctypes.c_size_t),
        ("pitch_bends", ctypes.POINTER(_CPitchBend)),
        ("pitch_bend_count", ctypes.c_size_t),
        ("lyrics", _CTexts),
    ]


class _CScore(ctypes.Structure):
    pass


_RELEASE_CB = ctypes.CFUNCTYPE(None, ctypes.POINTER(_CScore))

_CScore._fields_ = [
    ("struct_size", ctypes.c_size_t),
    ("abi_version", ctypes.c_uint32),
    ("flags", ctypes.c_uint32),
    ("tpq", ctypes.c_int32),
    ("ttype", ctypes.c_uint8),
    ("_pad", ctypes.c_uint8 * 3),
    ("tracks", ctypes.POINTER(_CTrack)),
    ("track_count", ctypes.c_size_t),
    ("tempos", ctypes.POINTER(_CTempo)),
    ("tempo_count", ctypes.c_size_t),
    ("time_signatures", ctypes.POINTER(_CTimeSig)),
    ("time_signature_count", ctypes.c_size_t),
    ("key_signatures", ctypes.POINTER(_CKeySig)),
    ("key_signature_count", ctypes.c_size_t),
    ("markers", _CTexts),
    ("release", _RELEASE_CB),
    ("private_data", ctypes.c_void_p),
]

_CAPSULE_DESTRUCTOR = ctypes.CFUNCTYPE(None, ctypes.c_void_p)

_py_capsule_new = ctypes.pythonapi.PyCapsule_New
_py_capsule_new.argtypes = [ctypes.c_void_p, ctypes.c_char_p, _CAPSULE_DESTRUCTOR]
_py_capsule_new.restype = ctypes.py_object

_py_capsule_get_pointer_raw = ctypes.pythonapi.PyCapsule_GetPointer
_py_capsule_get_pointer_raw.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
_py_capsule_get_pointer_raw.restype = ctypes.c_void_p

_py_capsule_get_name_raw = ctypes.pythonapi.PyCapsule_GetName
_py_capsule_get_name_raw.argtypes = [ctypes.c_void_p]
_py_capsule_get_name_raw.restype = ctypes.c_char_p

# Keep arena buffers and shells alive until release() / capsule destructor runs.
_LIVE_ARENAS: dict[int, Any] = {}
_LIVE_SHELLS: dict[int, _CScore] = {}
_RELEASE_LOG: list[int] = []
_NEXT_ARENA_ID = 1


def _release_score_impl(score_ptr: Any) -> None:
    if not score_ptr:
        return
    arena_id = score_ptr.contents.private_data
    if arena_id:
        _RELEASE_LOG.append(int(arena_id))
        _LIVE_ARENAS.pop(int(arena_id), None)
    ctypes.memset(score_ptr, 0, ctypes.sizeof(_CScore))


_release_score = _RELEASE_CB(_release_score_impl)


def _destroy_capsule_impl(cap_ptr: int) -> None:
    # cap_ptr has ob_refcnt == 0 during deallocation; never wrap as py_object.
    name = _py_capsule_get_name_raw(cap_ptr)
    ptr = _py_capsule_get_pointer_raw(cap_ptr, name)
    if ptr:
        shell = _LIVE_SHELLS.pop(int(ptr), None)
        if shell is not None and bool(shell.release):
            shell.release(ctypes.byref(shell))


_destroy_capsule = _CAPSULE_DESTRUCTOR(_destroy_capsule_impl)


def _encode_time(value: int | float, ttype: int) -> int:
    if ttype == SYMUSIC_TTYPE_TICK:
        return int(struct.unpack("<I", struct.pack("<i", int(value)))[0])
    return int(struct.unpack("<I", struct.pack("<f", float(value)))[0])


@dataclass
class SynthNote:
    time: int | float
    duration: int | float
    pitch: int
    velocity: int = 100


@dataclass
class SynthControl:
    time: int | float
    number: int
    value: int


@dataclass
class SynthPitchBend:
    time: int | float
    value: int


@dataclass
class SynthTempo:
    time: int | float
    qpm: float = 120.0

    @property
    def mspq(self) -> int:
        return round(60_000_000.0 / self.qpm)


@dataclass
class SynthTrack:
    name: str = ""
    program: int = 0
    is_drum: bool = False
    notes: list[SynthNote] = field(default_factory=list)
    controls: list[SynthControl] = field(default_factory=list)
    pitch_bends: list[SynthPitchBend] = field(default_factory=list)


@dataclass
class SyntheticScore:
    tpq: int = 480
    ttype: int = SYMUSIC_TTYPE_TICK
    tracks: list[SynthTrack] = field(default_factory=list)
    tempos: list[SynthTempo] = field(default_factory=list)

    def make_capsule(
        self,
        *,
        capsule_name: bytes = b"symusic_c_score",
        struct_size: int | None = None,
        abi_version: int = SYMUSIC_C_ABI_VERSION,
        flags: int = 0,
        owned: bool = True,
    ) -> object:
        global _NEXT_ARENA_ID
        keepalive: list[Any] = []

        c_tracks = (_CTrack * len(self.tracks))()
        keepalive.append(c_tracks)
        for idx, tr in enumerate(self.tracks):
            name_bytes = tr.name.encode("utf-8")
            keepalive.append(name_bytes)
            c_notes = (_CNote * len(tr.notes))()
            for ni, n in enumerate(tr.notes):
                c_notes[ni].time_bits = _encode_time(n.time, self.ttype)
                c_notes[ni].duration_bits = _encode_time(n.duration, self.ttype)
                c_notes[ni].pitch = n.pitch
                c_notes[ni].velocity = n.velocity
            c_ctrls = (_CControl * len(tr.controls))()
            for ci, c in enumerate(tr.controls):
                c_ctrls[ci].time_bits = _encode_time(c.time, self.ttype)
                c_ctrls[ci].number = c.number
                c_ctrls[ci].value = c.value
            c_pbs = (_CPitchBend * len(tr.pitch_bends))()
            for pi, p in enumerate(tr.pitch_bends):
                c_pbs[pi].time_bits = _encode_time(p.time, self.ttype)
                c_pbs[pi].value = p.value
            keepalive.extend([c_notes, c_ctrls, c_pbs])

            c_tracks[idx].name = name_bytes if name_bytes else None
            c_tracks[idx].name_len = len(name_bytes)
            c_tracks[idx].program = tr.program
            c_tracks[idx].is_drum = 1 if tr.is_drum else 0
            c_tracks[idx].notes = c_notes if tr.notes else None
            c_tracks[idx].note_count = len(tr.notes)
            c_tracks[idx].controls = c_ctrls if tr.controls else None
            c_tracks[idx].control_count = len(tr.controls)
            c_tracks[idx].pitch_bends = c_pbs if tr.pitch_bends else None
            c_tracks[idx].pitch_bend_count = len(tr.pitch_bends)

        c_tempos = (_CTempo * len(self.tempos))()
        for ti, tm in enumerate(self.tempos):
            c_tempos[ti].time_bits = _encode_time(tm.time, self.ttype)
            c_tempos[ti].mspq = tm.mspq
        keepalive.append(c_tempos)

        arena_id = _NEXT_ARENA_ID
        _NEXT_ARENA_ID += 1
        _LIVE_ARENAS[arena_id] = keepalive

        shell = _CScore()
        shell.struct_size = (
            ctypes.sizeof(_CScore) if struct_size is None else struct_size
        )
        shell.abi_version = abi_version
        shell.flags = flags
        shell.tpq = self.tpq
        shell.ttype = self.ttype
        shell.tracks = c_tracks if self.tracks else None
        shell.track_count = len(self.tracks)
        shell.tempos = c_tempos if self.tempos else None
        shell.tempo_count = len(self.tempos)
        if owned:
            shell.release = _release_score
            shell.private_data = arena_id
        else:
            shell.release = _RELEASE_CB(0)
            shell.private_data = None

        ptr = ctypes.addressof(shell)
        _LIVE_SHELLS[ptr] = shell
        return _py_capsule_new(ptr, capsule_name, _destroy_capsule)

    def __symusic_c_score__(self) -> object:
        return self.make_capsule()


# ---------------------------------------------------------------------------
# Synthetic SF2 / SF3 SoundFont builder (transplanted & extended from PR #132)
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
def score() -> SyntheticScore:
    return SyntheticScore(
        tpq=480,
        tracks=[SynthTrack(name="sine", program=0, notes=[SynthNote(0, 480, 69, 100)])],
    )


# ---------------------------------------------------------------------------
# Core rendering, channels, time units, SF2/SF3, settings
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("channels", [1, 2])
def test_render_shape_and_dtype(
    synth: FluidSynth, score: SyntheticScore, channels: int
) -> None:
    audio = synth.render(score, channels=channels)  # type: ignore[arg-type]
    assert audio.dtype == np.float32
    assert audio.flags.c_contiguous
    # 0.5 s note ends at frame 11025, block-aligned to 11072, plus 1.0 s tail.
    assert audio.shape == (11072 + SAMPLE_RATE, channels)
    assert np.abs(audio).max() > 0.01


def test_render_mono_downmix(synth: FluidSynth, score: SyntheticScore) -> None:
    score.tracks[0].controls.append(SynthControl(0, 10, 100))
    stereo = synth.render(score, channels=2)
    mono = synth.render(score, channels=1)
    assert np.max(np.abs(stereo[:, 0] - stereo[:, 1])) > 0.01
    np.testing.assert_allclose(mono[:, 0], stereo.mean(axis=1), atol=1e-6)


def test_render_time_units_and_tempo_changes(synth: FluidSynth) -> None:
    tick_score = SyntheticScore(
        tpq=480,
        ttype=SYMUSIC_TTYPE_TICK,
        tempos=[SynthTempo(0, 120.0), SynthTempo(480, 60.0)],
        tracks=[SynthTrack(notes=[SynthNote(0, 960, 69, 100)])],
    )
    qtr_score = SyntheticScore(
        tpq=480,
        ttype=SYMUSIC_TTYPE_QUARTER,
        tempos=[SynthTempo(0.0, 120.0), SynthTempo(1.0, 60.0)],
        tracks=[SynthTrack(notes=[SynthNote(0.0, 2.0, 69, 100)])],
    )
    sec_score = SyntheticScore(
        tpq=480,
        ttype=SYMUSIC_TTYPE_SECOND,
        tracks=[SynthTrack(notes=[SynthNote(0.0, 1.5, 69, 100)])],
    )
    expected = math.ceil(1.5 * SAMPLE_RATE / 64) * 64 + SAMPLE_RATE
    a_tick = synth.render(tick_score)
    a_qtr = synth.render(qtr_score)
    a_sec = synth.render(sec_score)
    assert a_tick.shape == (expected, 2)
    np.testing.assert_array_equal(a_tick, a_qtr)
    np.testing.assert_array_equal(a_tick, a_sec)


def test_sf3_render(score: SyntheticScore, tmp_path: Path) -> None:
    sf3 = tmp_path / "sine.sf3"
    write_test_soundfont(sf3)
    audio = FluidSynth(sf3, sample_rate=SAMPLE_RATE).render(score, tail_seconds=0.0)
    assert audio.shape == (11072, 2)
    assert audio.dtype == np.float32
    assert np.abs(audio).max() > 0.01


def test_settings_gain_interpolation_cpu_cores_effects(
    soundfont: Path, score: SyntheticScore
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


def test_pitch_bend(synth: FluidSynth, score: SyntheticScore) -> None:
    plain = synth.render(score)
    score.tracks[0].pitch_bends.append(SynthPitchBend(0, 8191))
    bent = synth.render(score)
    assert _frequency(bent) / _frequency(plain) == pytest.approx(
        2 ** (2 / 12), rel=0.02
    )


def test_track_isolation_and_channel_mode_local(
    synth: FluidSynth, score: SyntheticScore
) -> None:
    plain = synth.render(score)
    muted = SynthTrack(
        notes=[SynthNote(0, 480, 76, 100)],
        controls=[SynthControl(0, 7, 0)],
    )
    score.tracks.append(muted)
    np.testing.assert_allclose(synth.render(score), plain, atol=1e-6)

    # CC124..127 must stay track-local.
    for cc_num in (124, 125, 126, 127):
        s_ref = SyntheticScore(
            tracks=[
                SynthTrack(notes=[SynthNote(0, 120, 69, 100)]),
                SynthTrack(notes=[SynthNote(0, 480, 76, 100)]),
            ]
        )
        s_cc = SyntheticScore(
            tracks=[
                SynthTrack(
                    notes=[SynthNote(0, 480, 69, 100)],
                    controls=[SynthControl(120, cc_num, 0)],
                ),
                SynthTrack(notes=[SynthNote(0, 480, 76, 100)]),
            ]
        )
        np.testing.assert_allclose(synth.render(s_cc), synth.render(s_ref), atol=1e-6)


def test_256_tracks_allowed_and_257_rejected(synth: FluidSynth) -> None:
    ok_score = SyntheticScore(
        tracks=[SynthTrack(notes=[SynthNote(0, 60, 69, 10)]) for _ in range(256)]
    )
    assert synth.render(ok_score, sample_frames=128).shape == (128, 2)

    too_many = SyntheticScore(
        tracks=[SynthTrack(notes=[SynthNote(0, 60, 69, 10)]) for _ in range(257)]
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
    score: SyntheticScore,
    program: int,
    is_drum: bool,
    controls: list[tuple[int, int]],
    semitones: int,
) -> None:
    tr = score.tracks[0]
    tr.program = program
    tr.is_drum = is_drum
    for num, val in controls:
        tr.controls.append(SynthControl(0, num, val))
    assert _frequency(synth.render(score)) == pytest.approx(
        440 * 2 ** (semitones / 12), rel=0.02
    )


def test_mid_track_bank_select_triggers_program_change(synth: FluidSynth) -> None:
    # First note in bank 0 (440 Hz), mid-track CC0=1 at tick 480 switches to bank 1 (220 Hz).
    s = SyntheticScore(
        tpq=480,
        tracks=[
            SynthTrack(
                program=0,
                notes=[SynthNote(0, 480, 69, 100), SynthNote(480, 480, 69, 100)],
                controls=[SynthControl(480, 0, 1)],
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
    drum_score = SyntheticScore(
        tracks=[SynthTrack(is_drum=True, program=0, notes=[SynthNote(0, 480, 69, 100)])]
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
    melodic_score = SyntheticScore(
        tracks=[
            SynthTrack(is_drum=False, program=5, notes=[SynthNote(0, 480, 69, 100)])
        ]
    )
    with pytest.raises(ValueError, match="GM fallback"):
        fs_no_gm.render(melodic_score, tail_seconds=0.0)


# ---------------------------------------------------------------------------
# CC64 sustain, unclosed sustain tail, sample_frames, short notes, retrigger
# ---------------------------------------------------------------------------


def test_sustain_closed_and_unclosed_horizon(
    synth: FluidSynth, score: SyntheticScore
) -> None:
    # Closed CC64: release at tick 720 (0.75 s) extends horizon and holds note past 0.25 s.
    tr = score.tracks[0]
    tr.notes[0].duration = 240  # 0.25 s
    tr.controls.append(SynthControl(720, 64, 0))
    plain = synth.render(score, tail_seconds=0.5)
    # Insert press out of order to verify stable time sort.
    tr.controls.append(SynthControl(120, 64, 127))
    held = synth.render(score, tail_seconds=0.5)
    assert held.shape == (math.ceil(0.75 * SAMPLE_RATE / 64) * 64 + SAMPLE_RATE // 2, 2)
    assert np.abs(held[9500:13000]).max() > 0.01
    assert np.abs(plain[9500:13000]).max() < 0.001
    assert np.abs(held[19000:20000]).max() < 0.001

    # Unclosed CC64 >= 64 is NOT auto-released at end(): note rings through tail_seconds.
    unclosed = SyntheticScore(
        tracks=[
            SynthTrack(
                notes=[SynthNote(0, 240, 69, 100)],
                controls=[SynthControl(120, 64, 127)],
            )
        ]
    )
    ringing = synth.render(unclosed, tail_seconds=0.5)
    assert np.abs(ringing[10000:14000]).max() > 0.01


def test_sample_frames_exact_length_and_truncation(
    synth: FluidSynth, score: SyntheticScore
) -> None:
    # Exact non-block-aligned length, ignoring tail_seconds.
    cut = synth.render(score, sample_frames=100, tail_seconds=10.0)
    assert cut.shape == (100, 2)
    assert np.abs(cut).max() > 0.01

    # Events at or after sample_frames do not sound.
    late = SyntheticScore(
        ttype=SYMUSIC_TTYPE_SECOND,
        tracks=[SynthTrack(notes=[SynthNote(0.5, 0.5, 69, 100)])],
    )
    early_cut = synth.render(late, sample_frames=1024)
    assert early_cut.shape == (1024, 2)
    assert np.abs(early_cut).max() == 0.0

    # Empty score: 0 frames without sample_frames, N silent frames with sample_frames.
    empty = SyntheticScore()
    assert synth.render(empty, channels=2).shape == (0, 2)
    assert synth.render(empty, channels=1).shape == (0, 1)
    silent = synth.render(empty, channels=1, sample_frames=250)
    assert silent.shape == (250, 1)
    assert np.all(silent == 0.0)
    assert synth.render(score, sample_frames=0).shape == (0, 2)


def test_short_note_gets_one_block_and_retrigger(synth: FluidSynth) -> None:
    short = SyntheticScore(
        ttype=SYMUSIC_TTYPE_SECOND,
        tracks=[SynthTrack(notes=[SynthNote(0.0, 0.00001, 69, 100)])],
    )
    audio = synth.render(short, tail_seconds=0.0)
    assert audio.shape == (64, 2)
    assert np.abs(audio).max() > 0.0

    retrig = SyntheticScore(
        tracks=[
            SynthTrack(notes=[SynthNote(0, 480, 69, 100), SynthNote(240, 480, 69, 100)])
        ]
    )
    out = synth.render(retrig)
    assert np.abs(out[13000:15000]).max() > 0.01
    assert np.abs(out[19000:20000]).max() < 0.001


# ---------------------------------------------------------------------------
# PyCapsule protocol, lifetime, GIL release concurrency, and error contracts
# ---------------------------------------------------------------------------


def test_pycapsule_protocol_and_lifecycle(
    synth: FluidSynth, score: SyntheticScore
) -> None:
    # Raw PyCapsule works directly and consumes the capsule once.
    before = len(_RELEASE_LOG)
    cap = score.make_capsule()
    audio = synth.render(cap, tail_seconds=0.0)
    assert audio.shape == (11072, 2)
    assert len(_RELEASE_LOG) == before + 1

    # Double consume raises ValueError.
    with pytest.raises(ValueError, match="already been consumed"):
        synth.render(cap, tail_seconds=0.0)

    # Wrong capsule name raises ValueError and leaves capsule unconsumed for destructor.
    bad_name = score.make_capsule(capsule_name=b"other_capsule")
    with pytest.raises(ValueError, match="symusic_c_score"):
        synth.render(bad_name)
    del bad_name

    # Header mismatch leaves capsule unconsumed so producer destructor frees it cleanly.
    bad_ver = score.make_capsule(abi_version=99)
    with pytest.raises(ValueError, match="abi_version"):
        synth.render(bad_ver)
    assert _py_capsule_get_name_raw(id(bad_ver)) == b"symusic_c_score"
    del bad_ver

    # Borrowed (release == NULL) capsule rejected.
    borrowed = score.make_capsule(owned=False)
    with pytest.raises(ValueError, match="release != NULL"):
        synth.render(borrowed)
    del borrowed

    # Non-protocol object raises TypeError.
    with pytest.raises(TypeError, match="__symusic_c_score__"):
        synth.render(12345)


def test_concurrent_python_renders_release_gil(
    synth: FluidSynth, score: SyntheticScore
) -> None:
    expected = synth.render(score, tail_seconds=0.25)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        futures = [
            pool.submit(synth.render, score, tail_seconds=0.25) for _ in range(8)
        ]
        for fut in futures:
            np.testing.assert_array_equal(fut.result(), expected)


def test_strict_numeric_and_type_validation(
    soundfont: Path, synth: FluidSynth, score: SyntheticScore
) -> None:
    # Final class cannot be subclassed.
    with pytest.raises(TypeError):
        type("SubSynth", (FluidSynth,), {})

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
    soundfont: Path, score: SyntheticScore, tmp_path: Path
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
from symusic_fluidsynth import FluidSynth
from pathlib import Path
# Import SyntheticScore helper isn't needed; render empty capsule via FluidSynth?
# Check non-regular file rejection cleanly without blocking.
import ctypes
class CScore(ctypes.Structure):
    _fields_ = [
        ("struct_size", ctypes.c_size_t),
        ("abi_version", ctypes.c_uint32),
        ("flags", ctypes.c_uint32),
        ("tpq", ctypes.c_int32),
        ("ttype", ctypes.c_uint8),
        ("_pad", ctypes.c_uint8 * 3),
        ("tracks", ctypes.c_void_p),
        ("track_count", ctypes.c_size_t),
        ("tempos", ctypes.c_void_p),
        ("tempo_count", ctypes.c_size_t),
        ("ts", ctypes.c_void_p),
        ("ts_count", ctypes.c_size_t),
        ("ks", ctypes.c_void_p),
        ("ks_count", ctypes.c_size_t),
        ("m_count", ctypes.c_size_t),
        ("m_tb", ctypes.c_void_p),
        ("m_data", ctypes.c_void_p),
        ("m_off", ctypes.c_void_p),
        ("release", ctypes.CFUNCTYPE(None, ctypes.c_void_p)),
        ("private_data", ctypes.c_void_p),
    ]
REL = ctypes.CFUNCTYPE(None, ctypes.c_void_p)
@REL
def noop(p): pass
s = CScore()
s.struct_size = ctypes.sizeof(CScore)
s.abi_version = 1
s.tpq = 480
s.release = noop
cap_new = ctypes.pythonapi.PyCapsule_New
cap_new.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_void_p]
cap_new.restype = ctypes.py_object
cap = cap_new(ctypes.addressof(s), b"symusic_c_score", None)
path = sys.argv[1]
try:
    FluidSynth(path).render(cap)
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
    score: SyntheticScore,
    tmp_path: Path,
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    # Place a bogus libfluidsynth.so.3 in CWD; FluidSynth must ignore it and load system library.
    (tmp_path / "libfluidsynth.so.3").write_text("corrupt", encoding="utf-8")
    monkeypatch.chdir(tmp_path)
    fs = FluidSynth(soundfont, sample_rate=SAMPLE_RATE)
    assert fs.render(score, sample_frames=128).shape == (128, 2)
