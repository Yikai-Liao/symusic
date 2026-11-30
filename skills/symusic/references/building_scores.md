# Building scores

Model output, generated music and converted data all end the same way: create a score, fill its lists and write a file. The objects are described in [data_model.md](data_model.md).

## From events

Build in the unit that suits the source; `Quarter` is natural for generated rhythms. `write_midi` converts to `Tick` when it writes.

```python
from symusic import (
    ControlChange,
    KeySignature,
    Note,
    Quarter,
    Score,
    Tempo,
    TimeSignature,
    Track,
)

score = Score(
    tpq=480,
    ttype=Quarter,
    tempos=[Tempo(0.0, 100.0, ttype=Quarter)],
    time_signatures=[TimeSignature(0.0, 3, 4, ttype=Quarter)],
    key_signatures=[KeySignature(0.0, 0, minor=False, ttype=Quarter)],
)

melody = Track("melody", program=73, ttype=Quarter)
for i, pitch in enumerate([72, 74, 76, 77, 79, 77]):
    melody.notes.append(Note(i * 0.5, 0.5, pitch, 90, ttype=Quarter))
melody.controls.append(ControlChange(0.0, 64, 127, ttype=Quarter))  # sustain on
melody.controls.append(ControlChange(3.0, 64, 0, ttype=Quarter))  # sustain off

drums = Track("drums", is_drum=True, ttype=Quarter)
for beat in range(6):
    drums.notes.append(
        Note(float(beat), 0.25, 36 if beat % 3 == 0 else 42, 100, ttype=Quarter)
    )

score.tracks.extend([melody, drums])
score.write_midi("generated.mid")
```

- Every event, track and score must use the same `ttype`; mixing units raises `TypeError`.
- `Score(tpq=480, ...)` sets the MIDI resolution (default `960`). Choose one that represents every duration you generate: `480` holds sixteenth notes, triplets and quintuplets exactly.
- `Note(time, duration, pitch)` defaults to `velocity=64`.
- Add tempos and time signatures yourself; without them players assume 120 qpm and 4/4.
- Set `is_drum=True` for percussion. Its notes choose instruments by pitch (36 is a bass drum, 42 a closed hi-hat), and the track exports on drum channel 9.
- Write the sustain pedal as CC64 in `controls`; `track.pedals()` derives closed intervals on demand.
- `write_midi` orders copies of each list stably by time, so the lists need not be sorted. Call `score.sort()` if your own code relies on list order.

## From arrays

For model output already in arrays, `EventList.from_numpy` validates every column and builds a whole list in one call:

```python
import numpy as np
from symusic import EventList, Note, Quarter, Score, Tick, Track

onsets = np.arange(16) * 0.25  # quarters
pitches = np.array([60, 64, 67, 72] * 4)
notes = EventList.from_numpy(
    Note,
    time=onsets,
    duration=np.full(16, 0.25),
    pitch=pitches,
    velocity=np.full(16, 80),
    ttype=Quarter,
)

score = Score(
    tpq=480, ttype=Quarter, tracks=[Track("arpeggio", notes=notes, ttype=Quarter)]
)
score.to(Tick, min_duration=1).write_midi("arpeggio.mid")
```

Converting to `Tick` with `min_duration=1` before writing keeps very short generated notes from rounding to zero length; see [time_units.md](time_units.md).

## From another score

To build a variant of an existing score, copy it and edit the copy. `score.copy()` is deep, so the original is not affected:

```python
from symusic import Score

original = Score.read_midi("song.mid")
variant = original.copy()
variant.tracks = variant.tracks.filtered(lambda t: t.is_drum)
for tempo in variant.tempos:
    tempo.qpm *= 1.25
variant.write_midi("drums_faster.mid")
```
