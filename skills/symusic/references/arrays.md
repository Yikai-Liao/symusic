# NumPy arrays and piano rolls

symusic turns event lists into one NumPy array per field, and `Tick` scores and tracks into dense piano-roll tensors. Both run in C++ and avoid creating a Python object per event.

## Event lists as arrays

`to_numpy()` on an `EventList` returns a dict of fresh 1-D NumPy arrays, one per field. `EventList.from_numpy(EventType, **cols, ttype=...)` validates every value and builds a list back:

```python
from symusic import EventList, Note, Score

score = Score.read_midi("song.mid")
arrays = score.tracks[0].notes.to_numpy()
print({name: a.dtype for name, a in arrays.items()})

notes = EventList.from_numpy(Note, **arrays, ttype=score.ttype)
assert notes == score.tracks[0].notes
```

| Class | Keys | Dtypes (after `time` / `duration`) |
|---|---|---|
| `Note` | `time`, `duration`, `pitch`, `velocity` | `int8`, `int8` |
| `Pedal` | `time`, `duration` | — |
| `ControlChange` | `time`, `number`, `value` | `uint8`, `uint8` |
| `PitchBend` | `time`, `value` | `int32` |
| `Tempo` | `time`, `mspq` | `int32` |
| `TimeSignature` | `time`, `numerator`, `denominator` | `uint8`, `uint8` |
| `KeySignature` | `time`, `fifths`, `minor` | `int8`, `bool` |

- `time` and `duration` are `int32` in `Tick` and `float32` in `Quarter` and `Second`. `pitch` and `velocity` stay `int8`, so `np.diff` over `0..127` values (`-127..127`) never wraps.
- The returned arrays are independent copies; mutating them does not change the score.
- `EventList.from_numpy` requires every column of the event type as 1-D array-likes of equal length, validates every row before building any event, and follows the numeric rules in [data_model.md](data_model.md#events).
- `TextEvent` lists (lyrics and markers) have no array form; calling `to_numpy()` on them raises `TypeError`.

Arrays make statistics over a whole score concise:

```python
import numpy as np
from symusic import Score, Second

score = Score.read_midi("song.mid", ttype=Second)
pitched = [t for t in score.tracks if not t.is_drum]
pitches = np.concatenate([t.notes.to_numpy()["pitch"] for t in pitched])
histogram = np.bincount(pitches, minlength=128)
print("most used pitch:", histogram.argmax())
print("notes per second:", score.note_count() / score.end())
```

`score.beats(start=0)` and `score.downbeats(start=0)` return fresh 1-D NumPy arrays in the score's unit (`int32` for `Tick`, `float32` for `Quarter` and `Second`) over `[start, end())`, computed in `float64` quarters from `score.time_signatures` (default `4/4`). Compound meters whose numerator is a multiple of 3 above 3 (`6/8`, `9/8`, `12/8`, `6/4`) count one beat per three denominator units; `3/8` is simple and counts each eighth note. Onsets map to beats with `np.searchsorted`:

```python
import numpy as np
from symusic import Quarter, Score

score = Score.read_midi("song.mid", ttype=Quarter)
beats = score.beats()
onsets = score.tracks[0].notes.to_numpy()["time"]
beat_index = np.searchsorted(beats, onsets, side="right") - 1
```

## Piano rolls

`Score.pianoroll` and `Track.pianoroll` exist only on `Tick` objects, with one column per tick, so resample to a coarse grid first. `resample(6, min_duration=1)` gives six columns per quarter note (sixteenth notes and eighth-note triplets) while keeping short notes at least 1 tick long. All options are keyword-only:

```python
from symusic import Score

grid = Score.read_midi("song.mid").resample(6, min_duration=1)
roll = grid.pianoroll(
    modes=["onset", "frame"], pitch_range=(21, 109), encode_velocity=True
)
print(roll.shape)  # (modes, tracks, pitches, time)

track_roll = grid.tracks[0].pianoroll(modes=["frame"])
print(track_roll.shape)  # (modes, pitches, time)
```

- **Modes.** `"frame"` fills `[time, end)`, `"onset"` marks `time`, and `"offset"` marks `end`. The first axis follows the order of `modes`; the default is `["frame", "onset"]`. Unknown mode names raise `ValueError`.
- **Pitches.** `pitch_range=(low, high)` is half-open with `0 <= low < high <= 128`, and row `i` is pitch `low + i`. Notes outside the range are skipped. Empty or out-of-bounds ranges raise `ValueError`.
- **Horizon and validation.** All notes are validated first: any note with a negative time or negative duration (even with `velocity == 0` or outside `pitch_range`) raises `ValueError`. The time axis then has `last_note_end + 1` columns, where `last_note_end` is the latest `end` among notes with `velocity > 0` inside `pitch_range` (or `0`, giving 1 zero column, when none exist), so late markers, lyrics or controls do not inflate the array. `last_note_end == 2147483647` or an array size overflowing `size_t` raises `OverflowError`.
- **Values.** The returned array is a new C-contiguous `uint8` array. Each marked cell holds `1`, or the note's velocity with `encode_velocity=True`. Velocity-0 notes are skipped; zero-duration notes with `velocity > 0` mark `onset` and `offset` but no `frame`. Where notes overlap on the same pitch, the later note in list order wins.

symusic has no conversion from a piano roll back to notes.
