from __future__ import annotations

import subprocess
import sys

import pytest
from symusic import ParseError, Score

from tests.utils import MIDI_PATHS_ALL, TESTCASES_PATH

ISSUE_104_PATH = (
    TESTCASES_PATH / "MIDIs_corrupted" / "Issue104_Bizarre_Love_Triangle2.mid"
)
CC168_PATH = TESTCASES_PATH / "MIDIs_corrupted" / "ValueError_Control168.mid"
ABC_FIXTURE_PATH = TESTCASES_PATH / "abc_files" / "a_morning_in_summer.abc"


def build_single_track_midi(track_bytes: bytes, tpq: int = 480) -> bytes:
    header = b"MThd" + (6).to_bytes(4, "big")
    header += (0).to_bytes(2, "big")
    header += (1).to_bytes(2, "big")
    header += tpq.to_bytes(2, "big")
    track = b"MTrk" + len(track_bytes).to_bytes(4, "big") + track_bytes
    return header + track


def test_malformed_midi_default_load_is_strict():
    with pytest.raises(ParseError):
        Score.read_midi(ISSUE_104_PATH)


@pytest.mark.parametrize("overflow", ["raise", "clamp"])
def test_malformed_midi_raises_parse_error(overflow: str):
    with pytest.raises(ParseError):
        Score.read_midi(ISSUE_104_PATH, overflow=overflow)

    with pytest.raises(ParseError):
        Score.from_midi(ISSUE_104_PATH.read_bytes(), overflow=overflow)


def test_channel_overflow_clamp_recovers_data_byte():
    with pytest.raises(ParseError):
        Score.read_midi(CC168_PATH, overflow="raise")
    clamped = Score.read_midi(CC168_PATH, overflow="clamp")
    assert any(
        cc.number == 127 or cc.value == 127 for t in clamped.tracks for cc in t.controls
    )
    midi = build_single_track_midi(bytes.fromhex("00 b0 40 a8 00 ff 2f 00"))
    [track] = Score.from_midi(midi, overflow="clamp").tracks
    assert [(cc.time, cc.number, cc.value) for cc in track.controls] == [(0, 64, 127)]


def test_valid_midi_baseline_matches_clamped():
    midi_path = MIDI_PATHS_ALL[0]
    default_score = Score.read_midi(midi_path)
    clamped_score = Score.read_midi(midi_path, overflow="clamp")
    clamped_bytes = Score.from_midi(midi_path.read_bytes(), overflow="clamp")

    assert clamped_score == default_score
    assert clamped_bytes == default_score


def test_invalid_overflow_and_abc_rejects_overflow():
    with pytest.raises(ValueError, match="overflow"):
        Score.from_midi(b"", overflow="sanitize")  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        Score.read_abc(ABC_FIXTURE_PATH, overflow="clamp")  # type: ignore[call-arg]


@pytest.mark.parametrize(
    "midi_bytes",
    [
        pytest.param(
            build_single_track_midi(
                bytes(
                    [
                        0x00,
                        0xF0,
                        0x00,
                        0x00,
                        0x90,
                        0x3C,
                        0x40,
                        0x60,
                        0x80,
                        0x3C,
                        0x40,
                        0x00,
                        0xFF,
                        0x2F,
                        0x00,
                    ],
                ),
            ),
            id="zero-length-sysex",
        ),
        pytest.param(
            build_single_track_midi(
                bytes(
                    [
                        0x00,
                        0xFF,
                        0x01,
                        0x00,
                        0x00,
                        0x90,
                        0x3C,
                        0x40,
                        0x60,
                        0x80,
                        0x3C,
                        0x40,
                        0x00,
                        0xFF,
                        0x2F,
                        0x00,
                    ],
                ),
            ),
            id="zero-length-meta",
        ),
    ],
)
def test_minimidi_vlq_cursor_regressions_parse_minimal_sequences(
    midi_bytes: bytes,
):
    score = Score.from_midi(midi_bytes)

    assert score.tpq == 480
    assert len(score.tracks) == 1
    assert score.note_count() == 1


def test_minimidi_unknown_status_raises_parse_error():
    midi_bytes = build_single_track_midi(bytes([0x00, 0xF4, 0x00, 0xFF, 0x2F, 0x00]))

    with pytest.raises(ParseError):
        Score.from_midi(midi_bytes)


def test_midi_clamps_pitch_bend_bytes_before_combining():
    body = bytes.fromhex("00 90 3c 40 00 e0 ff 01 01 80 3c 40 00 ff 2f 00")
    data = build_single_track_midi(body)
    with pytest.raises(ParseError):
        Score.from_midi(data)
    score = Score.from_midi(data, overflow="clamp")
    assert score.tracks[0].pitch_bends[0].value == 255 - 8192


def test_channel_sustain_release_stays_with_the_press_after_program_change():
    body = bytes.fromhex(
        "00 90 3c 40 00 b0 40 40 01 80 3c 40 "
        "00 c0 01 00 90 3e 40 01 b0 40 3f 01 80 3e 40 00 ff 2f 00"
    )
    first, second = Score.from_midi(build_single_track_midi(body)).tracks
    assert (first.program, second.program) == (0, 1)
    assert [(cc.time, cc.value) for cc in first.controls] == [(0, 64), (2, 63)]
    assert not second.controls
    assert [(pedal.time, pedal.duration) for pedal in first.pedals()] == [(0, 2)]


def test_malformed_midi_raises_in_subprocess():
    script = f"""
from pathlib import Path
from symusic import ParseError, Score

path = Path({str(ISSUE_104_PATH)!r})
try:
    Score.read_midi(path)
except ParseError:
    raise SystemExit(0)
raise SystemExit(1)
"""
    result = subprocess.run(
        [sys.executable, "-c", script],
        check=False,
        capture_output=True,
        text=True,
    )

    assert result.returncode == 0, result.stderr or result.stdout
