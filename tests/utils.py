"""Utils methods for tests."""

from __future__ import annotations

from pathlib import Path
from typing import TYPE_CHECKING

from symusic import Score, Track, TrackList

if TYPE_CHECKING:
    from collections.abc import Sequence

HERE = Path(__file__).parent

TESTCASES_PATH = HERE / "testcases"
MIDI_PATHS_ONE_TRACK = sorted((TESTCASES_PATH / "One_track_MIDIs").rglob("*.mid"))
MIDI_PATHS_MULTITRACK = sorted((TESTCASES_PATH / "Multitrack_MIDIs").rglob("*.mid"))
MIDI_PATHS_CORRUPTED = sorted((TESTCASES_PATH / "MIDIs_corrupted").rglob("*.mid"))
MIDI_PATHS_ALL = MIDI_PATHS_ONE_TRACK + MIDI_PATHS_MULTITRACK


def merge_tracks(
    tracks: list[Track] | TrackList | Score,
    effects: bool = True,
) -> Track:
    """Merge several symusic.Track objects into the first track."""
    tracks_ = tracks.tracks if isinstance(tracks, Score) else tracks

    tracks_[0].name += "".join([" / " + t.name for t in tracks_[1:]])

    notes_sum = []
    for track in tracks_:
        notes_sum += list(track.notes)
    tracks_[0].notes = notes_sum
    tracks_[0].notes.sort()
    if effects:
        cc_sum, pb_sum = [], []
        for track in tracks_:
            cc_sum += list(track.controls)
            pb_sum += list(track.pitch_bends)
        tracks_[0].controls = cc_sum
        tracks_[0].controls.sort()
        tracks_[0].pitch_bends = pb_sum
        tracks_[0].pitch_bends.sort()

    if isinstance(tracks, Score):
        tracks.tracks = [tracks_[0]]
    else:
        for _ in range(1, len(tracks)):
            del tracks[1]
        tracks[0] = tracks_[0]
    return tracks_[0]


def merge_scores(scores: Sequence[Score]) -> Score:
    """Merge a sequence of symusic.Score objects into one."""
    if not all(score.tpq == scores[0].tpq for score in scores):
        msg = (
            "Some `Score`s have different time divisions (`tpq`). They must be all "
            "identical in order to merge the `Score`s."
        )
        raise ValueError(msg)

    score = Score(tpq=scores[0].tpq, ttype=scores[0].ttype)
    for score_split in scores:
        score.tracks.extend(score_split.tracks)
        score.tempos.extend(score_split.tempos)
        score.time_signatures.extend(score_split.time_signatures)
        score.key_signatures.extend(score_split.key_signatures)
        score.markers.extend(score_split.markers)

    return score


def concat_scores(scores: Sequence[Score], end_ticks: Sequence[int]) -> Score:
    """Concatenate a sequence of symusic.Score objects."""
    if not all(score.tpq == scores[0].tpq for score in scores):
        err_msg = "The provided scores do not have all the same time division."
        raise ValueError(err_msg)
    if not len(end_ticks) >= len(scores) - 1:
        err = f"Missing end values: got {len(end_ticks)}, expected {len(scores) - 1}."
        raise ValueError(err)

    score_concat = Score(tpq=scores[0].tpq, ttype=scores[0].ttype)
    score_concat.tracks = [track.copy() for track in scores[0].tracks]

    for mi in range(len(scores)):
        score = scores[mi].copy()
        if mi > 0:
            score.shift_time(end_ticks[mi - 1])

        score_concat.tempos.extend(score.tempos)
        score_concat.time_signatures.extend(score.time_signatures)
        score_concat.key_signatures.extend(score.key_signatures)
        score_concat.markers.extend(score.markers)

        if mi == 0:
            continue
        for ti, track in enumerate(score.tracks):
            score_concat.tracks[ti].notes.extend(track.notes)
            score_concat.tracks[ti].controls.extend(track.controls)
            score_concat.tracks[ti].pitch_bends.extend(track.pitch_bends)
            score_concat.tracks[ti].lyrics.extend(track.lyrics)

    return score_concat
