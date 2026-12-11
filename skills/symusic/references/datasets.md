# Processing datasets

This page shows the parts of a dataset pipeline: parallel loading, handling bad files, cleaning, segmenting and augmenting.

## Parallel loading

Run one worker per core and return only what you need. Scores pickle quickly as contiguous column buffers, and returning features or arrays keeps inter-process transfers small.

```python
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from symusic import ParseError, Score, Second


def features(path):
    try:
        score = Score.read_midi(path, ttype=Second)
    except (ParseError, OSError, OverflowError) as error:
        return path.name, None, str(error)
    return path.name, {"notes": score.note_count(), "seconds": score.end()}, None


if __name__ == "__main__":
    paths = sorted(Path(".").glob("*.mid"))
    with ProcessPoolExecutor() as pool:
        for name, result, error in pool.map(features, paths, chunksize=16):
            print(name, result if error is None else f"skipped: {error}")
```

- The `if __name__ == "__main__":` guard is required on Windows and macOS, where worker processes start by importing the script.
- Corrupt, truncated, SMPTE or Format 2 MIDI files raise `symusic.ParseError` (a `ValueError` subclass); missing or unreadable files raise `OSError`; ticks above `int32` raise `OverflowError`. Catch these in the worker so one bad file does not stop the run.
- Scraped files containing 7-bit channel data bytes above 127 load with `Score.read_midi(path, overflow="clamp")`; see [files.md](files.md#reading-midi).
- To parse a dataset once and reuse it with the same symusic version, store pickled scores (see [files.md](files.md#pickle)).

## Cleaning

```python
from symusic import Score

score = Score.read_midi("song.mid")
score.tracks = score.tracks.filtered(lambda t: not t.is_drum and len(t.notes) > 0)
for track in score.tracks:
    track.notes = track.notes.filtered(lambda n: not n.is_silent())
score.sort()
```

- `filtered(pred)` returns a new list sharing the kept track or note handles without copying them; assign it back (or assign to `track.notes[:]`) to update the container.
- `filtered` invokes the Python predicate once per element; for large lists, build a boolean mask over `notes.to_numpy()` and rebuild with `EventList.from_numpy(Note, ..., ttype=score.ttype)`.
- `score.is_empty()` is false when the score has tempo or marker events even if it has no notes; check `score.note_count() == 0` to skip files without notes.

## Segmenting

Cut a score into windows of a fixed number of bars with `downbeats()` and `clip`, then shift each window to time 0 in place:

```python
from symusic import Quarter, Score

score = Score.read_midi("song.mid", ttype=Quarter)
downbeats = score.downbeats()
bars = 4
segments = []
for i in range(0, len(downbeats) - bars, bars):
    start, end = float(downbeats[i]), float(downbeats[i + bars])
    segment = score.clip(start, end)
    segment.shift_time(-start)
    segments.append(segment)
print(len(segments), segments[0])
```

`clip(start, end)` defaults to `head="drop", tail="keep"`, keeping every note whose onset lies in `[start, end)` so consecutive windows never duplicate or drop notes. Pass `tail="drop"` to require notes to end within the window, `tail="cut"` to shorten overhanging tails at `end`, or `head="cut", tail="cut"` to cut both ends. The tempo and signatures active at the window start are kept; see [data_model.md](data_model.md#transformations).

## Augmenting

```python
import random

from symusic import Score

score = Score.read_midi("song.mid")
pitches = [n.pitch for t in score.tracks if not t.is_drum for n in t.notes]
low, high = min(pitches), max(pitches)
offset = random.randint(max(-6, -low), min(5, 127 - high))
transposed = score.copy()
for track in transposed.tracks:
    if not track.is_drum:
        track.shift_pitch(offset)
```

- Transpose pitched tracks only: drum tracks use pitch to choose the instrument.
- `shift_pitch` mutates in place, returns `None`, and never clamps: if any pitch leaves `0..127`, it raises `ValueError` and leaves the track unchanged.
- For tempo augmentation on a `Tick` score, scale `tempo.qpm *= factor`, which changes the score's duration in seconds without changing tick coordinates.
