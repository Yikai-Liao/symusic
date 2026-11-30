"""Tests for 0.7 clip(start, end, *, head=..., tail=...) replacing legacy trim()."""

from symusic import EventList, Note, Quarter, Track


def test_clip_head_keep_tail_cut():
    track = Track(
        notes=[
            Note(0.0, 1.0, 72, 100, ttype=Quarter),
            Note(0.0, 3.0, 72, 100, ttype=Quarter),
            Note(1.0, 1.0, 72, 100, ttype=Quarter),
            Note(1.0, 2.0, 72, 100, ttype=Quarter),
            Note(2.91, 1.11, 72, 100, ttype=Quarter),
            Note(2.0, 3.0, 72, 100, ttype=Quarter),
            Note(4.0, 1.0, 72, 100, ttype=Quarter),
        ],
        ttype=Quarter,
    )

    clipped = track.clip(1.0, 3.0, head="keep", tail="cut")
    # Overlap filtering (>= 0.1) is explicit in 0.7:
    clipped.notes = clipped.notes.filtered(
        lambda n: min(n.end, 3.0) - max(n.time, 1.0) >= 0.1
    )
    expected = EventList(
        Note,
        [
            Note(0.0, 3.0, 72, 100, ttype=Quarter),
            Note(1.0, 1.0, 72, 100, ttype=Quarter),
            Note(1.0, 2.0, 72, 100, ttype=Quarter),
            Note(2.0, 1.0, 72, 100, ttype=Quarter),
        ],
        ttype=Quarter,
    )
    assert clipped.notes == expected


def test_clip_head_and_tail_modes():
    track = Track(
        notes=[
            Note(0.0, 1.0, 60, 80, ttype=Quarter),  # touches start -> dropped
            Note(0.5, 1.0, 62, 80, ttype=Quarter),  # crosses start
            Note(1.5, 1.0, 64, 80, ttype=Quarter),  # wholly inside
            Note(2.5, 1.0, 67, 80, ttype=Quarter),  # crosses end
            Note(3.0, 1.0, 69, 80, ttype=Quarter),  # touches end -> dropped
        ],
        ttype=Quarter,
    )

    # Default: head="drop", tail="keep"
    assert [n.pitch for n in track.clip(1.0, 3.0).notes] == [64, 67]
    # Wholly inside: head="drop", tail="drop"
    assert [n.pitch for n in track.clip(1.0, 3.0, tail="drop").notes] == [64]
    # Cut both ends
    both_cut = track.clip(1.0, 3.0, head="cut", tail="cut")
    assert [(n.pitch, n.time, n.duration) for n in both_cut.notes] == [
        (62, 1.0, 0.5),
        (64, 1.5, 1.0),
        (67, 2.5, 0.5),
    ]
