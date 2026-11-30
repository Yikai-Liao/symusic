"""Test pianoroll functionality of the symusic library."""

from __future__ import annotations

import gc

import numpy as np
import pytest
from symusic import Note, Score, Track


@pytest.fixture
def simple_track():
    """Create a simple track with a few notes for testing."""
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 60, 100))
    track.notes.append(Note(480, 480, 64, 80))
    track.notes.append(Note(960, 480, 67, 60))
    track.notes.append(Note(1440, 960, 72, 100))
    return track


@pytest.fixture
def simple_score(simple_track):
    """Create a simple score with one track."""
    score = Score(tpq=480)
    score.tracks.append(simple_track)
    return score


def test_pianoroll_creation(simple_track):
    pianoroll = simple_track.pianoroll(
        modes=["frame"],
        pitch_range=(0, 128),
        encode_velocity=True,
    )

    assert pianoroll.shape == (1, 128, 2401)
    assert pianoroll[0, 60, 240] == 100
    assert pianoroll[0, 64, 720] == 80
    assert pianoroll[0, 67, 1200] == 60
    assert pianoroll[0, 72, 1920] == 100


def test_track_to_pianoroll(simple_track):
    pianoroll = simple_track.pianoroll(
        modes=["onset", "frame", "offset"],
        pitch_range=(0, 128),
        encode_velocity=True,
    )

    assert pianoroll.shape == (3, 128, 2401)

    assert pianoroll[0, 60, 0] == 100
    assert pianoroll[0, 60, 1] == 0
    assert pianoroll[0, 64, 480] == 80

    assert pianoroll[1, 60, 0] == 100
    assert pianoroll[1, 60, 240] == 100
    assert pianoroll[1, 60, 479] == 100

    assert pianoroll[2, 60, 0] == 0
    assert pianoroll[2, 60, 479] == 0
    assert pianoroll[2, 60, 480] == 100


def test_score_to_pianoroll(simple_score):
    pianoroll = simple_score.pianoroll(
        modes=["frame"],
        pitch_range=(0, 128),
        encode_velocity=True,
    )

    assert pianoroll.shape == (1, 1, 128, 2401)
    assert pianoroll[0, 0, 60, 240] == 100
    assert pianoroll[0, 0, 64, 720] == 80
    assert pianoroll[0, 0, 67, 1200] == 60
    assert pianoroll[0, 0, 72, 1920] == 100


def test_pianoroll_array_properties(simple_track):
    pianoroll = simple_track.pianoroll(
        modes=["frame"],
        encode_velocity=True,
    )

    assert isinstance(pianoroll, np.ndarray)
    assert pianoroll.dtype == np.uint8
    assert len(pianoroll.shape) == 3
    assert pianoroll[0, 60, 240] == 100
    assert pianoroll[0, 64, 720] == 80
    assert pianoroll[0, 67, 1200] == 60
    assert pianoroll[0, 72, 1920] == 100
    assert pianoroll[0, 61, 240] == 0


def test_pianoroll_with_custom_pitch_range(simple_track):
    pianoroll = simple_track.pianoroll(
        modes=["frame"],
        pitch_range=(60, 73),
        encode_velocity=True,
    )

    assert pianoroll.shape == (1, 13, 2401)
    assert pianoroll[0, 0, 240] == 100
    assert pianoroll[0, 4, 720] == 80
    assert pianoroll[0, 7, 1200] == 60
    assert pianoroll[0, 12, 1920] == 100


def test_pianoroll_binary_encoding(simple_track):
    pianoroll = simple_track.pianoroll(
        modes=["frame"],
        encode_velocity=False,
    )

    assert pianoroll[0, 60, 240] == 1
    assert pianoroll[0, 64, 720] == 1
    assert pianoroll[0, 67, 1200] == 1
    assert pianoroll[0, 72, 1920] == 1


def test_track_pianoroll_outlives_builder_scope():
    def build_pianoroll():
        track = Track("Piano", 0, False)
        track.notes.append(Note(0, 480, 60, 100))
        track.notes.append(Note(480, 480, 64, 80))
        return track.pianoroll(modes=["frame"], encode_velocity=True)

    pianoroll = build_pianoroll()
    gc.collect()

    assert pianoroll.shape == (1, 128, 961)
    assert pianoroll[0, 60, 240] == 100
    assert pianoroll[0, 64, 720] == 80


def test_score_pianoroll_outlives_builder_scope():
    def build_pianoroll():
        score = Score(tpq=480)
        track = Track("Piano", 0, False)
        track.notes.append(Note(0, 480, 60, 100))
        track.notes.append(Note(960, 240, 67, 70))
        score.tracks.append(track)
        return score.pianoroll(modes=["frame"], encode_velocity=True)

    pianoroll = build_pianoroll()
    gc.collect()

    assert pianoroll.shape == (1, 1, 128, 1201)
    assert pianoroll[0, 0, 60, 240] == 100
    assert pianoroll[0, 0, 67, 1080] == 70


@pytest.mark.parametrize("time", [-5, -(2**31)])
def test_pianoroll_rejects_negative_time(simple_track, time):
    simple_track.notes.append(Note(time, 10, 61, 80))
    with pytest.raises(ValueError, match=r"negative|pianoroll"):
        simple_track.pianoroll(modes=["frame", "onset", "offset"])

    score = Score(tpq=480)
    score.tracks.append(simple_track)
    with pytest.raises(ValueError, match=r"negative|pianoroll"):
        score.pianoroll(modes=["frame", "onset", "offset"])


def test_pianoroll_rejects_negative_note_even_outside_pitch_range(simple_track):
    """0.7 validates all notes before slicing pitch_range."""
    simple_track.notes.append(Note(-5, 10, 100, 80))
    with pytest.raises(ValueError, match=r"negative|pianoroll"):
        simple_track.pianoroll(modes=["frame"], pitch_range=(0, 90))


def test_pianoroll_negative_end_raises():
    track = Track("Neg", 0, False)
    track.notes.append(Note(-20, 5, 60, 80))
    with pytest.raises(ValueError, match=r"negative|pianoroll"):
        track.pianoroll()


def test_pianoroll_zero_duration_note(simple_track):
    simple_track.notes.append(Note(5, 0, 61, 80))
    roll = simple_track.pianoroll(
        modes=["frame", "onset", "offset"], encode_velocity=True
    )
    assert roll[0, 61].sum() == 0
    assert roll[1, 61, 5] == 80
    assert roll[2, 61, 5] == 80
