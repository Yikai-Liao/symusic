# Data model

A `Score` holds global events and a `TrackList` of `Track` objects; each `Track` holds the events of one part. Every object has a time unit (`Tick`, `Quarter` or `Second`), described in [time_units.md](time_units.md). How these objects map to MIDI, ABC, pickle and Apache Arrow is in [files.md](files.md).

## Score

| Attribute | Content |
|---|---|
| `tpq` | Read-only MIDI resolution (`int >= 1`), kept in every time unit; use `resample(tpq)` to change resolution |
| `tempos` | `EventList[Tempo[T]]` |
| `time_signatures` | `EventList[TimeSignature[T]]` |
| `key_signatures` | `EventList[KeySignature[T]]` |
| `markers` | `EventList[TextEvent[T]]`, such as rehearsal marks |
| `tracks` | `TrackList[T]` |

The global lists apply to every track. Create a score with:

| Call | Result |
|---|---|
| `Score(*, tpq=960, ..., ttype=Tick)` | An in-memory score (keyword-only; accepts `tracks`, `tempos`, `time_signatures`, `key_signatures`, `markers`) |
| `Score.read_midi(path_or_stream, *, ttype=Tick, overflow="raise")` | Load MIDI from a path or binary stream |
| `Score.from_midi(data, *, ttype=Tick, overflow="raise")` | Load MIDI from bytes |
| `Score.read_abc(path_or_stream, *, ttype=Tick, tune=None)` | Load ABC from a path or UTF-8 text stream (`symusic[abc]`) |
| `Score.from_abc(text, *, ttype=Tick, tune=None)` | Load ABC from a string (`symusic[abc]`) |
| `Score.from_arrow(data, *, ttype=None)` | Reconstruct a `Score` from a 1-row nested Arrow batch/stream; `ttype=None` keeps the stored unit |
| `score.notes_arrow()` | Flattened Arrow table view of all notes across every track |

## Track

| Attribute or method | Content |
|---|---|
| `name` | Track name (`str`) |
| `program` | General MIDI program, `0..127` |
| `is_drum` | Whether the track plays on drum channel 9 (zero-based) |
| `channel` | Optional MIDI channel, `0..15` or `None` (`None` or `9` when `is_drum=True`) |
| `notes` | `EventList[Note[T]]` |
| `controls` | `EventList[ControlChange[T]]` |
| `pitch_bends` | `EventList[PitchBend[T]]` |
| `lyrics` | `EventList[TextEvent[T]]` |
| `pedals()` | Method returning a detached `tuple[Pedal[T], ...]` derived from CC64 controls |

```python
from symusic import Note, Quarter, Score, Track

score = Score(tpq=480, ttype=Quarter)
bass = Track("bass", program=33, ttype=Quarter)
bass.notes.append(Note(0.0, 1.0, 40, 90, ttype=Quarter))
score.tracks.append(bass)
print(score)
```

Passing a plain Python list to `Track(notes=[...])` or `Score(tracks=[...])` wraps those existing element handles in a new `EventList` or `TrackList` without copying the elements. A track must have the unit of the score it joins; appending a `Quarter` track to a `Tick` score raises `TypeError`.

## Events

| Class | Fields | Lives in | Default sort key |
|---|---|---|---|
| `Note` | `time`, `duration`, `pitch`, `velocity=64` | `Track.notes` | `(time, duration, pitch, velocity)` |
| `Pedal` | `time`, `duration` | Returned by `Track.pedals()` | `time` |
| `ControlChange` | `time`, `number`, `value` | `Track.controls` | `time` |
| `PitchBend` | `time`, `value` | `Track.pitch_bends` | `time` |
| `TextEvent` | `time`, `text` | `Track.lyrics`, `Score.markers` | `time` |
| `Tempo` | `time`, `qpm` / `mspq` | `Score.tempos` | `time` |
| `TimeSignature` | `time`, `numerator`, `denominator` | `Score.time_signatures` | `time` |
| `KeySignature` | `time`, `fifths`, `minor` | `Score.key_signatures` | `time` |

- Constructors take positional fields in table order and keyword-only `ttype=Tick`: `Note(0, 480, 60)` (default `velocity=64`), `ControlChange(0, 64, 127, ttype=Quarter)`.
- Every numeric input is validated at entry: integer fields accept `__index__` integers (including NumPy integers) and reject floats and `bool` with `TypeError`; `Quarter` and `Second` times reject `bool` (`TypeError`) and NaN or infinity (`ValueError`). Musical ranges are enforced (`pitch`, `velocity`, `program`, `number`, `value` in `0..127`; `PitchBend.value` in `-8192..8191`; `fifths` in `-7..7`; `numerator` in `1..255`; `denominator` a power of 2 in `1..128`; `duration >= 0`; `tpq >= 1`; `mspq >= 1`), raising `ValueError` outside the domain and `OverflowError` when time arithmetic leaves `int32` or finite `float32`.
- `Note` and `Pedal` expose read-only `end` (`time + duration`; assigning `end` raises `AttributeError`). `note.is_silent()` is true when `duration == 0` or `velocity == 0`.
- `Tempo` stores microseconds per quarter note (`mspq`, integer, default `500000`) and exposes writable `qpm` (quarter notes per minute). Construct with `Tempo(0, 120.0)` / `Tempo(0, qpm=120.0)` or `Tempo(0, mspq=500000)`; passing both `qpm` and `mspq` raises `ValueError`. `Tempo.__match_args__` is `("time", "qpm")`.
- `KeySignature` takes `fifths` (`-7..7`, positive for sharps, negative for flats) and boolean `minor` (`False` for major, `True` for minor), and exposes read-only `tonic` (pitch class `0..11`; `ks.tonic + 12 * ks.minor` gives a 24-key index).
- Events, tracks and scores compare by value (requiring the same `ttype`), are unhashable (`__hash__ = None`), and are final classes (subclassing raises `TypeError`). `Score` and `Track` support weak references.

## Event lists

Every event list is an `EventList[E]` and `score.tracks` is a `TrackList[T]`. Build empty or initialized lists with `EventList(Note, items=(), *, ttype=Tick)` and `TrackList(items=(), *, ttype=Tick)`. Both implement `collections.abc.MutableSequence` (`len`, indexing, slicing, iteration, `del`, `append`, `extend`, `insert`, `pop`, `remove`, `clear`, `count`) plus:

| Method | Effect |
|---|---|
| `sort(*, key=None, reverse=False)` | Stable in-place sort by `key` or default sort key; returns `None` |
| `is_sorted(*, key=None, reverse=False)` | Return whether the list is ordered under `key` and `reverse` |
| `filtered(pred)` | Return a new list sharing the elements for which `pred` is true |
| `to_numpy()`, `EventList.from_numpy(EventType, **cols, ttype=Tick)` | Convert to and from one NumPy array per field; see [arrays.md](arrays.md) |

Because `ControlChange` sorts stably by `time` alone, same-time controller sequences (such as CC64 release then press, or Bank Select `CC0`/`CC32`) keep their written order. `EventList` and `TrackList` equality checks the element type and `ttype`, so a list never equals a plain Python `list`: use `not notes` to test emptiness and `list(notes) == expected` to compare against a Python `list`.

```python
from symusic import Score

score = Score.read_midi("song.mid")
track = score.tracks[0]
track.notes = track.notes.filtered(lambda n: n.velocity >= 40)
track.notes.sort(key=lambda n: (n.pitch, n.time))
print(track.notes.is_sorted(key=lambda n: (n.pitch, n.time)))
```

## References and copies

An event or track read from a list is a reference into the score: `score.tracks[0].notes[0].pitch = 72` mutates the score. A reference stays bound to the same element through sorting, insertion and deletion of other elements, and an element removed with `pop` or `remove` stays valid on its own. Copy constructors (`Score(other)`, `Note(other)`) do not exist; use `.copy()` or `copy`.

| Operation | Result |
|---|---|
| `score.copy()`, `track.copy()`, `note.copy()` | Deep copy, identical to `copy.deepcopy(x)` (preserves internal aliases) |
| `copy.deepcopy(x)` | Deep copy preserving internal aliases (`[n, n]` copies to `[m, m]`) and honoring the caller's `memo` |
| `copy.copy(score)`, `copy.copy(track)` | Shallow: a new outer object sharing its lists and tracks |
| `notes.copy()`, `notes[:]`, `copy.copy(notes)` | Shallow: a new list sharing the same element handles |
| `track.notes = [n1, n2]`, `score.tracks = [t1]` | A new list wrapping the existing element handles without copying them (rebinds the attribute; use `track.notes[:] = [...]` to mutate through aliases) |
| `track.notes = other.notes` | Both attributes share the same `EventList` container with zero copy |
| `clip()`, `adjust_time()`, `to()`, `resample()` | Fresh independent values detached from the source with no internal alias sharing |

## Transformations

No method takes `inplace=`. Domain mutators change the receiver in place and return `None`; returning transforms leave the source unchanged and return a new object.

| Category | Method | On | Effect |
|---|---|---|---|
| In-place (`None`) | `sort(*, reverse=False)` | Score, Track | Stable sort of every unique event list by default key; keeps `score.tracks` order |
| In-place (`None`) | `shift_time(offset)` | Score, Track | Add `offset` once to every reachable event; times may become negative |
| In-place (`None`) | `shift_pitch(offset)` | Score, Track | Add `offset` once to every reachable note (including drums) |
| In-place (`None`) | `shift_velocity(offset)` | Score, Track | Add `offset` once to every reachable note |
| Returns new | `clip(start, end, *, head="drop", tail="keep")` | Score, Track | Select events in half-open `[start, end)` |
| Returns new | `adjust_time(original, target)` | Score, Track | Warp times piecewise linearly between anchors |
| Returns new | `to(unit, *, min_duration=0)` | Score | Convert time unit; see [time_units.md](time_units.md) |
| Returns new | `resample(tpq, *, min_duration=0)` | Score | Convert directly to `Score[Tick]` at `tpq` |

- **Atomic shifts.** If any shifted value leaves its valid range (`OverflowError` for time, `ValueError` for pitch or velocity outside `0..127`), the shift raises and leaves the entire object unchanged.
- **Clip.** `clip(start, end, *, head="drop", tail="keep")` selects the half-open window `[start, end)` in the same coordinates; call `result.shift_time(-start)` to move it to 0. A note sticking out before `start` (`head`) or after `end` (`tail`) is `"drop"`ped, `"cut"` at the boundary, or `"keep"` kept unchanged. Defaults (`head="drop"`, `tail="keep"`) keep every note whose onset lies in `[start, end)` so adjacent windows partition notes without duplicates; `tail="drop"` keeps only notes wholly inside `[start, end)`. Notes ending at `start` or starting at `end` are dropped. `start == end` returns an empty result; `start > end` raises `ValueError`. All tracks are kept (even if emptied). Active tempo, time signature and key signature at `t0 = min(start, earliest kept note onset)` are carried into `t0`, and events in `(t0, max(end, latest kept note end))` are kept. Controls are filtered by time, so a sustain pedal held across `start` loses its press.
- **Warping time.** `adjust_time(original, target)` requires two equal-length sequences of at least 2 finite, strictly increasing anchors (else `ValueError`). Events outside `[original[0], original[-1]]` are dropped; notes must have both onset and end inside, each endpoint maps independently, and `Tick` results round half away from zero. Active tempo, time signature and key signature at `original[0]` are carried to `target[0]`.
- **Bounds and counts.** `start()` and `end()` scan all events (ignoring empty tracks and lists, returning `0` when empty). `score.note_count()` counts notes across tracks (`len(track.notes)` on a track). `is_empty()` is true when no event exists anywhere in the track or score (empty tracks do not make a score non-empty; check `not score.tracks` to test track count).
