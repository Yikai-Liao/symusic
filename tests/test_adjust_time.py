from __future__ import annotations

import math
from operator import attrgetter
from typing import TYPE_CHECKING

import pytest
from symusic import Note, Score, Second, Track

from tests.utils import MIDI_PATHS_ALL

if TYPE_CHECKING:
    from pathlib import Path

# as tuples (original notes, original times, new times, expected notes)
NOTES_OG = [Note(0, 4, 72, 72), Note(4, 6, 72, 72), Note(8, 4, 72, 72)]
TEST_CASES = (
    # Only shrinks the [0,4] to [0,2]
    (
        NOTES_OG,
        [0, 4, 12],
        [0, 2, 10],
        [
            Note(0, 2, 72, 72),
            Note(2, 6, 72, 72),
            Note(6, 4, 72, 72),
        ],
    ),
    # Same as previous without the first point
    (
        NOTES_OG,
        [4, 12],
        [2, 10],
        [
            Note(2, 6, 72, 72),
            Note(6, 4, 72, 72),
        ],
    ),
    # Stretching the first section crossing the first note which will be discarded
    (
        NOTES_OG,
        [2, 12],
        [4, 14],
        [
            Note(6, 6, 72, 72),
            Note(10, 4, 72, 72),
        ],
    ),
)

# For tests on MIDIs, sections are in quarter
TIMES = (([2, 4], [1, 3]),)


@pytest.mark.parametrize("test_case", TEST_CASES)
def test_adjust_time(test_case: tuple[list[Note], list[int], list[int], list[Note]]):
    """Test the `adjust_time` method with hardcoded test cases."""
    notes_og, times_og, times_new, notes_expected = test_case
    midi = Score()
    midi.tracks.append(Track(notes=[n.copy() for n in notes_og]))
    midi_adjusted = midi.adjust_time(times_og, times_new)
    assert list(midi_adjusted.tracks[0].notes) == notes_expected


@pytest.mark.parametrize("midi_path", MIDI_PATHS_ALL, ids=attrgetter("name"))
@pytest.mark.parametrize("times", TIMES)
def test_adjust_time_midi(midi_path: Path, times: tuple[list[int], list[int]]):
    """Test the `adjust_time` method on real test MIDIs."""
    midi = Score.read_midi(midi_path)
    times_og = [time * midi.tpq for time in times[0]]
    times_new = [time * midi.tpq for time in times[1]]
    adjusted = midi.adjust_time(times_og, times_new)
    assert adjusted.tpq == midi.tpq


@pytest.mark.parametrize(
    ("times_og", "times_new"),
    [
        ([0, 10], [0]),
        ([0], [0]),
        ([10, 0], [0, 5]),
        ([0, 10], [5, 0]),
        ([0, 5, 5, 10], [0, 2, 4, 10]),
        ([0, 5, 10], [0, 5, 5]),
    ],
    ids=[
        "unequal-size",
        "one-anchor",
        "unsorted-original",
        "unsorted-new",
        "repeated-original",
        "repeated-target",
    ],
)
def test_score_adjust_time_rejects_invalid_anchors(
    times_og: list[int], times_new: list[int]
):
    score = Score(tracks=[Track(notes=[n.copy() for n in NOTES_OG])])
    with pytest.raises(ValueError, match="adjust_time"):
        score.adjust_time(times_og, times_new)


def test_score_adjust_time_rejects_non_finite_anchors():
    score = Score(ttype=Second)
    with pytest.raises(ValueError, match=r"finite|adjust_time"):
        score.adjust_time([0.0, math.nan], [0.0, 1.0])
    with pytest.raises(ValueError, match=r"finite|adjust_time"):
        score.adjust_time([0.0, 1.0], [0.0, math.inf])
