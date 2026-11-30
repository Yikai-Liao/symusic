from symusic import Note, Score, Track


def test_filter_notes():
    track = Track(notes=[Note(0, 4, 72, 72), Note(4, 6, 72, 72), Note(8, 4, 72, 72)])

    notes1 = track.notes.filtered(lambda n: n.time < 6)
    assert list(notes1) == [Note(0, 4, 72, 72), Note(4, 6, 72, 72)]
    assert list(track.notes) == [
        Note(0, 4, 72, 72),
        Note(4, 6, 72, 72),
        Note(8, 4, 72, 72),
    ]

    # filtered() shares handles with the source list
    notes1[0].pitch = 74
    assert track.notes[0].pitch == 74
    notes1[0].pitch = 72

    track.notes[:] = track.notes.filtered(lambda n: n.time > 6)
    assert list(track.notes) == [Note(8, 4, 72, 72)]


def test_filter_tracks():
    t_a = Track(name="A")
    t_b = Track(name="B")
    t_c = Track(name="C")
    score = Score()
    score.tracks.extend([t_a, t_b, t_c])

    tracks1 = score.tracks.filtered(lambda t: t.name in {"A", "C"})
    assert list(tracks1) == [t_a, t_c]
    assert list(score.tracks) == [t_a, t_b, t_c]

    score.tracks[:] = tracks1
    assert list(score.tracks) == [t_a, t_c]
