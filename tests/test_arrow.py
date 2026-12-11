from __future__ import annotations

import ctypes
from typing import Any

import pytest
from symusic import (
    ControlChange,
    EventList,
    KeySignature,
    Note,
    Pedal,
    PitchBend,
    Quarter,
    Score,
    Second,
    Tempo,
    TextEvent,
    Tick,
    TimeSignature,
    Track,
)


def _capsule_name(cap: object) -> str:
    if not hasattr(ctypes, "pythonapi"):
        return repr(cap).split('"')[1]
    get_name = ctypes.pythonapi.PyCapsule_GetName
    get_name.argtypes = [ctypes.py_object]
    get_name.restype = ctypes.c_char_p
    raw = get_name(cap)
    return raw.decode("utf-8") if raw is not None else ""


class _ArrayOnlyAdapter:
    """Adapter exposing only __arrow_c_array__ to exercise the single-batch import path."""

    def __init__(self, source: Any) -> None:
        self._source = source

    def __arrow_c_array__(
        self, requested_schema: object = None
    ) -> tuple[object, object]:
        return self._source.__arrow_c_array__(requested_schema=requested_schema)


@pytest.mark.parametrize("ttype", [Tick, Quarter, Second])
def test_event_list_arrow_pycapsule_self_roundtrip_all_events(ttype: Any) -> None:
    def t(v: int) -> int | float:
        return v if ttype is Tick else float(v) * 0.25

    cases: list[tuple[Any, list[Any]]] = [
        (
            Note,
            [
                Note(t(0), t(4), 60, 90, ttype=ttype),
                Note(t(4), t(2), 64, 80, ttype=ttype),
                Note(t(8), t(0), 67, 0, ttype=ttype),
            ],
        ),
        (
            Pedal,
            [
                Pedal(t(0), t(8), ttype=ttype),
                Pedal(t(12), t(4), ttype=ttype),
            ],
        ),
        (
            ControlChange,
            [
                ControlChange(t(0), 64, 127, ttype=ttype),
                ControlChange(t(4), 64, 0, ttype=ttype),
            ],
        ),
        (
            PitchBend,
            [
                PitchBend(t(0), -8192, ttype=ttype),
                PitchBend(t(2), 0, ttype=ttype),
                PitchBend(t(4), 8191, ttype=ttype),
            ],
        ),
        (
            TimeSignature,
            [
                TimeSignature(t(0), 4, 4, ttype=ttype),
                TimeSignature(t(16), 6, 8, ttype=ttype),
            ],
        ),
        (
            KeySignature,
            [
                KeySignature(t(i), (i % 15) - 7, minor=(i % 3 == 1), ttype=ttype)
                for i in range(11)
            ],
        ),
        (
            Tempo,
            [
                Tempo(t(0), mspq=500_000, ttype=ttype),
                Tempo(t(8), mspq=400_000, ttype=ttype),
            ],
        ),
        (
            TextEvent,
            [
                TextEvent(t(0), "", ttype=ttype),
                TextEvent(t(2), "Allegro", ttype=ttype),
                TextEvent(t(4), "乐章一", ttype=ttype),
                TextEvent(
                    t(8), "🎼🎵 long utf-8 marker text over twelve bytes", ttype=ttype
                ),
            ],
        ),
    ]

    for cls, items in cases:
        ev_list = EventList(cls, items, ttype=ttype)
        schema_cap, array_cap = ev_list.__arrow_c_array__()
        assert _capsule_name(schema_cap) == "arrow_schema"
        assert _capsule_name(array_cap) == "arrow_array"
        stream_cap = ev_list.__arrow_c_stream__()
        assert _capsule_name(stream_cap) == "arrow_array_stream"

        restored = EventList.from_arrow(cls, ev_list)
        assert restored.ttype is ttype
        assert restored == ev_list

        restored_arr = EventList.from_arrow(
            cls, _ArrayOnlyAdapter(ev_list), ttype=ttype
        )
        assert restored_arr.ttype is ttype
        assert restored_arr == ev_list

        empty_list = EventList(cls, ttype=ttype)
        restored_empty = EventList.from_arrow(cls, empty_list)
        assert restored_empty.ttype is ttype
        assert len(restored_empty) == 0


@pytest.mark.parametrize("ttype", [Tick, Quarter, Second])
def test_score_nested_arrow_pycapsule_roundtrip_and_unit_conversion(ttype: Any) -> None:
    def t(v: int) -> int | float:
        return v if ttype is Tick else float(v) * 0.5

    score = Score(
        tpq=480,
        ttype=ttype,
        tempos=[Tempo(t(0), mspq=500_000, ttype=ttype)],
        time_signatures=[TimeSignature(t(0), 3, 4, ttype=ttype)],
        key_signatures=[KeySignature(t(0), -2, minor=True, ttype=ttype)],
        markers=[TextEvent(t(0), "Intro 乐章", ttype=ttype)],
        tracks=[
            Track(
                name="Piano",
                program=0,
                is_drum=False,
                notes=[Note(t(0), t(4), 60, 95, ttype=ttype)],
                controls=[ControlChange(t(0), 64, 127, ttype=ttype)],
                pitch_bends=[PitchBend(t(2), 512, ttype=ttype)],
                lyrics=[TextEvent(t(0), "la", ttype=ttype)],
                ttype=ttype,
            ),
            Track(
                name="Drums",
                program=0,
                is_drum=True,
                notes=[Note(t(2), t(1), 36, 110, ttype=ttype)],
                ttype=ttype,
            ),
        ],
    )
    s_cap, a_cap = score.__arrow_c_array__()
    assert _capsule_name(s_cap) == "arrow_schema"
    assert _capsule_name(a_cap) == "arrow_array"

    restored = Score.from_arrow(score)
    assert restored.ttype is ttype
    assert restored == score

    restored_arr = Score.from_arrow(_ArrayOnlyAdapter(score))
    assert restored_arr.ttype is ttype
    assert restored_arr == score

    as_second = Score.from_arrow(score, ttype=Second)
    assert as_second.ttype is Second
    assert as_second == score.to(Second)


def test_arrow_requested_schema_raises_not_implemented() -> None:
    notes = EventList(Note, [Note(0, 480, 60, 80)])
    with pytest.raises(NotImplementedError):
        notes.__arrow_c_array__(requested_schema=object())
    with pytest.raises(NotImplementedError):
        notes.__arrow_c_stream__(requested_schema=object())

    score = Score(tracks=[Track(notes=[Note(0, 480, 60, 80)])])
    with pytest.raises(NotImplementedError):
        score.__arrow_c_array__(requested_schema=object())
    with pytest.raises(NotImplementedError):
        score.__arrow_c_stream__(requested_schema=object())
    view = score.notes_arrow()
    with pytest.raises(NotImplementedError):
        view.__arrow_c_array__(requested_schema=object())
    with pytest.raises(NotImplementedError):
        view.__arrow_c_stream__(requested_schema=object())


def test_from_arrow_rejects_non_arrow_object() -> None:
    with pytest.raises(TypeError, match=r"__arrow_c_stream__|__arrow_c_array__"):
        EventList.from_arrow(Note, {"time": [0]})
    with pytest.raises(TypeError, match=r"__arrow_c_stream__|__arrow_c_array__"):
        Score.from_arrow({"tpq": [480]})


def test_pyarrow_table_slices_parquet_and_validation(tmp_path: Any) -> None:
    pa = pytest.importorskip("pyarrow")
    pq = pytest.importorskip("pyarrow.parquet")

    notes = EventList(
        Note,
        [
            Note(0, 480, 60, 90),
            Note(240, 240, 64, 85),
            Note(480, 960, 67, 100),
            Note(960, 120, 72, 70),
        ],
    )
    table = pa.table(notes)
    assert table.column_names == ["time", "duration", "pitch", "velocity"]
    assert table.num_rows == 4

    sliced = table.slice(1, 2).select(["velocity", "pitch", "duration", "time"])
    restored_slice = EventList.from_arrow(Note, sliced)
    assert restored_slice.ttype is Tick
    assert list(restored_slice) == list(notes)[1:3]

    multi_batch = pa.Table.from_batches(
        [pa.record_batch(notes[:2]), pa.record_batch(notes[2:])]
    )
    assert EventList.from_arrow(Note, multi_batch) == notes

    pq_file = tmp_path / "notes.parquet"
    pq.write_table(table, pq_file)
    from_pq = EventList.from_arrow(Note, pq.read_table(pq_file))
    assert from_pq == notes

    score_a = Score(
        tpq=480,
        tracks=[
            Track(name="Piano", program=0, is_drum=False, notes=[Note(0, 240, 60, 90)]),
            Track(
                name="Drums", program=0, is_drum=True, notes=[Note(120, 60, 36, 110)]
            ),
        ],
    )
    score_b = Score(
        tpq=960,
        markers=[TextEvent(0, "Coda")],
        tracks=[Track(name="Strings", program=48, notes=[Note(480, 480, 67, 80)])],
    )
    corpus_tbl = pa.concat_tables([pa.table(score_a), pa.table(score_b)])
    corpus_pq = tmp_path / "corpus.parquet"
    pq.write_table(corpus_tbl, corpus_pq)
    reloaded_corpus = pq.read_table(corpus_pq)
    assert Score.from_arrow(reloaded_corpus.slice(0, 1)) == score_a
    assert Score.from_arrow(reloaded_corpus.slice(1, 1)) == score_b
    with pytest.raises(ValueError, match="1-row"):
        Score.from_arrow(reloaded_corpus)

    score_tbl = pa.table(score_a.notes_arrow())
    assert score_tbl.column_names == [
        "track_index",
        "program",
        "is_drum",
        "channel",
        "time",
        "duration",
        "pitch",
        "velocity",
    ]
    assert score_tbl.to_pydict() == {
        "track_index": [0, 1],
        "program": [0, 0],
        "is_drum": [False, True],
        "channel": [None, None],
        "time": [0, 120],
        "duration": [240, 60],
        "pitch": [60, 36],
        "velocity": [90, 110],
    }

    null_tbl = pa.table(
        {
            "time": [0, 100],
            "duration": [50, 50],
            "pitch": [60, None],
            "velocity": [80, 80],
        }
    )
    with pytest.raises(ValueError, match="null"):
        EventList.from_arrow(Note, null_tbl, ttype=Tick)
    with pytest.raises(ValueError, match="null"):
        EventList.from_arrow(Note, null_tbl.slice(1, 1), ttype=Tick)
    assert len(EventList.from_arrow(Note, null_tbl.slice(0, 1), ttype=Tick)) == 1

    bad_pitch = pa.table(
        {"time": [0], "duration": [50], "pitch": [128], "velocity": [80]}
    )
    with pytest.raises(ValueError, match="pitch"):
        EventList.from_arrow(Note, bad_pitch, ttype=Tick)

    bad_dur = pa.table({"time": [0], "duration": [-5], "pitch": [60], "velocity": [80]})
    with pytest.raises(ValueError, match="duration"):
        EventList.from_arrow(Note, bad_dur, ttype=Tick)

    ambiguous_float = pa.table(
        {"time": [0.0], "duration": [0.5], "pitch": [60], "velocity": [80]}
    )
    with pytest.raises(ValueError, match=r"Quarter|Second"):
        EventList.from_arrow(Note, ambiguous_float)
    resolved_sec = EventList.from_arrow(Note, ambiguous_float, ttype=Second)
    assert resolved_sec.ttype is Second
    assert len(resolved_sec) == 1


def test_polars_and_duckdb_interoperability() -> None:
    pl = pytest.importorskip("polars")
    pa = pytest.importorskip("pyarrow")

    markers = EventList(
        TextEvent,
        [
            TextEvent(0.0, "intro", ttype=Second),
            TextEvent(
                1.5,
                "chorus — UTF-8 string longer than twelve inline bytes 🎶",
                ttype=Second,
            ),
        ],
        ttype=Second,
    )
    df_markers = pl.from_arrow(pa.table(markers))
    assert isinstance(df_markers, pl.DataFrame)
    assert df_markers.columns == ["time", "text"]
    restored_markers = EventList.from_arrow(TextEvent, df_markers, ttype=Second)
    assert restored_markers == markers

    score = Score(
        tpq=480,
        tracks=[
            Track(
                name="Lead",
                program=80,
                is_drum=False,
                notes=[Note(0, 240, 60, 90), Note(240, 240, 64, 100)],
            ),
            Track(
                name="Kit",
                program=0,
                is_drum=True,
                notes=[Note(0, 120, 36, 115)],
            ),
        ],
    )
    df_notes = pl.DataFrame(score.notes_arrow())
    transposed = df_notes.filter(~pl.col("is_drum")).select(
        pl.col("time"),
        pl.col("duration"),
        (pl.col("pitch").cast(pl.Int16) + 12).alias("pitch"),
        pl.col("velocity"),
    )
    octave_up = EventList.from_arrow(Note, transposed, ttype=Tick)
    assert list(octave_up) == [Note(0, 240, 72, 90), Note(240, 240, 76, 100)]

    duckdb = pytest.importorskip("duckdb")
    with duckdb.connect() as con:
        con.register("score_notes", score.notes_arrow())
        rel = con.sql(
            """
            SELECT time, duration, pitch + 7 AS pitch, velocity
            FROM score_notes
            WHERE NOT is_drum
            ORDER BY time
            """
        )
        fifth_up = EventList.from_arrow(Note, rel, ttype=Tick)
    assert list(fifth_up) == [Note(0, 240, 67, 90), Note(240, 240, 71, 100)]


def test_arrow_rejects_dictionary_encoded_columns() -> None:
    pa = pytest.importorskip("pyarrow")

    dict_pitch = pa.DictionaryArray.from_arrays(
        pa.array([0], type=pa.int8()), pa.array([60], type=pa.int8())
    )
    tbl = pa.table(
        {
            "time": pa.array([0], type=pa.int32()),
            "duration": pa.array([120], type=pa.int32()),
            "pitch": dict_pitch,
            "velocity": pa.array([96], type=pa.int8()),
        }
    )
    with pytest.raises(ValueError, match="Dictionary-encoded"):
        EventList.from_arrow(Note, tbl)

    dict_text = pa.DictionaryArray.from_arrays(
        pa.array([0], type=pa.int32()), pa.array(["chorus"], type=pa.string())
    )
    text_tbl = pa.table({"time": pa.array([0], type=pa.int32()), "text": dict_text})
    with pytest.raises(ValueError, match="Dictionary-encoded"):
        EventList.from_arrow(TextEvent, text_tbl)

    score = Score(tpq=480)
    score.tracks.append(Track(name="Piano", program=12, is_drum=False))
    score_tbl = pa.table(score)
    dict_tpq = pa.DictionaryArray.from_arrays(
        pa.array([0], type=pa.int32()), pa.array([480], type=pa.int32())
    )
    bad_score_tbl = score_tbl.set_column(0, "tpq", dict_tpq)
    with pytest.raises(ValueError, match="Dictionary-encoded"):
        Score.from_arrow(bad_score_tbl)


def test_track_channel_midi_arrow_pickle_and_invariants() -> None:
    import copy
    import pickle

    pa = pytest.importorskip("pyarrow")

    t_auto = Track(name="Auto", program=0, notes=[Note(0, 240, 60, 90)])
    t_ch0 = Track(name="Ch0", program=24, notes=[Note(0, 240, 64, 90)], channel=0)
    t_ch7 = Track(name="Ch7", program=40, notes=[Note(0, 240, 67, 90)], channel=7)
    t_drum = Track(
        name="Drum", program=0, is_drum=True, notes=[Note(0, 120, 36, 110)], channel=9
    )

    assert t_auto.channel is None
    assert t_ch7.channel == 7
    assert "channel=7" in repr(t_ch7)
    assert "channel=" not in repr(t_auto)

    with pytest.raises(ValueError, match="channel"):
        Track(channel=16)
    with pytest.raises(ValueError, match="channel"):
        Track(channel=-1)
    with pytest.raises(ValueError, match="channel 9"):
        Track(is_drum=True, channel=3)
    with pytest.raises(TypeError):
        Track(channel=True)

    with pytest.raises(ValueError, match="channel 9"):
        t_ch7.is_drum = True
    assert t_ch7.is_drum is False
    assert t_ch7.channel == 7

    with pytest.raises(ValueError, match="channel 9"):
        t_drum.channel = 2
    assert t_drum.channel == 9

    t_drum.channel = None
    assert t_drum.channel is None
    t_drum.channel = 9
    assert t_drum.channel == 9

    score = Score(tpq=480, tracks=[t_auto, t_ch0, t_ch7, t_drum])
    assert Score.from_arrow(score) == score
    assert Score.from_arrow(pa.table(score)) == score
    notes_dict = pa.table(score.notes_arrow()).to_pydict()
    assert notes_dict["channel"] == [None, 0, 7, 9]

    assert pickle.loads(pickle.dumps(score)) == score
    assert pickle.loads(pickle.dumps(t_ch7)) == t_ch7
    assert copy.deepcopy(score) == score
    assert [tr.channel for tr in score.to(Quarter).tracks] == [None, 0, 7, 9]
    assert t_ch7.clip(0, 120).channel == 7
    assert t_ch7.adjust_time([0, 240], [0, 480]).channel == 7

    from_mid = Score.from_midi(score.to_midi())
    assert [tr.channel for tr in from_mid.tracks] == [1, 0, 7, 9]
    assert Score.from_midi(from_mid.to_midi()) == from_mid


def test_shared_channel_multi_program_midi_schedules_transitions_cleanly() -> None:
    # Piano (prog 0) at ticks 10..120 and 240..360; Violin (prog 40) at ticks 120..240, both on ch 0
    score = Score(
        tpq=480,
        tracks=[
            Track(
                name="Piano",
                program=0,
                channel=0,
                notes=[Note(10, 110, 60, 100), Note(240, 120, 64, 100)],
            ),
            Track(
                name="Violin",
                program=40,
                channel=0,
                notes=[Note(120, 120, 62, 100)],
            ),
        ],
    )
    raw = score.to_midi()
    assert Score.from_midi(raw) == score

    # Parse raw SMF tracks and merge chronologically to verify actual MIDI 1.0 channel-0 playback
    ntrks = int.from_bytes(raw[10:12], "big")
    pos = 14
    merged: list[tuple[int, int, int]] = []  # (tick, kind_order, value)
    for _ in range(ntrks):
        assert raw[pos : pos + 4] == b"MTrk"
        size = int.from_bytes(raw[pos + 4 : pos + 8], "big")
        end = pos + 8 + size
        i = pos + 8
        tick = 0
        while i < end:
            delta = 0
            while True:
                b = raw[i]
                i += 1
                delta = (delta << 7) | (b & 0x7F)
                if not (b & 0x80):
                    break
            tick += delta
            st = raw[i]
            i += 1
            if st == 0xFF:
                _mtype = raw[i]
                i += 1
                mlen = 0
                while True:
                    b = raw[i]
                    i += 1
                    mlen = (mlen << 7) | (b & 0x7F)
                    if not (b & 0x80):
                        break
                i += mlen
            elif (st & 0xF0) == 0xC0:
                prog = raw[i]
                i += 1
                if (st & 0x0F) == 0:
                    merged.append((tick, 0, prog))
            elif (st & 0xF0) == 0x90:
                pitch, vel = raw[i], raw[i + 1]
                i += 2
                if (st & 0x0F) == 0 and vel > 0:
                    merged.append((tick, 1, pitch))
            elif (st & 0xF0) in (0x80, 0xA0, 0xB0, 0xE0):
                i += 2
            elif (st & 0xF0) == 0xD0:
                i += 1
        pos = end

    merged.sort(key=lambda item: (item[0], item[1]))
    cur_prog = -1
    played: list[tuple[int, int, int]] = []
    for tick, order, val in merged:
        if order == 0:
            cur_prog = val
        else:
            played.append((tick, val, cur_prog))
    assert played == [(10, 60, 0), (120, 62, 40), (240, 64, 0)]

    # Verify silent pinned track on ch 0 does not shift auto melodic track in Python wheel too
    silent_pin = Score(
        tpq=480,
        tracks=[
            Track(name="Silent", program=0, channel=0, notes=[Note(0, 120, 60, 0)]),
            Track(name="Audible", program=10, notes=[Note(0, 120, 60, 90)]),
        ],
    )
    assert Score.from_midi(silent_pin.to_midi()).tracks[0].channel == 0
