# Time units

Every score, track, event and event list in symusic has one time unit, exposed by its read-only `ttype` attribute as one of three non-instantiable marker classes: `Tick`, `Quarter` or `Second`. All time values in an object (`time`, `duration`, `start()`, `end()`, and arguments to `shift_time`, `clip`, `adjust_time` and `beats`) use that unit.

| Unit class | Python type | Storage | One unit is | Conversion uses |
|---|---|---|---|---|
| `Tick` | `int` | `int32` | one MIDI tick; `tpq` ticks per quarter note | |
| `Quarter` | `float` | `float32` | one quarter note | `tpq` |
| `Second` | `float` | `float32` | one second | the tempo map |

Use `Tick` to edit MIDI without float rounding or across multi-hour timelines, `Quarter` for rhythm and beat positions, and `Second` to align with audio or video.

## Choosing and converting

```python
from symusic import Quarter, Score, Second, Tick

score = Score.read_midi("song.mid", ttype=Quarter)  # load in quarters
seconds = score.to(Second)  # a new score
ticks = seconds.to(Tick, min_duration=1)  # keep every note at least 1 tick long
assert score.ttype is Quarter
assert seconds.ttype is Second
assert ticks.ttype is Tick
```

- `ttype` is keyword-only and accepts `Tick`, `Quarter` or `Second` (never unit strings like `"tick"`). Map external config strings explicitly with `{"tick": Tick, "quarter": Quarter, "second": Second}[name]`.
- Test a unit with `x.ttype is Tick` (or `== Tick`). Never write `isinstance(x.ttype, Tick)`: because `x.ttype` is the class `Tick` itself rather than an instance, `isinstance(Tick, Tick)` silently returns `False`.
- `to(unit, *, min_duration=0)` always returns a fresh, independent `Score`, even when converting to the current unit. Only `Score` has `to`: to convert a track, convert a `Score` that holds it.
- An event list accepts only events of its own unit. Appending a `Quarter` note to a `Tick` track raises `TypeError`, so pass the matching `ttype` when constructing events, for example `Note(0.5, 1.0, 60, 100, ttype=Quarter)`.
- `tpq` is preserved in every unit because converting back to `Tick` and writing MIDI need it.

## Conversion rules

- **Both endpoints map on their own.** A note's onset and end are converted separately in `float64` and its new duration is the converted end minus the converted onset. Notes crossing a tempo change get the right length, and touching notes stay touching.
- **Time zero is fixed.** Time `0` maps to `0` in every unit, and other times integrate the tempo map outward from `0`, so negative times mid-edit convert by the same rule.
- **Tick and quarter.** A quarter value is `tick / tpq`. Converting to `Tick` multiplies in `float64` and rounds half away from zero.
- **Seconds.** Conversion to and from `Second` integrates the tempo map in `float64`. Before the first tempo event, and in a score without tempos, the tempo is 120 qpm (`mspq = 500000`); among equal-time tempos, the last in list order is active. `Quarter` and `Second` convert directly without passing through `Tick`. A `Second` score keeps its timestamps in seconds when tempos are edited (changing what they mean in quarters), while editing tempos on a `Tick` or `Quarter` score moves its derived seconds.
- **`min_duration`.** Applied last, in the target unit: any converted duration below `min_duration` is raised to it. The default `0` sets no floor; a negative value raises `ValueError`. Pass `min_duration=1` when converting to `Tick` if short notes must not round to zero length.
- **Overflow and precision.** `Tick` values reject floats (even `1.0`) and `bool` with `TypeError`, and values outside signed `int32` raise `OverflowError`. `Quarter` and `Second` reject `bool` (`TypeError`), NaN/Inf (`ValueError`), and finite values outside `float32` (`OverflowError`). Because `Quarter` and `Second` store 32-bit floats, at 60 s the spacing is 3.8 µs, at 600 s it is 61 µs, and at 3600 s it is 244 µs.

## Resampling

`score.resample(tpq, *, min_duration=0)` converts a score in any unit directly to `Score[Tick]` at the new resolution `tpq` in a single `float64` step (rounding once rather than twice for `Quarter` or `Second` inputs). It always returns a fresh `Score[Tick]`, even when `tpq` is unchanged, and applies `min_duration` in target ticks. A coarse grid such as `score.resample(6, min_duration=1)` (six ticks per quarter note, capturing sixteenth notes and eighth-note triplets) is the usual step before building piano rolls; see [arrays.md](arrays.md).

## What differs between units

The three units share one API; only these points differ:

- Time values and time arguments are `int` (`__index__`) in `Tick` and `int | float` in `Quarter` and `Second` (all rejecting `bool`).
- `Score.pianoroll` and `Track.pianoroll` exist only on `Tick` objects. Call `to(Tick)` or `resample(...)` first.
- `resample` returns `Score[Tick]` from any unit.
- `beats()` and `downbeats()` return a 1-D NumPy array in the score's unit (`int32` for `Tick`, `float32` for `Quarter` and `Second`).

## Type annotations

`Score`, `Track`, `EventList`, `TrackList` and every event class are generic over the unit marker classes from top-level `symusic`:

```python
from symusic import Score, Second


def first_onset(score: Score[Second]) -> float:
    track = next(t for t in score.tracks if t.notes)
    return track.notes[0].time


print(first_onset(Score.read_midi("song.mid", ttype=Second)))
```

Parameterized forms such as `Score[Second]` exist for static typing only: calling `Score[Second]()` or `isinstance(x, Score[Second])` raises `TypeError`. At run time, check `isinstance(x, Score) and x.ttype is Second`.
