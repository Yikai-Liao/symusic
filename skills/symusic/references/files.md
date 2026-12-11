# Files: MIDI, ABC, pickle and Apache Arrow

symusic reads and writes Standard MIDI Files natively, pickles any object for same-version caching or multiprocessing, and exposes zero-dependency Apache Arrow C Data / Stream capsules for DataFrame and Parquet workflows. ABC notation is available through the optional `symusic[abc]` package. The objects themselves are described in [data_model.md](data_model.md).

## Loading and saving

Pure in-memory codecs (`from_*` / `to_*`) are separate from file and stream I/O (`read_*` / `write_*`), with no `format=` flag and no path-versus-content ambiguity:

```python
from pathlib import Path
from symusic import Score

score = Score.read_midi("song.mid")
same = Score.from_midi(Path("song.mid").read_bytes())
assert score == same

with open("song.mid", "rb") as stream:
    from_stream = Score.read_midi(stream)
assert from_stream == score
```

- `Score.read_midi(path_or_stream, *, ttype=Tick, overflow="raise")` and `score.write_midi(path_or_stream)` accept a path (`str | os.PathLike[str]`) or a binary stream (`BinaryIO`, caller-closed).
- `Score.from_midi(data, *, ttype=Tick, overflow="raise")` decodes `bytes` (or buffer) and `score.to_midi()` encodes `bytes`.
- File I/O accepts only regular files (and non-existent paths when writing) and raises an `OSError` subclass chosen by `errno` (`FileNotFoundError`, `PermissionError`, `IsADirectoryError` / `EISDIR` on a directory, or `OSError` with `errno=29` / `ESPIPE` on any other non-regular file such as a FIFO, socket, or device). Malformed MIDI or ABC raises `symusic.ParseError` (a `ValueError` subclass).

## Reading MIDI

- **Resolution and format.** `tpq` comes from the file header. SMPTE time division and SMF Format 2 files raise `ParseError`. Absolute ticks accumulate in `uint64`; any tick above `int32` raises `OverflowError`.
- **Tracks and pairing.** Within each MIDI track, NoteOn and NoteOff pair first-in first-out per channel and pitch across program changes; a NoteOn with velocity 0 is a NoteOff. Unmatched NoteOffs are ignored, and NoteOns still open at track end are dropped. Each MIDI track splits into one symusic `Track` per `(channel, program)` in ascending `(channel, program)` order, taking the MIDI track's name (`FF 03`), recording `channel` (`0..15`, or `None` on a lyric-only track with no channel messages), and setting `is_drum=True` for channel 9 (zero-based). A `(channel, program)` group that holds controls or pitch bends but no notes still becomes a `Track`.
- **Bank Select and CC64 sustain.** Same-tick Bank Select (`CC0`/`CC32`) immediately preceding a `ProgramChange` attaches to the target `(channel, program)` group rather than creating a spurious track. `CC64` sustain is channel-wide: after a `CC64 >= 64` press, subsequent `CC64` events on that channel stay with the pressed group across program changes until a `CC64 < 64` release closes it. Calling `track.pedals()` derives closed `Pedal` pairs from `track.controls`.
- **Lyrics and meta events.** `FF 05` lyrics collect per MIDI track and attach to the track's earliest closed-note-bearing `(channel, program)` group (or first `ProgramChange` group, else `(0, 0)`). Empty lyrics and markers are skipped. Tempo, Time Signature, Key Signature and Marker (`FF 06`) events from all tracks go to the score's global lists, stably sorted by time. Other Meta events and all SysEx events are dropped.
- **Text encoding.** Valid UTF-8 in track names, lyrics and markers is preserved verbatim. Invalid byte sequences (such as legacy Shift-JIS or Latin-1) are decoded lossily using the Unicode/WHATWG maximal-subpart rule (replacing ill-formed bytes with `U+FFFD`), so reading text never raises `UnicodeDecodeError`.
- **Byte overflow.** By default (`overflow="raise"`), any 7-bit channel data byte above 127 raises `ParseError`. Pass `overflow="clamp"` to clamp out-of-range channel data bytes to 127 (clamping PitchBend LSB and MSB bytes before combining). Structural errors and invalid Meta events (such as `mspq == 0`, `numerator == 0`, `denominator > 128`, `fifths` outside `-7..7`, or `minor` outside `0..1`) raise `ParseError` in both modes.

## Writing MIDI

`score.write_midi(path_or_stream)` writes a file or binary stream and `score.to_midi()` returns `bytes`. A `Quarter` or `Second` score is converted to `Tick` first; pass `score.to(Tick, min_duration=1).write_midi(path)` when short notes must not round to duration 0.

- **Format and tracks.** Writes SMF Format 1 at `score.tpq`. Track 0 holds score-level meta events (an empty score still writes a valid Format 1 file with Track 0). Each track with at least one exportable event (non-silent note, control, pitch bend or non-empty lyric) becomes one MIDI track; tracks with no exportable events are omitted.
- **Channels.** Setting `track.channel` (`0..15`) pins the exported MIDI channel (`is_drum=True` requires `None` or `9`). Tracks with `channel=None` use channel 9 when `is_drum=True`, and otherwise cycle through unpinned melodic channels in `0..8, 10..15` (or all 15 if every melodic channel is pinned). Pure lyric-only tracks with default metadata (`program == 0`, `not is_drum`, `channel is None`) emit no `ProgramChange`.
- **Notes and same-tick order.** Silent notes (`velocity == 0` or `duration == 0`) and empty-text lyrics and markers are skipped. At any equal tick, Track 0 emits `TimeSignature`, `KeySignature`, `Tempo`, then `markers`; each instrument track emits `Track Name` (tick 0 only), `lyrics`, Bank Select (`CC0`/`CC32`), `ProgramChange` (at tick 0, at each track's first event and merged channel transitions when distinct-program tracks share a channel, and re-emitted after any mid-track Bank Select), remaining `ControlChange`, `PitchBend`, `NoteOff`, then `NoteOn`, keeping list order within each kind. The writer sorts copies stably, so the score need not be sorted beforehand.
- **Sustain pedals.** Write sustain as CC64 in `track.controls`; `track.pedals()` is a read-only derived view.
- **SMF limits.** `tpq` outside `1..32767`, `mspq > 16777215`, or any negative event time raises `ValueError`. A note `end()` overflowing `int32`, a delta or VLQ length `>= 2^28`, more than `65535` MIDI tracks, or an `MTrk` chunk over `UINT32_MAX` bytes raises `OverflowError`.

Reading back an exported file matches the source (converted to `Tick`, without silent notes, empty lyrics/markers, or empty tracks, once sorted) when no same-pitch notes in one track are nested inside each other and same-tick `CC0`/`CC32` already precede other controls.

## ABC

ABC notation is packaged separately in `symusic-abc` (GPL-2.0-or-later):

```bash
pip install "symusic[abc]"
```

Without it, calling `Score.read_abc`, `Score.from_abc`, `score.write_abc` or `score.to_abc` raises `ImportError` with an install hint. `ABCConversionWarning` lives in core `symusic` so warning filters work without importing the companion package.

<!-- docs-test: skip, requires optional symusic[abc] extra -->
```python
from symusic import Score

score = Score.read_abc("tune.abc")
abc_text = score.to_abc()
score.write_abc("out.abc")
```

- `Score.read_abc(path_or_stream, *, ttype=Tick, tune=None)` and `score.write_abc(path_or_stream)` accept a path (UTF-8) or a UTF-8 text stream (`TextIO`, yielding/accepting `str`). `Score.from_abc(text, *, ttype=Tick, tune=None)` and `score.to_abc()` work on strings in memory. ABC readers do not take `overflow=`.
- `tune=None` reads the first tune; an integer `tune=N` selects the tune whose `X:` field has decimal value `N` (missing tune raises `ValueError`; `bool` or non-integer raises `TypeError`).
- `from_abc` and stream `read_abc` forbid all host-file includes (`%%abc-include`); path `read_abc(path)` restricts auxiliary includes to canonical relative paths inside `path.parent`.
- Converter diagnostics emit `symusic.ABCConversionWarning` (filter with Python's standard `warnings` module). Parse failures raise `symusic.ParseError`.

## Pickle

Scores, tracks, events and lists support `pickle`. Containers pickle into validated contiguous column buffers; a single event pickles as its constructor arguments. Pickles are fast for multiprocessing and local caches within one symusic release; unpickling a container from an incompatible version raises `ValueError`, and alias identity is not preserved. Use MIDI or Parquet (via Apache Arrow) for cross-version storage.

```python
import pickle
from symusic import Score

score = Score.read_midi("song.mid")
restored = pickle.loads(pickle.dumps(score))
assert restored == score
```

[datasets.md](datasets.md) shows a multiprocessing pipeline.

## Apache Arrow and Parquet interchange

`Score`, `EventList` and `score.notes_arrow()` implement the zero-dependency Apache Arrow PyCapsule protocol (`__arrow_c_array__` and `__arrow_c_stream__`), interoperating directly with PyArrow, Polars, DuckDB and Parquet:

```python
from symusic import EventList, Note, Score

score = Score.read_midi("song.mid")
rebuilt = Score.from_arrow(score)
notes = EventList.from_arrow(Note, score.tracks[0].notes)
assert rebuilt == score and notes == score.tracks[0].notes
```
