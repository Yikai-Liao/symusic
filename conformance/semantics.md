# Shared Semantics

Rules that every symusic binding reproduces: the C++20 core, the Python package, and the TypeScript/Wasm and Go bindings that follow. A binding that disagrees with this contract has a bug.

## Time units and precision

A score stores every time in one unit:

| Unit | Storage | Meaning |
|---|---|---|
| `Tick` | `i32` | MIDI ticks; `tpq` ticks per quarter note |
| `Quarter` | `f32` | Quarter notes |
| `Second` | `f32` | Seconds |

Storage stays 32-bit, because note lists dominate memory and a wider time field would double the size of a `Note`. A float time `t` has a spacing of `2^(floor(log2 t) - 23)` to the next representable value; one rounding is off by at most half of it:

| `Second` time | Spacing | At 48 kHz |
|---:|---:|---:|
| 60 s | 3.8 µs | 0.18 sample frames |
| 600 s | 61 µs | 2.9 sample frames |
| 3600 s | 244 µs | 11.7 sample frames |

At `8192` quarters (68 minutes at 120 qpm) a `Quarter` time has a spacing of `1/1024` quarter (`0.9375` ticks at `tpq = 960`); from `16384` quarters (~137 minutes at 120 qpm) upward the spacing reaches `1/512` quarter (`1.875` ticks), coarser than one tick at `tpq = 960`. Work that needs uniform grid resolution across multi-hour timelines keeps `Tick` times (at 120 qpm and `tpq = 960`, one tick equals 25 sample frames at 48 kHz; choose `tpq` for the grid precision needed).

Intermediate computation runs in wider types to avoid `f32` narrowing before the final conversion or frame rounding:

- Tempo-map arithmetic (conversion between units, beat positions) runs in `f64`.
- Rendering maps a `Tick` time to a sample frame in `f64` directly, without passing through an `f32` second.
- The MIDI reader accumulates absolute ticks in `u64`; a time beyond the `i32` range of `Tick` raises `OverflowError`.

## Numeric input

Each value is checked once where it enters an object: constructors, setters, `from_numpy`, readers, and operations that compute a new field value. Nothing is clamped or wrapped silently. The table uses Python input types and exception names.

| Value | Accepted | Rejected |
|---|---|---|
| `Tick` time or duration | Integers, including any type with `__index__` such as NumPy integers | A float, even `1.0`, or a `bool`: `TypeError`. Outside `i32`: `OverflowError` |
| `Quarter` or `Second` time or duration | Integers and floats (rejecting `bool`) | A `bool`: `TypeError`. NaN or infinity: `ValueError`. Outside the finite `f32` range: `OverflowError` |
| Duration | `>= 0` | Negative: `ValueError` |
| Musical integer (`pitch`, `velocity`, `program`, controller `number` and `value` in `0..127`; `pitch_bend` in `-8192..8191`; `fifths` in `-7..7`; `numerator` in `1..255`; `denominator` a power of 2 in `1..128`; `mspq` in `1..INT32_MAX`; `tpq` in `1..INT32_MAX`) | Integers within the field's range, including any type with `__index__` such as NumPy integers | A float or a `bool`: `TypeError`. Outside the range, whatever its size: `ValueError` |

In JavaScript, `1` and `1.0` are the same `number` and both are valid ticks. Check that each input is an integer within the field's range before narrowing to a typed array or a Wasm argument.

A `from_numpy` column follows the rule of its field, and every row is checked before any event is built. Arithmetic that leaves a type's range, such as `shift_time` past the `i32` limit, raises `OverflowError`. Writing a public C++ field directly is the one unchecked path; encoders check every value they write.

## Converting between units

`to(unit)` and `resample(tpq)` map times through the tempo map. Before the first tempo the tempo is 120 qpm (`mspq = 500000`); among tempos at the same time, the last in list order is in effect.

- **Each endpoint maps on its own.** A note's onset and end are mapped separately and its duration is the mapped end minus the mapped onset, so a note that crosses a tempo change gets the right length. A duration is never scaled by the tempo at its onset.
- **Time zero is fixed.** Time `0` maps to `0` in every unit, and other times integrate the tempo map outward from zero, so a score holding negative times mid-edit converts by the same rule.
- **Rounding to `Tick`** takes the exact `f64` value and rounds half away from zero.
- **`min_duration`** applies last, in the target unit: a converted duration below it is raised to it. The default `0` sets no floor, a negative value raises `ValueError`, and a raised duration may overlap the next note.
- **`resample(tpq)`** converts from the source unit to `Tick` at the new resolution in one step, so a `Quarter` or `Second` score is rounded once. It returns a new score even when the resolution is unchanged, and the floor still applies.
- **A `Second` score keeps seconds.** Its tempo events matter only for conversion: editing them changes what the times mean in quarters, not where they are in seconds. In a `Tick` or `Quarter` score, editing a tempo moves the derived seconds instead.

## Bounds and emptiness

- `start()` is the earliest time of any event, and `end()` the latest end, where a note ends at `time + duration` and other events at `time`. A track scans its notes, controls, pitch bends and lyrics; a score adds its tempos, time signatures, key signatures and markers. Pedals are derived from CC64 controls and add nothing.
- Lists and tracks without events do not take part. A score or track without events has `start() == end() == 0`.
- `Track.is_empty()` is true when the track has no events; its name and program do not count.
- `Score.is_empty()` is true when no list of the score or of its tracks holds an event. Tracks without events do not make a score non-empty.
- `Note.is_silent()` is true when `duration == 0` or `velocity == 0`.

## Sort keys

`sort()` is stable: events with equal keys keep their relative order. The default keys are ascending tuples:

| Event | Key |
|---|---|
| `Note` | `(time, duration, pitch, velocity)` |
| Every other event | `time` |
| `Track` in a `TrackList` | `(is_drum, program, name, note count)` |

Because `ControlChange` sorts stably by `time` alone (neither `number` nor `value` is part of the key), same-time controller sequences—a CC64 release and press, Bank Select MSB/LSB (`CC0`, `CC32`), or RPN/NRPN selection followed by Data Entry (`CC101`, `CC100`, `CC6`)—stay in the order they were written. String keys (`Track.name`) compare lexicographically by **Unicode scalar value (code point)** order—matching unsigned UTF-8 byte order in C++ (`std::string::operator<`) and Python `str <`, while JS/TS compares code points rather than raw UTF-16 code units so supplementary-plane characters (`>= U+10000`) sort identically across every binding. Descending order (`reverse=True`, `SortOrder::Descending`) reverses the comparison and keeps equal keys in their original order, as `list.sort(reverse=True)` does. `Score.sort()` and `Track.sort()` sort every unique contained event list once and keep the track order. A sort computes every key first and then reorders once, so a key function that raises leaves the list unchanged.

## Beats and downbeats

`score.beats(start=0)` and `score.downbeats(start=0)` return beat and bar-start positions inside the half-open interval `[start, end())`, computed in `f64` quarters through the score's time-signature timeline and converted back to the score's `ttype` (rounding `Tick` half away from zero):

- **Validation & empty result.** `start` follows [numeric input](#numeric-input) (`ValueError` on NaN/Inf). If `score.is_empty()` or `start >= end()`, both methods return an empty sequence (1-D `np.ndarray` in Python, `vec<unit>` in C++, empty `Array` in JS).
- **Default & active meter.** Before the first `TimeSignature` event, the meter defaults to `4/4` (beat step `1.0` quarter, `4` beats per bar). Among multiple `TimeSignature` events at the same timestamp (within the float tolerance below for `Quarter`/`Second`), the **last** in list order is active (matching `Tempo` and `clip`).
- **Simple vs compound meter.** A time signature `numerator / denominator` is compound when `numerator % 3 == 0 && numerator != 3` (e.g., `6/8`, `9/8`, `12/8`), giving beat step `12.0 / denominator` quarters and `numerator / 3` beats per bar; otherwise it is simple, giving beat step `4.0 / denominator` quarters and `numerator` beats per bar.
- **Time signature changes & snapping.** Stepping starts at `start` in `f64` quarters using the meter active at `start`. Because `Quarter` and `Second` timestamps are stored in `f32`, float-unit scores use a tolerance `tol = 1e-4` quarters (exact `tol = 0` for `Tick` arithmetic in `f64` where integer ticks are exact) for active-meter lookup at `start`, equal-time `TimeSignature` grouping, change-point snapping (`next_beat >= t_ts - tol`), and upper-bound exclusion (`< end() - tol`). When the next stepped beat reaches or passes a later `TimeSignature` change timestamp `t_ts`, the beat snaps to `t_ts`, resets the bar phase (so `t_ts` is a downbeat), and continues with the new meter. Beats strictly before `end()` (minus `tol` for float units) are kept; a beat landing at or beyond `end()` is excluded. `downbeats(start)` emits the bar-start subset (`beat_index % beats_per_bar == 0` within each meter segment) from that exact timeline.
- **Grouping.** Equal-time grouping compares each `TimeSignature` with the first event of its group, so the tolerance does not chain.

## Shifting

`shift_time(offset)` moves every event once: every track list and, on a score, its tempos, time signatures, key signatures and markers. `shift_pitch` and `shift_velocity` change every note of every track, drum tracks included. A result outside its range raises (`OverflowError` for time, `ValueError` for pitch and velocity), and the object is then unchanged: no event has moved.

## Clip

`clip(start, end)` selects the part of a score or track inside the half-open window `[start, end)`. It is a selection in the same coordinates: times are not shifted, and `shift_time(-start)` on the result moves it to 0.

**Notes.** A note lying wholly inside the window is kept, and one wholly outside is dropped. A note can stick out on either side: its **head** is the part before `start`, its **tail** the part after `end`. The `head` and `tail` options decide what happens to a note that has one:

| Mode | The note is |
|---|---|
| `drop` | removed |
| `cut` | shortened to start at `start` (head) or end at `end` (tail) |
| `keep` | kept unchanged |

- The defaults, `head = drop` and `tail = keep`, keep the notes whose onset lies in the window, so cutting consecutive windows puts every note in exactly one of them. `tail = drop` keeps only notes lying wholly inside; it cannot be emulated by moving `end`, because notes with the same onset can end at different times.
- A note ending at `start` or starting at `end` touches the window without entering it and is dropped.
- A note with both a head and a tail follows both rules: either `drop` removes it, and each `cut` shortens its side.
- A zero-duration note has neither a head nor a tail; it is kept when its time lies in `[start, end)`.

**Other events.** Controls, pitch bends, lyrics and markers are kept when their time lies in `[start, end)`. Tempos, time signatures and key signatures describe timeline state across every kept note: let `t0` be `min(start, earliest kept note onset)` (earlier than `start` only with `head = keep`) and `t1` be `max(end, latest kept note end)` (later than `end` only with `tail = keep`). Each of the three lists keeps its events inside `(t0, t1)` and gains, at time `t0`, the event in effect there: the last event at or before `t0`, taking the last in list order among equal times. A list with no event at or before `t0` gains nothing, and the default tempo applies there. Carrying the active tempo at `t0` preserves durations inside `[t0, t1)`, not the score's absolute second offset from `0` when `t0 > 0`.

**Edge cases.**

- `start == end` gives an empty window: the result holds no events, not even the state at `start`.
- `start > end`, or a NaN bound, raises `ValueError`.
- Every track is kept, including tracks left without events, so track indexes stay aligned with the source.
- The result shares nothing with the source.

**What clip does not restore.** Controls are selected by time, so a sustain pedal held across `start` loses its press, and the controller, pitch-bend and program state in effect at `start` is not carried into the window. A playable excerpt that carries that state and starts at 0 is a later helper (`excerpt()`, see [ROADMAP.md](../ROADMAP.md)).

## Warping time

`adjust_time(original, target)` maps times through the piecewise-linear function that takes each `original[i]` to `target[i]`. It returns a new object.

- Both anchor lists have the same length, at least 2, and are strictly increasing; their values are finite. Anything else raises `ValueError`. Anchors are in the unit of the object.
- An event outside `[original[0], original[-1]]` is dropped. A note is kept only when its onset and its end both lie inside.
- A note's onset and end are mapped on their own, and its duration is the mapped end minus the mapped onset. `Tick` results round half away from zero.
- Tempo values are unchanged; only event times move. A stretched segment of a `Tick` score therefore plays longer in seconds.
- The tempo, time signature and key signature in effect at `original[0]` are kept at `target[0]`, as [clip](#clip) keeps them at `t0`.

## Copies and references

- Events, tracks and scores compare by value, including their time unit.
- Reference-semantic bindings (Python via `pyvec v0.2`, JS/TS via native JS object references) allow the same event, track, or container handle to appear in multiple slots, while value-semantic bindings (C++, Go) copy elements by value. Across reference-semantic bindings, every operation follows one closed aliasing table:

| Operation | Aliasing & identity contract |
|---|---|
| Counting (`len`, `note_count`), `pianoroll`, `render`, MIDI / Arrow export | **Per slot** — two slots pointing to the same `Note` count/render/export twice; MIDI and Arrow exports are value snapshots that intentionally drop alias identity. |
| `shift_time`, `shift_pitch`, `shift_velocity` | **Once per unique reachable handle** (with atomic rollback on any range/overflow failure). |
| `sort()` | **Once per unique underlying container** (two tracks sharing one `EventList` sort it once). |
| `filtered(pred)` (Python) / `filter(pred)` (JS) | Returns a **new container sharing the selected element handles**. |
| `copy.deepcopy(x)`, `score.copy()`, `track.copy()` (Python) | **Detached from source, preserving internal aliases** (`[n, n]` copies to `[m, m]`) and honoring caller `memo`. |
| Returning transforms (`clip`, `adjust_time`, `to`, `resample`) | **Detached from source with fresh independent elements** (no internal alias sharing in the returned value, even when nothing changes). |
| `pickle` (Python) | **Same-version value snapshot** (containers as validated column buffers, single events as constructor arguments; intentionally drops alias identity; incompatible payloads raise `ValueError`; no cross-version compatibility promise). |

- In a binding that hands out references into lists (Python via `pyvec`, and JS/TS via native JS object references), a reference keeps pointing at the same element through sorting, insertion and deletion of other elements, and an element removed from its list stays valid and keeps its values. Value-semantic bindings (C++, Go) copy elements by value and never hand out a reference that silently moves to another element.

## MIDI export

`to_midi()` writes a Standard MIDI File, format 1, at the score's `tpq`. A `Quarter` or `Second` score is first converted to `Tick` by the [rules above](#converting-between-units).

**Values.** Export raises `ValueError` for a `tpq` outside `1..32767`, a tempo with `mspq` above `16777215`, or an event at a negative time. Export raises `OverflowError` if any note's `end()` (`time + duration`) overflows `i32`, if any consecutive SMF delta time or Meta/SysEx VLQ payload length reaches or exceeds `2^28` (`268,435,456`, the 4-byte VLQ ceiling), if the exported SMF track count (`ntrks`, including Track 0) exceeds `65535` (`uint16_t`), or if any encoded `MTrk` chunk byte length exceeds `UINT32_MAX`. Exporting an empty score (or one with no exportable track events) writes a valid SMF Format 1 file containing Track 0 (the meta track with any score-level meta events and `EndOfTrack`).

**Tracks and channels.** Each track has an optional explicit MIDI channel `Track.channel` (`None` / `std::nullopt` or `0..15`; setting a non-`9` channel when `is_drum` is true raises `ValueError` / `std::invalid_argument`). Each track holding at least one exportable event (a non-silent note, control, pitch bend or non-empty lyric) becomes one MIDI track; tracks without exportable events write no channel messages and are omitted (after validating `program` and `channel`). A track with `channel` set exports on `*channel`; a drum track (`is_drum=True`) with `channel=None` uses channel `9` (zero-based); a melodic track (`is_drum=False`) with `channel=None` auto-allocates in track order across the non-`9` melodic channels (`0–8`, `10–15`) not explicitly pinned by non-empty tracks (falling back to all fifteen melodic channels when all fifteen are pinned), counting channel-emitting auto-allocated melodic tracks only and wrapping after the pool (a pure lyric-only track with `program == 0`, `is_drum == False`, and `channel == None` writes no `Program Change` and consumes no MIDI channel). Names, lyrics and markers are written as UTF-8; lyrics and markers with empty text are skipped, because import skips them. At tick 0, any tick-0 Bank Select controls (`CC0`, `CC32`) on the track precede its initial `Program Change` (`track.program`); when `CC0` or `CC32` appears at a later tick `t > 0`, `Program Change` (`track.program`) is re-emitted immediately after that tick's Bank Select controls so external MIDI 1.0 players activate the bank just as `render()` does.

**Notes & complete same-tick order.**

- Silent notes (`velocity == 0` or `duration == 0`, i.e. `note.is_silent()`) are skipped, matching `render()`: SMF encodes a velocity-0 NoteOn as NoteOff, and a zero-duration NoteOn/NoteOff pair would retrigger external synthesizers and split overlapping same-pitch notes under FIFO pairing.
- At any equal tick `t`, events emit in a complete deterministic order (preserving list order within each kind):
  - **Meta track (Track 0):** `TimeSignature` → `KeySignature` → `Tempo` → `TextEvent` (`markers`).
  - **Instrument tracks:** `Track Name` (`FF 03`, at tick 0 only) → `TextEvent` (`lyrics`) → Bank Select (`CC0`/`CC32`) → `Program Change` (initial at tick 0, scheduled at first event and merged channel program transitions when multiple distinct-program tracks share a channel, or re-emitted after `t > 0` Bank Select) → remaining `ControlChange` → `PitchBend` → `NoteOff` → `NoteOn`.
- The writer orders a copy of each list stably by time. The score need not be sorted, and events at equal times keep their list order.

**Round trip.** Reading the file back with `from_midi` gives the source score, converted to `Tick` and without its silent notes (`is_silent()`) and its empty-text lyrics and markers, once both are sorted, when these hold:

- Every track holds at least one exportable event (a non-silent note, control, pitch bend or non-empty lyric). A track without exportable events writes no channel message and does not come back.
- Any track assigned to MIDI channel `9` has `is_drum == True` (Standard MIDI 1.0 carries no separate drum flag, so `from_midi` classifies channel `9` as `is_drum = True`).
- No two non-silent notes of the same pitch in one track overlap with one inside the other. The reader pairs NoteOn and NoteOff first-in first-out, so a nested note comes back with a different duration.
- At any equal tick on a track, Bank Select controls (`CC0`/`CC32`) already precede non-Bank-Select `ControlChange` events (since export emits same-tick `CC0`/`CC32` immediately before `Program Change` and remaining `ControlChange`s).

Channel sharing does not break the round trip, because the reader groups notes per MIDI track. It matters to players that merge channels across tracks: with more than fifteen melodic tracks, some share a channel and its controller state, and drum tracks always share channel 9.

## MIDI import

- **Pairing.** Within each MIDI track, a NoteOff closes the earliest open NoteOn of the same channel and pitch, across program changes. A NoteOn with velocity 0 is a NoteOff. An unmatched NoteOff is ignored, and a NoteOn still open at the end of the track is dropped.
- **Tracks, Bank Select & lyrics.** Each MIDI track splits into one symusic track per `(channel, program)`, preserving `track.channel = channel` (`0..15`), with the program starting at 0 until a Program Change. Channel 9 gives a drum track (`is_drum = True`, `channel = 9`); a lyric-only MIDI track with no channel messages leaves `channel = None`. Controls and pitch bends follow their channel's current group, and Bank Selects (`CC0`, `CC32`) stay ordinary controls and never split tracks. Two orthogonal rules keep round trips clean without stateful multi-tick buffering:
  1. **Same-tick Bank Select before Program Change:** At any tick (including tick 0), `CC0`/`CC32` immediately preceding a same-tick `Program Change` on the same channel attaches to that target `(channel, program)` group rather than spawning a spurious previous-program track.
  2. **`FF 05` lyrics:** Lyrics collect per MIDI track, whether or not an `FF 20` MIDI Channel Prefix precedes them, and never interact with channel control state. At track finish they attach to the MIDI track's first note-bearing `(channel, program)` group, the one whose first note comes earliest (or, if none, its first `Program Change` group, else `(0, 0)`). Lyrics and markers whose text is empty after decoding are skipped on import.
  `CC64` is channel-wide: after a `CC64 >= 64` press, every `CC64` on that channel goes to the group that received the press, across Program Changes, until a `CC64 < 64` release, which also goes there. Other controls and pitch bends follow the channel's current group. A group with controls or pitch bends but no notes still becomes a track. The tracks split from one MIDI track appear in ascending `(channel, program)` order and all take its Track Name (`FF 03`); MIDI tracks keep file order.
- **Score-level events.** Set Tempo, Time Signature, Key Signature and Marker (`FF 06`) events from any MIDI track go to the score's lists, stably sorted by time. Other Meta events, such as Text (`FF 01`), Copyright (`FF 02`) and Cue Point (`FF 07`), and all SysEx events are dropped.
- **Text encoding.** Valid UTF-8 in Track Name (`FF 03`), Lyrics (`FF 05`), and Markers (`FF 06`) is preserved unchanged. Invalid non-UTF-8 byte sequences (common in legacy Shift-JIS / Latin-1 / GBK MIDI files) are decoded lossily using the **Unicode / WHATWG maximal-subpart** rule—replacing each maximal subpart of an ill-formed UTF-8 sequence with `U+FFFD` (matching Python `bytes.decode("utf-8", errors="replace")` and JS `TextDecoder("utf-8", {fatal: false, ignoreBOM: true})`, which keeps a leading `U+FEFF` as Python does) so Python `str` and JS `string` access never fail with `UnicodeDecodeError` (`minimidi` still preserves raw payload bytes verbatim).
- **Channel byte overflow & invalid Meta events.** With `overflow="raise"` (the default; C++ `ByteOverflow::Raise`), a 7-bit channel data byte above 127 raises `ParseError`; with `overflow="clamp"` (C++ `ByteOverflow::Clamp`) it is clamped to 127 (clamping `PitchBend` LSB and MSB bytes before combining). The first byte after a delta decides framing: a byte above 127 is a status byte, and any other byte starts a running-status message. The rest of the message is read by its data-byte count, so only those bytes can exceed 127, and `overflow` applies to them. Structural errors and semantically invalid Meta events—`SetTempo` with `mspq == 0`, `TimeSignature` with `numerator == 0` or `denominator_pow >= 8` (`denominator > 128`), and `KeySignature` with `fifths` outside `-7..7` or `minor` outside `0..1`—raise `ParseError` in **both** modes.
- **Unsupported input.** SMPTE time division and **SMF Format 2** (which stores independent sequential patterns rather than simultaneous tracks on one timeline) raise `ParseError` in `Score.from_midi` / `read_midi` (`minimidi` still parses Format 2 wire events losslessly).

## Pianoroll

`pianoroll()` exists on `Tick` tracks and scores and returns a new `u8` array owned by the caller.

- Axes are `(mode, pitch, time)` for a track and `(mode, track, pitch, time)` for a score. The mode axis follows the order of `modes`, by default `(frame, onset)`.
- `pitch_range` is half-open, `[low, high)` with `0 <= low < high <= 128`; notes outside it are skipped.
- **Horizon.** Validation runs across **all** notes first: any note at a negative time or negative duration (even with `velocity == 0` or outside `pitch_range`) raises `ValueError`. After validation, the time axis has `last_note_end + 1` cells, where `last_note_end` is the latest `end()` among notes with `velocity > 0` inside `pitch_range` (or `0`, giving `1` cell of zeros, when no such notes exist)—late non-note events such as markers, lyrics, or controls never inflate the pianoroll with trailing zero frames. `last_note_end == INT32_MAX` or a total cell count overflowing `size_t` raises `OverflowError`.
- `onset` writes the cell at the note's time, `frame` fills `[time, end)`, and `offset` writes the cell at its end. A zero-duration note writes its onset and offset cells and no frame.
- A cell holds `1`, or the velocity with `encode_velocity`. Velocity-0 notes are skipped. Where notes overlap, the later note in list order wins.

## Rendering

`render(score)` synthesizes a score of any unit with a synthesizer backend (`Synthesizer` `Protocol` in Python, sharing `RenderOptions` and `AudioBuffer` from `audio.h`). A `Tick` or `Quarter` score is converted to sample frames in `f64` through its tempo map.

### Universal `Synthesizer` & `RenderOptions` contract (all backends)

- **Output layout & validation.** Returns `f32` samples shaped `(sample_frames, channels)` (interleaved `L, R, ...` in C++; stereo `channels=2` by default, mono `(sample_frames, 1)` averages L and R). Silent notes (`velocity == 0` or `duration == 0`) are skipped. Any event at a negative time in any track or score list raises `ValueError`; shift the score first.
- **Length.** With `sample_frames = N`, the output has exactly `N` frames whatever the score's length: synthesis continues up to `N`, events at or after `N` do not sound, notes still sounding at `N` stop at `N` without a fade, `tail_seconds` is ignored, and an empty score gives `N` frames of silence. Without `sample_frames`, the backend chooses the length and renders `tail_seconds` (default `1.0`, `>= 0`, finite) after the last event it schedules.
- **Independence & windows.** Every render starts from fresh synthesizer state, so concurrent renders on one synthesizer are safe while nothing mutates `score`. Output is not promised bit-exact across platforms, backend versions, or `cpu_cores`. Rendering a [clip](#clip) is not a slice of the full render because pre-window notes, controller/pedal state, and reverb tails are absent; slice a full render where audio must match.

### Backend-specific rendering semantics (`packages/*`)

Controller, sustain, pitch-bend, block-size, and preset-fallback guarantees belong to each backend package (not the minimal `Synthesizer` `Protocol`):

- **`FluidSynth` (`packages/symusic-fluidsynth/`, LGPL-2.1-or-later):**
  - **Channels, controls & same-time order:** Each track renders on its own synthesizer channel so tracks never share controller state; a score with more than 256 tracks holding notes raises `ValueError`. Schedules notes, controls (`CC64` sustain, Bank Select, volume, and all other CCs), and pitch bends, emitting same-time Bank Selects (`CC0`, `CC32`) before `Program Change` (`track.program`) both at time 0 and whenever `CC0`/`CC32` changes mid-track, and reusing [MIDI export](#midi-export)'s instrument-track same-time order (`Bank Select (CC0/CC32)` → `Program Change` → remaining `ControlChange` → `PitchBend` → `NoteOff` → `NoteOn`, preserving list order within each kind). Unclosed `CC64 >= 64` presses are not released automatically at `end()`, so held notes ring or decay through `tail_seconds`.
  - **Bank & GM fallback:** A melodic track starts at bank `0`, updates its SoundFont bank from `CC0` (FluidSynth's default GS/SoundFont mapping `bank = CC0` in `0..127`; `CC32` is forwarded as a controller without shifting the SoundFont bank), and selects `(bank, program)`, falling back to `(0, program)` and then `(0, 0)` (General MIDI fallback). A drum track stays locked on percussion bank `128` regardless of `CC0`/`CC32` and selects `(128, program)`, falling back to `(128, 0)` (Standard Kit); if `(128, 0)` is absent, drum notes stay silent rather than playing a melodic instrument. Only a SoundFont with no melodic `(0, 0)` preset when rendering a melodic track raises `ValueError`.
  - **Block timing:** Processes audio in FluidSynth blocks (`B = 64` frames by default, `1.33 ms` at 48 kHz). An event schedules at `B × ceil(frame / B)` (late by less than one block); a note ends at `max(B × ceil(off / B), on_scheduled + B)` unless cut earlier by `sample_frames` (lengthening a sub-block note to one block). Audible onset also depends on the instrument's attack inside the SoundFont.

## Audio buffers and WAV

A rendered buffer holds `f32` samples, interleaved by frame (`L, R, L, R, ...` for stereo); its length in frames is its `sample_frames`. Mono is the average of the left and right channels. Samples are not normalized and may exceed `[-1, 1]`; `gain` sets the level.

WAV output (`to_wav`, `write_wav`) checks the buffer first: one or two channels, a whole number of frames, a positive sample rate and only finite samples. Any other buffer raises `ValueError`. The two encodings are:

| Encoding | WAV format | Sample |
|---|---|---|
| `pcm16` (default) | PCM, 16-bit little-endian | The sample clamped to `[-1, 1]`, widened to **`f64`** (`static_cast<double>(clamp(s, -1.0f, 1.0f)) * 32767.0`), and **rounded half away from zero** to `i16` (matching `Tick` rounding and `qpm_to_mspq`, avoiding `f32` multiply tie drift) |
| `float32` | IEEE float, 32-bit little-endian | The sample unchanged |

Output beyond the 4 GiB limit of a RIFF file, or a `sample_rate` whose WAV byte rate (`sample_rate × channels × bytes_per_sample`) exceeds `UINT32_MAX`, raises `OverflowError`. `write_wav` reports file errors as an `OSError` subclass chosen by `errno`.
