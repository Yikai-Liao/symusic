"""
Test operations for manipulating music data.

These tests verify that operations like filtering, transforming, and adjusting
MIDI data work correctly.
"""

from __future__ import annotations

import copy

import pytest
from symusic import Note, Quarter, Score, Second, Tempo, Tick, TimeSignature, Track


@pytest.fixture
def complex_score():
    """Create a more complex score for testing."""
    score = Score(tpq=480)

    piano = Track("Piano", 0, False)
    piano.notes.append(Note(0, 480, 60, 100))
    piano.notes.append(Note(480, 480, 64, 80))
    piano.notes.append(Note(960, 480, 67, 60))
    piano.notes.append(Note(1440, 960, 72, 100))

    bass = Track("Bass", 32, False)
    bass.notes.append(Note(0, 960, 36, 100))
    bass.notes.append(Note(960, 960, 43, 80))
    bass.notes.append(Note(1920, 480, 36, 100))

    drums = Track("Drums", 0, True)
    drums.notes.append(Note(0, 240, 36, 100))
    drums.notes.append(Note(480, 240, 38, 80))
    drums.notes.append(Note(960, 240, 42, 60))
    drums.notes.append(Note(1440, 240, 46, 100))
    drums.notes.append(Note(1920, 240, 49, 80))

    score.tracks.append(piano)
    score.tracks.append(bass)
    score.tracks.append(drums)

    score.tempos.append(Tempo(0, 120))
    score.tempos.append(Tempo(1920, 100))
    score.time_signatures.append(TimeSignature(0, 4, 4))

    return score


def test_filter_by_pitch_range():
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 36, 80))
    track.notes.append(Note(480, 480, 48, 80))
    track.notes.append(Note(960, 480, 60, 80))
    track.notes.append(Note(1440, 480, 72, 80))
    track.notes.append(Note(1920, 480, 84, 80))

    filtered_track = Track("Piano", 0, False)
    filtered_track.notes = track.notes.filtered(lambda n: 48 <= n.pitch < 72)

    assert len(filtered_track.notes) == 2
    assert filtered_track.notes[0].pitch == 48
    assert filtered_track.notes[1].pitch == 60


def test_filter_by_velocity_range():
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 60, 20))
    track.notes.append(Note(480, 480, 60, 50))
    track.notes.append(Note(960, 480, 60, 80))
    track.notes.append(Note(1440, 480, 60, 110))

    filtered_track = Track("Piano", 0, False)
    filtered_track.notes = track.notes.filtered(lambda n: 40 <= n.velocity <= 90)

    assert len(filtered_track.notes) == 2
    assert filtered_track.notes[0].velocity == 50
    assert filtered_track.notes[1].velocity == 80


def test_filter_by_time_range():
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 60, 80))
    track.notes.append(Note(480, 480, 62, 80))
    track.notes.append(Note(960, 480, 64, 80))
    track.notes.append(Note(1440, 480, 65, 80))

    filtered_track = Track("Piano", 0, False)
    filtered_track.notes = track.notes.filtered(lambda n: 400 <= n.time <= 1200)

    assert len(filtered_track.notes) == 2
    assert filtered_track.notes[0].time == 480
    assert filtered_track.notes[1].time == 960


def test_score_filter(complex_score):
    score = copy.deepcopy(complex_score)
    filtered_score = Score(tpq=score.tpq)
    filtered_score.tempos = score.tempos
    filtered_score.time_signatures = score.time_signatures

    for track in score.tracks:
        filtered_track = Track(track.name, track.program, track.is_drum)
        filtered_track.notes = track.notes.filtered(lambda n: n.pitch >= 60)
        filtered_score.tracks.append(filtered_track)

    total_notes = sum(len(track.notes) for track in filtered_score.tracks)
    assert total_notes < 12


def test_adjust_velocities():
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 60, 64))
    track.notes.append(Note(480, 480, 62, 64))

    adjusted_track = Track("Piano", 0, False)
    for note in track.notes:
        new_velocity = min(127, int(note.velocity * 1.5))
        adjusted_track.notes.append(
            Note(note.time, note.duration, note.pitch, new_velocity)
        )

    assert adjusted_track.notes[0].velocity == 96
    assert adjusted_track.notes[1].velocity == 96


def test_quantize_timing():
    track = Track("Piano", 0, False)
    track.notes.append(Note(10, 230, 60, 80))
    track.notes.append(Note(485, 230, 62, 80))
    track.notes.append(Note(1005, 230, 64, 80))

    quantized_track = Track("Piano", 0, False)
    grid_size = 480
    for note in track.notes:
        quantized_time = round(note.time / grid_size) * grid_size
        quantized_track.notes.append(
            Note(quantized_time, note.duration, note.pitch, note.velocity)
        )

    assert quantized_track.notes[0].time == 0
    assert quantized_track.notes[1].time == 480
    assert quantized_track.notes[2].time == 960


def test_adjust_tempo(complex_score):
    score = copy.deepcopy(complex_score)
    adjusted_score = copy.deepcopy(score)

    adjusted_score.tempos = [Tempo(tempo.time, tempo.qpm * 2) for tempo in score.tempos]

    assert adjusted_score.tempos[0].qpm == 240
    assert adjusted_score.tempos[1].qpm == 200


def test_transpose_notes():
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 60, 80))
    track.notes.append(Note(0, 480, 64, 80))
    track.notes.append(Note(0, 480, 67, 80))

    transposed_track = track.copy()
    assert transposed_track.shift_pitch(7) is None

    assert transposed_track.notes[0].pitch == 67
    assert transposed_track.notes[1].pitch == 71
    assert transposed_track.notes[2].pitch == 74
    assert track.notes[0].pitch == 60


def test_invert_notes():
    track = Track("Piano", 0, False)
    track.notes.append(Note(0, 480, 60, 80))
    track.notes.append(Note(0, 480, 64, 80))
    track.notes.append(Note(0, 480, 67, 80))

    inverted_track = Track("Piano", 0, False)
    center_pitch = 60
    for note in track.notes:
        inverted_pitch = 2 * center_pitch - note.pitch
        inverted_track.notes.append(
            Note(note.time, note.duration, inverted_pitch, note.velocity)
        )

    assert inverted_track.notes[0].pitch == 60
    assert inverted_track.notes[1].pitch == 56
    assert inverted_track.notes[2].pitch == 53


@pytest.mark.parametrize("ttype", [Tick, Quarter, Second])
def test_clip_keeps_global_events_in_effect_at_start(ttype):
    score = Score(tpq=480)
    score.tempos.append(Tempo(0, 120.0))
    score.time_signatures.append(TimeSignature(0, 3, 4))
    score.tempos.append(Tempo(960, 90.0))
    score = score.to(ttype)
    tempo_change = score.tempos[1].time

    at_zero = score.clip(0, tempo_change)
    assert [t.time for t in at_zero.tempos] == [0]
    assert [ts.time for ts in at_zero.time_signatures] == [0]

    start = tempo_change // 2 if ttype is Tick else tempo_change / 2
    later = score.clip(start, score.end() + 1)
    assert [t.time for t in later.tempos] == [start, tempo_change]
    assert later.tempos[0].qpm == pytest.approx(120.0)
    assert [(ts.time, ts.numerator) for ts in later.time_signatures] == [(start, 3)]


@pytest.mark.parametrize("ttype", [Tick, Quarter, Second])
def test_event_shift_time(ttype):
    note = Note(10, 5, 60, 100, ttype=ttype)
    tempo = Tempo(10, 120.0, ttype=ttype)
    for event in (note, tempo):
        assert event.shift_time(4) is None
        assert event.time == 14
