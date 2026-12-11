"""Tests for ABC notation I/O via optional companion symusic[abc]."""

from __future__ import annotations

import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import pytest
from symusic import (
    ABCConversionWarning,
    Note,
    ParseError,
    Score,
    Tempo,
    Tick,
    TimeSignature,
    Track,
)

from tests.utils import TESTCASES_PATH

pytest.importorskip("symusic_abc")

ABC_PATHS = sorted((TESTCASES_PATH / "abc_files").glob("*.abc"))


def make_roundtrip_score() -> Score[Tick]:
    score = Score(tpq=480)
    track = Track("Roundtrip", 0, False)
    track.notes.append(Note(0, 480, 60, 96))
    track.notes.append(Note(480, 480, 62, 96))
    track.notes.append(Note(960, 960, 64, 96))
    score.tracks.append(track)
    score.tempos.append(Tempo(0, 120))
    score.time_signatures.append(TimeSignature(0, 4, 4))
    return score


def make_roundtrip_abc_text() -> str:
    return "\n".join(
        [
            "X:1",
            "T:Roundtrip",
            "M:4/4",
            "L:1/4",
            "Q:1/4=120",
            "K:C",
            "C D E F|",
            "",
        ],
    )


@pytest.mark.parametrize("abc_path", ABC_PATHS, ids=lambda path: path.name)
def test_read_abc(abc_path: Path):
    score = Score.read_abc(abc_path)

    assert len(score.tracks) > 0
    assert score.note_count() > 0


def test_read_abc_recoverable_warns_and_fatal_raises():
    path = TESTCASES_PATH / "abc_invalid" / "rising_sun_stray_coda.abc"
    with pytest.warns(ABCConversionWarning):
        recovered = Score.read_abc(path)
    assert recovered.note_count() > 0

    with pytest.raises(ParseError):
        Score.from_abc("X:1\nT:Missing key\nC|\n")


def test_write_abc_roundtrip(tmp_path: Path):
    score = make_roundtrip_score()
    output_dir = tmp_path / "abc output"
    output_dir.mkdir()
    output_path = output_dir / "round trip score.abc"

    abc_text = score.to_abc()
    assert abc_text.strip()

    score.write_abc(output_path)

    assert output_path.exists()
    assert output_path.stat().st_size > 0

    loaded = Score.read_abc(output_path)
    assert loaded.note_count() == score.note_count()
    assert len(loaded.tracks) == 1


@pytest.mark.parametrize(
    ("directory_name", "file_name"),
    [
        ("abc output", "round trip score.abc"),
        pytest.param(
            "windows shell like",
            "shell & semicolon ;.abc",
            marks=pytest.mark.skipif(
                sys.platform != "win32",
                reason="Windows-specific path",
            ),
        ),
        pytest.param(
            "shell like",
            'bad"; touch symusic-injection-probe; echo ".abc',
            marks=pytest.mark.skipif(
                sys.platform == "win32",
                reason="invalid path characters",
            ),
        ),
        ("多语言 路径", "旋律 导出.abc"),
    ],
)
def test_write_abc_roundtrip_special_paths(
    tmp_path: Path,
    directory_name: str,
    file_name: str,
):
    score = make_roundtrip_score()
    output_dir = tmp_path / directory_name
    output_dir.mkdir()
    output_path = output_dir / file_name
    injection_probe = Path.cwd() / "symusic-injection-probe"
    if injection_probe.exists():
        injection_probe.unlink()

    try:
        score.write_abc(output_path)
    finally:
        assert not injection_probe.exists()

    assert output_path.exists()
    loaded_score = Score.read_abc(output_path)
    assert loaded_score.note_count() == score.note_count()


def test_abc_conversion_is_safe_under_parallel_calls(tmp_path: Path):
    score = make_roundtrip_score()
    abc_text = make_roundtrip_abc_text()
    expected_from_abc = Score.from_abc(abc_text).note_count()

    def write_once(index: int) -> int:
        output_path = tmp_path / f"parallel {index}.abc"
        score.write_abc(output_path)
        return Score.read_abc(output_path).note_count()

    def load_once(_: int) -> int:
        return Score.from_abc(abc_text).note_count()

    with ThreadPoolExecutor(max_workers=8) as executor:
        written = list(executor.map(write_once, range(4)))
        loaded = list(executor.map(load_once, range(4)))

    assert written == [score.note_count()] * 4
    assert loaded == [expected_from_abc] * 4


ISSUE78_MIDI = TESTCASES_PATH / "issue78_dump_abc.mid"


@pytest.mark.skipif(not ISSUE78_MIDI.exists(), reason="issue78 test MIDI not found")
def test_write_abc_issue78_regression(tmp_path: Path):
    score = Score.read_midi(ISSUE78_MIDI)
    assert score.note_count() > 0

    output_path = tmp_path / "issue78.abc"
    score.write_abc(output_path)

    assert output_path.exists()
    assert output_path.stat().st_size > 0

    abc_text = score.to_abc()
    assert abc_text.strip()

    reloaded = Score.read_abc(output_path)
    assert reloaded.note_count() > 0
