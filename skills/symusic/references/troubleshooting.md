# Troubleshooting

Each entry starts with the error message or symptom and links to the page that explains the rule.

## Installing and optional extras

- **`pip install symusic` compiles from source.** No wheel matches the interpreter or platform; [quickstart.md](quickstart.md#install) lists the published wheels. The source build needs a C++20 compiler.
- **`RuntimeWarning` about the GIL on import.** Free-threaded CPython builds (`3.13t`, `3.14t`) are not supported. Use a regular CPython build.
- **`ImportError` calling `FluidSynth` or `Score.read_abc` / `write_abc`.** Synthesis and ABC notation live in optional companion packages; install `pip install "symusic[fluidsynth]"` or `pip install "symusic[abc]"`. See [quickstart.md](quickstart.md#install).

## Loading and saving files

- **`FileNotFoundError`, `IsADirectoryError` or `OSError` (`errno=29` / `ESPIPE`).** File I/O accepts only regular files (and non-existent paths when writing) and raises standard `OSError` subclasses by `errno`: directories raise `IsADirectoryError` (`EISDIR`), and any other non-regular file such as a FIFO, socket, or device (including `/dev/null` and `/dev/zero`) raises `OSError` with `errno=29` (`ESPIPE`); see [files.md](files.md#loading-and-saving).
- **`symusic.ParseError` loading a MIDI file.** The file is truncated, corrupt, uses SMPTE time division, is SMF Format 2, has an invalid Meta event, or contains a 7-bit channel data byte above 127. For channel data bytes above 127, pass `Score.read_midi(path, overflow="clamp")`; see [files.md](files.md#reading-midi).
- **`OverflowError` loading or writing MIDI.** A tick exceeds signed `int32` on import, or export exceeded an SMF limit (note `end()` over `int32`, delta/VLQ `>= 2^28`, more than `65535` tracks, or an `MTrk` over `UINT32_MAX` bytes); see [files.md](files.md#writing-midi).
- **`ValueError` unpickling a score saved by 0.6.** 0.7 pickles through the versioned SYMS format, which reads only payloads of the same format version. Export 0.6 scores to MIDI and reload with `Score.read_midi`; see [files.md](files.md#pickle).
- **`symusic.ParseError` or `ABCConversionWarning` from ABC.** See [files.md](files.md#abc); control warnings with Python's `warnings` module.

## Building and editing scores

- **`isinstance(score.ttype, Tick)` returns `False`.** `.ttype` returns the marker class `Tick`, `Quarter` or `Second` itself, not an instance. Test `score.ttype is Tick`; see [time_units.md](time_units.md#choosing-and-converting).
- **`TypeError` calling `Score[Second]()` or `isinstance(x, Score[Second])`.** Generic subscripts are for type annotations only. Construct with `Score(ttype=Second)` and test `isinstance(x, Score) and x.ttype is Second`; see [time_units.md](time_units.md#type-annotations).
- **`TypeError` passing `"tick"`, `bool` or `1.0` to a `Tick` or integer field.** Time units take marker classes (`Tick`, `Quarter`, `Second`), and integer fields reject floats and `bool`; see [data_model.md](data_model.md#events).
- **`TypeError` appending a `Note` or `Track` of another unit.** Every container enforces a single `ttype`; create events with the matching `ttype` or convert with `score.to(unit)`.
- **`y = score.shift_pitch(2)` sets `y` to `None` and mutates `score`.** `sort`, `shift_time`, `shift_pitch` and `shift_velocity` mutate in place and return `None`. Call `y = score.copy(); y.shift_pitch(2)`; see [data_model.md](data_model.md#transformations).
- **`track.notes == []` or `track.notes == [n1, n2]` is `False`.** `EventList` and `TrackList` compare event type and `ttype` and never equal a plain `list`. Use `not track.notes` and `list(track.notes) == [n1, n2]`; see [data_model.md](data_model.md#event-lists).
- **`AttributeError` assigning `score.tpq`, `note.end` or `ks.tonic`.** These properties are read-only. Use `score = score.resample(new_tpq)` or assign `note.duration = new_end - note.time`.
- **`ValueError` on `Tempo(0, 120, mspq=500000)` or `shift_pitch` / `adjust_time`.** Pass only one of `qpm` or `mspq` to `Tempo`; `shift_pitch` and `shift_velocity` reject values outside `0..127` with atomic rollback; `adjust_time` requires strictly increasing finite anchors of equal length `>= 2`.
- **Notes have duration 0 after `to(Tick)` or `resample`.** Durations shorter than half a tick round to 0. Pass `min_duration=1`; see [time_units.md](time_units.md#conversion-rules).
- **Where did `track.pedals` go?** Sustain lives in `track.controls` as CC64; call `track.pedals()` to get derived `Pedal` pairs; see [data_model.md](data_model.md#track).

## Arrays, piano rolls and synthesis

- **`AttributeError` calling `pianoroll()`.** Piano rolls exist only for `Tick` scores and tracks; convert with `to(Tick)` or `resample` first. See [arrays.md](arrays.md#piano-rolls).
- **`TypeError` calling `to_numpy()` on `lyrics` or `markers`.** `TextEvent` lists have no numeric array representation.
- **Audio shape mismatch or clipping.** `FluidSynth.render()` returns `(sample_frames, channels)` `float32` (not 0.6's `(channels, samples)`); samples are not normalized and may exceed `[-1, 1]`. See [synthesis.md](synthesis.md#output-and-wav).
- **`RuntimeError` loading FluidSynth.** Install `symusic[fluidsynth]` or pass an explicit `library_path` to `FluidSynth(...)`.

## Deprecated 0.6 forms (removed in 0.8)

These five 0.6 forms still work in 0.7 with a `FutureWarning` and are scheduled for removal in 0.8; all other 0.6 forms are removed in 0.7:

| Deprecated 0.6 form | 0.7 replacement | Notes |
|---|---|---|
| `Score(path)` / `Score(path, ttype)` | `Score.read_midi(path, ttype=...)` / `Score.read_abc(path, ttype=...)` | `ttype` must be a marker class (`Tick`, `Quarter`, `Second`); unit strings are removed |
| `Score.from_file(path)` | `Score.read_midi(path)` / `Score.read_abc(path)` | Dispatches by extension in 0.7 only; `fmt=` and `sanitize_data=` are removed |
| `score.dump_midi(path)` / `score.dump_abc(path)` | `score.write_midi(path)` / `score.write_abc(path)` | `warn=` on `dump_abc` is removed (use `ABCConversionWarning`) |
| `score.ticks_per_quarter` (read) | `score.tpq` | Read-only in 0.7; assigning either raises `AttributeError` |
| `note.start` / `pedal.start` | `note.time` / `pedal.time` | Read/write alias removed in 0.8; read-only `end` stays |
