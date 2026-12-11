# pyright: strict
from collections.abc import Iterator, MutableSequence, Sequence
from io import BytesIO, StringIO
from os import PathLike
from pathlib import Path
from typing import Any

import numpy as np
from numpy.typing import NDArray
from symusic import (
    ABCConversionWarning,
    ControlChange,
    EventList,
    KeySignature,
    Note,
    Pedal,
    PitchBend,
    Quarter,
    Score,
    Second,
    Synthesizer,
    Tempo,
    TextEvent,
    Tick,
    TimeSignature,
    Track,
    TrackList,
    download_soundfont,
    skill,
    to_wav,
    write_wav,
)
from typing_extensions import assert_type, reveal_type

ticks = Score()
seconds = Score(ttype=Second)
quarters = Score(ttype=Quarter, tpq=480)
assert_type(reveal_type(ticks), Score[Tick])
assert_type(reveal_type(seconds), Score[Second])
assert_type(quarters, Score[Quarter])

# Unit conversions & resampling
assert_type(reveal_type(ticks.to(Second)), Score[Second])
assert_type(seconds.to(Tick, min_duration=1), Score[Tick])
assert_type(ticks.to(Quarter, min_duration=0.25), Score[Quarter])
assert_type(ticks.resample(480, min_duration=1), Score[Tick])
assert_type(seconds.resample(480, min_duration=1), Score[Tick])

# MIDI I/O
assert_type(Score.from_midi(b""), Score[Tick])
assert_type(Score.from_midi(b"", ttype=Second, overflow="clamp"), Score[Second])
assert_type(Score.read_midi("input.mid"), Score[Tick])
assert_type(
    Score.read_midi("input.mid", ttype=Quarter, overflow="raise"), Score[Quarter]
)
assert_type(Score.read_midi(BytesIO(b"")), Score[Tick])
ticks.write_midi("out.mid")
ticks.write_midi(BytesIO())

# Generic containers and indexing
assert_type(ticks.tracks, TrackList[Tick])
assert_type(seconds.tracks[0], Track[Second])
assert_type(ticks.tracks[0].notes, EventList[Note[Tick]])
assert_type(reveal_type(ticks.tracks[0].notes[0]), Note[Tick])
assert_type(seconds.tracks[0].notes[0], Note[Second])
assert_type(ticks.tracks[0].controls[0], ControlChange[Tick])
assert_type(ticks.tracks[0].pitch_bends[0], PitchBend[Tick])
assert_type(ticks.tracks[0].lyrics[0], TextEvent[Tick])
assert_type(ticks.tempos[0], Tempo[Tick])
assert_type(ticks.time_signatures[0], TimeSignature[Tick])
assert_type(ticks.key_signatures[0], KeySignature[Tick])
assert_type(ticks.markers[0], TextEvent[Tick])

# Unit-dependent descriptors: Tick -> int, Quarter/Second -> float
assert_type(reveal_type(ticks.tracks[0].notes[0].time), int)
assert_type(ticks.tracks[0].notes[0].duration, int)
assert_type(ticks.tracks[0].notes[0].end, int)
assert_type(reveal_type(seconds.tracks[0].notes[0].time), float)
assert_type(seconds.tracks[0].notes[0].duration, float)
assert_type(seconds.tracks[0].notes[0].end, float)
assert_type(quarters.tracks[0].controls[0].time, float)
assert_type(ticks.tempos[0].time, int)
assert_type(seconds.ttype, type[Second])
assert_type(ticks.tracks[0].pedals(), tuple[Pedal[Tick], ...])
assert_type(seconds.tracks[0].pedals(), tuple[Pedal[Second], ...])

# Queries & returning transforms & in-place mutators (CQS)
assert_type(ticks.start(), int)
assert_type(ticks.end(), int)
assert_type(seconds.start(), float)
assert_type(seconds.end(), float)
assert_type(ticks.beats(0), NDArray[np.int32])
assert_type(seconds.downbeats(0.5), NDArray[np.float32])
assert_type(ticks.clip(0, 1920, head="cut", tail="drop"), Score[Tick])
assert_type(seconds.clip(0.0, 1.5), Score[Second])
assert_type(ticks.adjust_time([0, 960], [0, 480]), Score[Tick])
assert_type(seconds.adjust_time([0.0, 1.0], [0.0, 2.0]), Score[Second])
assert_type(ticks.pianoroll(), NDArray[np.uint8])
assert_type(ticks.tracks[0].pianoroll(modes=("onset", "frame")), NDArray[np.uint8])
assert_type(ticks.copy(), Score[Tick])
assert_type(ticks.shift_time(10), None)
assert_type(seconds.shift_time(0.5), None)
assert_type(ticks.sort(), None)

# Event & list constructors + from_numpy
n_tick = Note(0, 480, 60)
n_sec = Note(0.0, 0.5, 60, ttype=Second)
assert_type(n_tick, Note[Tick])
assert_type(n_sec, Note[Second])
assert_type(Tempo(0, 120.0, ttype=Second), Tempo[Second])
assert_type(KeySignature(0, -1, minor=True), KeySignature[Tick])

note_list = EventList(Note, [n_tick])
sec_note_list = EventList(Note, [n_sec], ttype=Second)
assert_type(note_list, EventList[Note[Tick]])
assert_type(sec_note_list, EventList[Note[Second]])
assert_type(iter(sec_note_list), Iterator[Note[Second]])
assert_type(note_list[:1], EventList[Note[Tick]])
assert_type(note_list.filtered(lambda n: n.pitch > 50), EventList[Note[Tick]])
assert_type(
    EventList.from_numpy(
        Note, time=[0, 480], duration=[240, 240], pitch=[60, 64], velocity=[64, 80]
    ),
    EventList[Note[Tick]],
)
assert_type(
    EventList.from_numpy(
        Note, time=[0.0], duration=[0.5], pitch=[60], velocity=[64], ttype=Second
    ),
    EventList[Note[Second]],
)
assert_type(note_list.__arrow_c_array__(), tuple[object, object])
assert_type(note_list.__arrow_c_stream__(), object)
assert_type(EventList.from_arrow(Note, note_list), EventList[Note[Any]])
assert_type(
    EventList.from_arrow(Note, sec_note_list, ttype=Second), EventList[Note[Second]]
)
assert_type(
    EventList.from_arrow(TextEvent, ticks.markers, ttype=Tick),
    EventList[TextEvent[Tick]],
)
assert_type(ticks.notes_arrow().__arrow_c_array__(), tuple[object, object])
assert_type(ticks.notes_arrow().__arrow_c_stream__(), object)
assert_type(ticks.__arrow_c_array__(), tuple[object, object])
assert_type(ticks.__arrow_c_stream__(), object)
assert_type(Score.from_arrow(ticks), Score[Any])
assert_type(Score.from_arrow(ticks, ttype=Quarter), Score[Quarter])
assert_type(TrackList(ttype=Quarter), TrackList[Quarter])

# MutableSequence + assignments
ticks.tracks[0].notes = [n_tick]
seconds.tracks[0].notes.append(n_sec)
seconds.tracks[0].notes.sort(key=lambda note: note.time)
note_list.shift_pitch(2)
note_list.shift_velocity(5)
assert_type(note_list.to_numpy(), dict[str, NDArray[Any]])
assert_type(seconds.tempos.to_numpy(), dict[str, NDArray[Any]])


def pattern(note: Note[Tick], tempo: Tempo[Tick], tempo_sec: Tempo[Second]) -> None:
    match note:
        case Note(onset, dur, pitch, vel):
            assert_type(onset, int)
            assert_type(dur, int)
            assert_type(pitch, int)
            assert_type(vel, int)
    match tempo:
        case Tempo(t, qpm):
            assert_type(t, int)
            assert_type(qpm, float)
    assert_type(tempo_sec.time, float)
    assert_type(tempo_sec.qpm, float)


def inspect_tracks(tracks: Sequence[Track[Tick]]) -> None:
    assert_type(tracks[0], Track[Tick])


def edit_notes(notes: MutableSequence[Note[Tick]]) -> None:
    notes.reverse()


inspect_tracks(ticks.tracks)
edit_notes(note_list)
assert_type(reversed(note_list), Iterator[Note[Tick]])
note_list += [n_tick]
assert_type(note_list, EventList[Note[Tick]])


def midi_paths(text: PathLike[str], binary: PathLike[bytes]) -> None:
    assert_type(Score.read_midi(text), Score[Tick])
    assert_type(Score.read_midi(binary), Score[Tick])
    ticks.write_midi(text)
    ticks.write_midi(binary)
    assert_type(Score.from_abc("X:1\nK:C\nC\n"), Score[Tick])
    assert_type(Score.from_abc("X:1\nK:C\nC\n", ttype=Second, tune=1), Score[Second])
    assert_type(Score.read_abc(text), Score[Tick])
    assert_type(
        Score.read_abc(StringIO("X:1\nK:C\nC\n"), ttype=Quarter), Score[Quarter]
    )
    assert_type(ticks.to_abc(), str)
    ticks.write_abc(text)
    ticks.write_abc(StringIO())


def public_helpers(synth: Synthesizer, audio: NDArray[np.float32]) -> None:
    assert_type(synth.sample_rate, int)
    assert_type(synth.render(ticks, channels=2, tail_seconds=0.5), NDArray[np.float32])
    assert_type(to_wav(audio, 44100), bytes)
    assert_type(to_wav(audio, 44100, encoding="float32"), bytes)
    write_wav("out.wav", audio, 44100)
    assert_type(download_soundfont(), Path)
    assert_type(download_soundfont("musescore_general_sf3", cache_dir="/tmp/sf"), Path)
    assert_type(skill.path(), Path)
    warn_cls: type[UserWarning] = ABCConversionWarning
    _ = warn_cls


_tr_ch = Track("Ch", 0, False, channel=3)
assert_type(_tr_ch.channel, int | None)
_tr_ch.channel = None
