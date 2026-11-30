---
title: Bindings
---

<TrackBanner
  track="Bindings"
  version="Python & Ext ABI 0.7 · Multi-Host 0.8+"
  versionTone="blue"
  title="Language Bindings"
  summary="Python 0.7 uses pyvec v0.2 for stable element handles, exchanges scores through c_score_abi.h and Score.from_c_score, and loads optional synthesis and ABC packages through PEP 562. In 0.8+, Node.js, Bun and browsers share TypeScript score objects and a Wasm MIDI codec. Go holds its own score objects and calls the C99 engine through cgo."
/>

<div class="rev-strip">
  <span><strong>Direct header links:</strong> <a href="/headers.html#symusic-c-abi">0.7 <code>include/symusic/c_score_abi.h</code> &amp; <code>c_score.h</code></a> · <a href="/headers.html#symusic-c-engine">0.8+ <code>bindings/c/include/symusic_c.h</code></a> · <a href="/headers.html#pyvec-hpp"><code>pyvec.hpp</code></a> · <a href="/headers.html#meta-standards">Meta-standards</a></span>
</div>

<TabGroup
  :tabs="[
    { id: 'py-diff', label: 'Python 0.6 ↔ 0.7 Diffs' },
    { id: 'py-ref',  label: 'Python Types, Refs & Copies' },
    { id: 'ext-abi', label: '0.7 Extension ABI' },
    { id: 'multi',   label: '0.8+ Multi-Host' }
  ]"
>

<template #py-diff>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="Split in-memory codecs (from_midi / to_midi, from_abc / to_abc) from per-format file and stream I/O (read_midi / write_midi for binary streams, read_abc / write_abc for UTF-8 text streams, no unified from_file / to_file); overflow=&quot;raise&quot; is default; resample() (ticks per quarter, tpq) rounds once."
>
<template #old>

```python
from symusic import Score, TimeUnit

score = Score("piece.mid")
dirty = Score.from_file("raw.mid", fmt="midi", sanitize_data=True)
sec = Score.from_other(score, TimeUnit.second)
resampled = sec.resample(tpq=480, min_dur=1)

if not resampled.empty():
    beats = resampled.get_beats(start_time=0)
    print(resampled.tpq, resampled.note_num())
    resampled.dump_midi("out.mid")
```

</template>
<template #new>

```python
from symusic import Score, Second

score = Score.read_midi("piece.mid")
dirty = Score.read_midi("raw.mid", overflow="clamp")
sec: Score[Second] = score.to(Second)
resampled = sec.resample(480, min_duration=1)

if not resampled.is_empty():
    beats = resampled.beats(start=0)
    print(resampled.tpq, resampled.note_count())
    resampled.write_midi("out.mid")
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="Pass plain Python lists directly; Note velocity defaults to 64; KeySignature uses fifths + minor; Tempo takes quarters per minute (qpm) or microseconds per quarter (mspq)."
>
<template #old>

```python
from symusic import Score, Track, Note, Tempo, KeySignature, TextMeta
from symusic.core import NoteTickList

score = Score.from_tpq(960)
score.tempos.append(Tempo(0, mspq=500_000))
score.key_signatures.append(KeySignature(0, 0, 0))
score.markers.append(TextMeta(0, "Intro"))

notes = NoteTickList([Note(0, 480, 60, 64), Note(480, 480, 64, 80)])
track = Track.empty("tick")
track.notes = notes
score.tracks.append(track)
```

</template>
<template #new>

```python
from symusic import KeySignature, Note, Score, Second, Tempo, TextEvent, Tick, Track

score: Score[Tick] = Score(
    tpq=960,
    tempos=[Tempo(0, 120.0)],
    key_signatures=[KeySignature(0, 0, minor=False)],
    markers=[TextEvent(0, "Intro")],
    tracks=[Track("Piano", notes=[Note(0, 480, 60), Note(480, 480, 64, 80)])],
)
intro = Note(0.0, 0.5, 60, ttype=Second)
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="No inplace= flags; sort / shift_* mutate in place (return None); clip absorbs trim."
>
<template #old>

```python
transposed = score.shift_pitch(2, inplace=False)
score.sort(inplace=True)
w1 = track.clip(0, 1920, clip_end=True)
w2 = track.trim(960, 2880, start_mode="truncate", end_mode="truncate")
w2.shift_time(-960, inplace=True)
track.notes.filter(lambda n: n.velocity >= 40, inplace=True)
```

</template>
<template #new>

```python
transposed = score.copy()
transposed.shift_pitch(2)  # in-place -> None
score.sort()  # stable in-place -> None
w1 = track.clip(0, 1920, tail="drop")
w2 = track.clip(960, 2880, head="cut", tail="cut")
w2.shift_time(-960)
track.notes = track.notes.filtered(lambda n: n.velocity >= 40)
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="Unified EventList.from_numpy; single download_soundfont(); render() returns (frames, channels)."
>
<template #old>

```python
import symusic
from symusic import BuiltInSF3, Note, Synthesizer

arr = track.notes.numpy()
rebuilt = Note.from_numpy(arr["time"], arr["duration"], arr["pitch"], arr["velocity"])
sf_path = BuiltInSF3.MuseScoreGeneral().path(download=True)
synth = Synthesizer(sf_path=sf_path, sample_rate=48000, quality=4)
audio = synth.render(score, True)  # (2, frames)
symusic.dump_wav("out.wav", audio, 48000)
```

</template>
<template #new>

```python
from symusic import EventList, FluidSynth, Note, Tick, download_soundfont, write_wav

# Requires: pip install "symusic[fluidsynth]" (LGPL-2.1-or-later)
cols = track.notes.to_numpy()
rebuilt = EventList.from_numpy(Note, **cols, ttype=Tick)
synth = FluidSynth(download_soundfont(), sample_rate=48000, interpolation="highest")
audio = synth.render(score)  # (frames, 2), copying snapshot via __symusic_c_score__()
soundtrack = synth.render(score, sample_frames=30 * 48000)
write_wav("out.wav", audio, 48000)  # pure-MIT WAV; or soundfile.write for FLAC/MP3
```

</template>
</SideBySide>

</template>

<template #py-ref>

| Area | 0.6 | 0.7 |
|---|---|---|
| Imports | `symusic.core`, `factory`, `types`, `soundfont` | Top-level `symusic` only (`_core`, `_soundfont` private) |
| `ttype` | Strings `"tick"`, `TimeUnit.tick` | Marker classes `Tick` / `Quarter` / `Second` (`Score[Second]()` raises `TypeError`) |
| Containers | 24 concrete classes (`NoteTickList`, …) | Generic `EventList[Note[Tick]]` + `TrackList[Tick]` (never equals plain `list`) |
| Object model | Subclassable, no weakref | All `@final` (no `__dict__`); `Score` / `Track` support `weakref`; `Tempo.__match_args__ == ("time", "qpm")`; `isinstance(x, Score[Tick])` raises `TypeError` (use `isinstance(x, Score) and x.ttype is Tick`) |
| Format I/O & Streams | `Score(path)`, `from_file()`, `dump_*()`, `dumps_*()` | In-memory `from_midi`/`to_midi` vs file & stream `read_midi`/`write_midi` (paths or binary streams, `overflow="raise" \| "clamp"` applies to MIDI only; caller-closed; short writes). In-memory `from_abc`/`to_abc` pair with file & stream `read_abc`/`write_abc` (paths (decoded and encoded as strict UTF-8) or **UTF-8 text streams**, no `overflow` flag; `from_abc` / `read_abc` take keyword-only `tune: int \| None = None`: `None` reads the first tune, and an integer reads the tune whose `X:` field has that decimal value (leading zeros ignored); a `bool` or non-integer raises `TypeError`, and a missing tune raises `ValueError`; `from_abc` & `read_abc(stream)` forbid all host-file includes while `read_abc(path)` only packs the files named by the main file's own `%%abc-include` / `%%MIDI ptstress` directives at canonical relative paths under `path.parent`) and delegate lazily via a fixed 2-function bridge (`symusic_abc.abc_to_midi(abc_text, *, tune=None, base_dir=None)` / `midi_to_abc(midi_bytes)`) to separately packaged GPL-2.0-or-later `symusic-abc` (`pip install "symusic[abc]"`, `>=0.7,<0.8`, zero-`/tmp` per-call subprocesses over anonymous pipes via a compile-time `memfs` overlay on unmodified `abcmidi` with an `exit(1)` completeness gate (`output_closed == 1` and the bridge finds an `MThd` header, every declared `MTrk` ending with `EndOfTrack`, and no trailing bytes), Windows `_O_BINARY`, Python limits on bundle file count and total input bytes and a subprocess timeout, and `memfs` limits on virtual output and `stderr` bytes, raising `ImportError` if absent), keeping the default `symusic` wheel pure MIT. A missing or unpacked helper surfaces as an `abcmidi` diagnostic. |
| Sustain Pedals | Stored `track.pedals` list | Single truth in Control Change 64 (`CC64`) inside `track.controls`; `track.pedals() -> tuple[Pedal, ...]` derives closed pairs on demand (repeated presses merge, unclosed omitted; `clip` selects controls by timestamp) |
| Third-party C99 ABI | None (required C++ ABI coupling) | Arrow/DLPack-style `PyCapsule("symusic_c_score")` **frozen as ABI `v1` in 0.7** (`SYMUSIC_C_ABI_VERSION == 1`): `score.__symusic_c_score__()` + `Score.from_c_score(obj)` (accepting protocol objects or raw capsules) + `symusic.get_include()` (`c_score_abi.h`, zero-dep C99) |

<RefCopySvg />

<DetailBox title="NumPy dtypes, Exception Map & Global Interpreter Lock (GIL) / Reentrancy Guards">

| Fields | NumPy `dtype` | Notes |
|---|---|---|
| `time`, `duration`, `beats()` / `downbeats()` | `int32` (`Tick`) / `float32` (`Quarter`/`Second`) | Independent 1-D copy snapshots (`beats()` / `downbeats()` return 1-D `np.ndarray`) |
| `pitch`, `velocity`, `fifths` | Signed `int8` | `np.diff` of `0..127` values never wraps |
| `number`, `value` (CC), `numerator`, `denominator` | `uint8` | `TextEvent` raises `TypeError` |
| `value` (PitchBend), `mspq` (microseconds per quarter) | `int32` | `KeySignature.minor` exports as `bool` |

| Failure Category | Python Exception |
|---|---|
| Wrong type / float for an integer field or `bool` for any numeric field / mismatched `ttype` | `TypeError` |
| Out-of-range value / NaN / Inf / callback structural mutation | `ValueError` |
| Malformed MIDI / ABC, SMF Format 2 / SMPTE, or MIDI `overflow="raise"` byte `> 127` | `symusic.ParseError` (`ValueError` subclass) |
| Missing optional companion (`symusic[fluidsynth]`, `[abc]`) | `ImportError` (with install hint) |
| Time or WAV arithmetic overflow / List index | `OverflowError` / `IndexError` |
| File I/O / External tool or missing FluidSynth shared library | `OSError` (by `errno`) / `RuntimeError` |

- **Typing & Concurrency**: Installed wheels ship PEP 561 `py.typed` and pass `mypy` and `pyright` (`ty` runs advisory until post-1.0); PEP 702 `.pyi` deprecations use typeshed-bundled `typing_extensions.deprecated` (zero runtime dependency on Python 3.10–3.12). Optional `FluidSynth` stays out of `__all__` and types via `try: from symusic_fluidsynth import FluidSynth as FluidSynth / except ImportError: pass` in `symusic/__init__.pyi` (full typing when `[fluidsynth]` is installed; when `[fluidsynth]` is absent, `from symusic import FluidSynth` errors in `pyright`, degrades to `Any`/`Unknown` in `mypy`/`ty`, and raises `ImportError` at runtime). Targets standard GIL CPython; `render()` snapshots events under GIL then releases GIL; `sort(key=...)` and `filtered(fn)` enforce reentrancy guards (`ValueError` on structural mutation). `SYMZ v2` pickle keeps `zpp_bits` privately inside `bindings/python/` (same-version compatibility only, intentionally drops alias identity; its header carries schema version `2`, and `__setstate__` rejects any other schema version with `ValueError`).

</DetailBox>

</template>

<template #ext-abi>

### How the Two C99 Headers Relate

| Header | Ships | Links `libsymusic`? | Role & Consumer |
|---|---|---|---|
| `include/symusic/c_score_abi.h` | **0.7** (**frozen `v1`**) | **No** (copy-paste or `symusic.get_include()`) | **Simple copying Array of Structures (AoS) snapshot (nouns):** permanently frozen as ABI `v1` in 0.7 (`SYMUSIC_C_ABI_VERSION == 1`); defines `SymusicCScore` with real typed pointers (`const SymusicCNote*` 12 B, other numeric events 8 B, Arrow offsets for UTF-8 strings) inside one self-contained arena freed by `release(self)`, borrowed vs owned states, plus stateless domain helpers. Zero C++ ABI coupling, zero `const void*` + `memcpy` accessor ceremony, and zero `PyVec` CoW pins; an incompatible layout would ship under a new capsule name |
| `bindings/c/include/symusic_c.h` | **0.8+** | **Yes** (`libsymusic_c`) | **Pure-MIT engine functions (verbs):** `#include`s `<symusic/c_score_abi.h>` and takes/returns `SymusicCScore` directly for MIDI codecs & WAV (zero opaque handles; Go `cgo` / Rust / C). Optional synth packages (`packages/symusic-fluidsynth/`) ship their own C99 headers taking `const SymusicCScore*` directly |

### Why a Simple Copying AoS Snapshot?

| Path | Copying AoS Snapshot (0.7 Design) | If Zero-Copy Borrow / SoA Were Used |
|---|---|---|
| **Python / C++ → FluidSynth** | One contiguous linear copy into real `SymusicCNote*` arrays; completely immune to later Python edits or `del score`. One linear copy into a contiguous arena costs little next to audio rendering, and that cost is accepted. | Requires `const void*` + 7 `memcpy` accessors, atomic `PyVec::FlatPin` CoW fences, and `CScoreView` borrow traps |
| **External extension → `Score.from_c_score`** | Single linear validation + copy into `std::vector` / `Flat PyVec` (**no transpose, zero cross-allocator UB**) | SoA builds 4 arrays then re-interleaves into 12 B structs |
| **Variable-length text (`lyrics`/`markers`) & NumPy** | Arrow offsets used only for UTF-8 strings (avoids N allocations); NumPy keeps `to_numpy()` | Forces every numeric event into split columns |

### Score Interchange by Host

| Host / Extension | `SymusicCScore` Carrier | Helper & Algorithm Reuse |
|---|---|---|
| **C++** (0.7) | `to_c_score(const Score<T>&)` (`OwnedCScore`) / `score_from_c_score(const SymusicCScore& \| OwnedCScore&&)` | `find_package(symusic)` uses the full static C++20 core directly |
| **Python** (0.7) | `PyCapsule("symusic_c_score")` → `"used_symusic_c_score"` (copying snapshot via `__symusic_c_score__()` / `Score.from_c_score(obj)` accepting protocol objects or raw capsules) | `import symusic` runs `to()`, `clip()`, `pedals()`, `pianoroll()` natively (0.8+ adds optional `symusic._C_API`) |
| **Go** (0.8+) | `cgo` passes `SymusicCScore` synchronously to `libsymusic_c` | Native Go `Score` methods + `libsymusic_c` for codecs/WAV |
| **JavaScript** (Node.js, Bun, browsers, 0.8+) | `Score` objects and typed event columns (`toColumns()` / `EventList.fromColumns()`) | TypeScript edits the score. For Wasm calls the binding packs a snapshot into the consuming module's memory. |
| **Rust** (0.8+) | `#[repr(C)]` mirror crate built for the consumer's target | Native consumers link `libsymusic_c`. |
| **Wasm C/C++ extension** (0.8+) | `const SymusicCScore*` reads records in the same linear memory | Transfer the event data to an independent memory or Worker and rebuild the descriptors there. Release owned exports through the producer. |

### Ownership & Lifetime Safety Contract

| Boundary | Structural Safety Guarantee |
|---|---|
| **Frozen `v1` layout, borrowed vs owned states, `symusic_c_score_move` & `PyCapsule` shell/arena split** | `c_score_abi.h` is **permanently frozen as ABI `v1` in 0.7** (0.7.x / 1.x never change `v1`; an incompatible layout would ship under a new capsule name). Valid structs are either **owned snapshots (`release != NULL`)** or **synchronous borrowed views (`release == NULL && private_data == NULL`)**; `release == NULL && private_data != NULL` is rejected. `release(self)` frees **only** `private_data` (never `free(self)`), then zero-initializes `*self` as `symusic_c_score_move` does, so a released snapshot fails validation (`struct_size == 0`); it never relies on `&self`. Ownership transfer uses `symusic_c_score_move(&dst, &src)` (struct zero-init `{0}`/`{}`, never `memset` over function pointers). In Python `PyCapsule` hand-off, the **capsule destructor** always frees the heap-allocated `SymusicCScore` shell (after calling `ptr->release(ptr)` if non-`NULL`); consumers validate name (`"symusic_c_score"`), `struct_size == sizeof(SymusicCScore)`, `abi_version == 1`, and `release != NULL` **before** calling `symusic_c_score_move(&local, ptr)` + renaming `"used_symusic_c_score"`, taking only `private_data` + `release` and never calling `free(ptr)`. Header failures leave the capsule unconsumed for the producer’s destructor. Double-consume raises `ValueError`. |
| **C++ compile-time escape prevention** | `include/symusic/c_score.h` provides minimal C++20 RAII wrappers over pure-C99 `c_score_abi.h`: `to_c_score(const Score<T>&)` returns move-only `OwnedCScore` (with `from_raw(SymusicCScore&&)`, `explicit operator bool()`, and `.release_ownership() &&`). `OwnedCScore::get()` is **`const &` with `const && = delete`**, blocking temporary dangling pointers (`to_c_score(s).get()` fails to compile). No `CScoreView` or borrowing pointers into live `std::vector`s. |
| **Python & C++ snapshot isolation** | Every export copies `Score` into one self-contained arena in `private_data` (`release()` frees the arena with **zero `PyObject*` and zero GIL**). Subsequent Python/C++ edits, `sort()`, or `del score` never affect in-flight renders or consumers. |
| **Defensive validation, alignment, UTF-8, overflow checks & `release()` ownership** | Validation checks exact `struct_size == sizeof(SymusicCScore)`, `abi_version == 1`, `flags == 0`, `tpq >= 1`, `ttype <= 2`, ownership state (`!(release == NULL && private_data != NULL)`), non-`NULL` pointers when `count > 0` (and `name != NULL` when `name_len > 0`), **natural alignment on every non-empty typed pointer**, **valid UTF-8 on `track.name` as well as `lyrics`/`markers`**, `is_drum <= 1`, `minor <= 1`, **overflow-checked `count * sizeof(T)` (`symusic_c_mul_overflow`) and `text.count < SIZE_MAX` / `(text.count + 1) * sizeof(size_t)`**, monotonic `utf8_offsets` with `utf8_offsets[0] == 0` when `text.count > 0`, and all field domains, reading real typed `SymusicCNote*` etc. and zero-union `symusic_c_time_to_*()` into mutable `std::vector` / `Flat PyVec` (zero cross-CRT heap UB). **Unit match:** C++ `score_from_c_score<T>` requires `c.ttype == T` (throws `std::invalid_argument` on mismatch; convert explicitly via `to<T>()`). **`release()` rule:** borrowing `score_from_c_score(const SymusicCScore&)` **NEVER** invokes `release()` (owner keeps responsibility); consuming `score_from_c_score(OwnedCScore&&)` and Python `Score.from_c_score(obj)` (after capsule header take-over) invoke `release()` **exactly once** via RAII, even on validation failure. |

### Out-of-Tree Extension Example (0.7)

```python
import symusic, symusic_musicxml, symusic_gpu

# 1. Thin converter plugin returns symusic.Score directly (internally via Score.from_c_score)
score = symusic_musicxml.read_musicxml("bach.mxl")

# 2. Or any third-party object implementing __symusic_c_score__() converts via duck typing
score2 = symusic.Score.from_c_score(third_party_mxl_score)

# 3. Reuse host C++ algorithms, then export a self-contained C99 snapshot via __symusic_c_score__()
sec = score.to(symusic.Second)
audio = symusic_gpu.render(sec, soundfont="gm.sf3")
```

<div class="rev-strip">
  <span><strong>Full C99 header (not collapsed):</strong> <a href="/headers.html#symusic-c-abi">Inspect complete <code>include/symusic/c_score_abi.h</code> + C++ RAII wrappers →</a></span>
</div>

</template>

<template #multi>

<div class="rev-strip">
  <span><strong>0.8+ Open Design:</strong> The TypeScript/Wasm JS facade and Go binding below are <strong>open 0.8+ directions — NOT frozen by 0.7</strong> (0.7 freezes <code>semantics.md</code>, frozen <code>v1</code> <code>c_score_abi.h</code>, and the 0.7 CLI).</span>
</div>

### 4-Host Object Model & C++ Boundary Matrix

| Dimension | C++20 (`0.7`) | Python (`0.7`) | JS / TS · WASM (`0.8+`, open design) | Go `cgo` · C99 ABI (`0.8+`) |
|---|---|---|---|---|
| **Why this model** | Value core; zero overhead | Slow loop + deterministic refcount → `pyvec v0.2` | `Array.push` is by-ref + fast JS engine + no C++ Garbage Collection (GC) finalizers | No `[]` overload + costly per-call `cgo` |
| **Storage & Lifetime** | `std::vector` · RAII (Resource Acquisition Is Initialization) | `pyvec v0.2` · RefCount + Python Stable ABI (`abi3`) wheel | Native TS classes & arrays (GC; `PcmBuffer` avoids Web Audio `AudioBuffer` collision; only `Synthesizer` uses `dispose()`) | Go native structs & `[]Note` (GC; only `Synthesizer` uses `Close()`) |
| **Element Access** | `tracks[1].notes[2].pitch += 1` (`Note&`) | `tracks[1].notes[2].pitch += 1` (survives `sort()`) | `tracks[1].notes[2].pitch += 1` (survives `sort()`); `toColumns()` | `Tracks[1].Notes[2].Pitch += 1` (`12 B` slice) |
| **C++ Core Boundary** | Full core | Full core via `nanobind` | MIDI in the bundled Wasm module. ABC and FluidSynth in optional Wasm packages. | MIDI I/O & FluidSynth via `cgo` / C99 (`SymusicCScore`) |
| **Render Concurrency** | Sync (fresh state per call) | Releases GIL (snapshots under GIL) | Persistent rendering Worker on all three hosts (`AbortSignal` open 0.8 design) | Sync `cgo` over pinned slices |
| **Errors** | C++ exceptions | Python built-in subclasses | JS `Error` + `err.code` (`PARSE`, `RANGE`, `DISPOSED`) | `int32_t` status + `symusic_error_t*` (no Thread-Local Storage, TLS) |

### TypeScript example for Node.js and Bun (0.8+)

Install `symusic` and `@symusic/fluidsynth` to run the MIDI and rendering example.

```ts
import { readFile, writeFile } from "node:fs/promises";
import { Score, init } from "symusic";
import { downloadSoundfont } from "symusic/node";

// 1. Synchronous pure-TS construction & editing (no init(), no Score.free())
const rate = 48000;
const score = new Score({
  ttype: "second",
  tempos: [{ time: 0, qpm: 120 }], // quarters per minute
  tracks: [{ name: "Piano", program: 0, notes: [{ time: 0, duration: 0.4, pitch: 60, velocity: 80 }] }],
});
score.tracks[0].notes[0].pitch += 2; // native JS reference; survives sort()

// 2. MIDI file I/O & FluidSynth synthesis (host reads bytes via fs in Node/Bun or fetch in browser)
const sm = await init();
const loaded = sm.fromMidi(await readFile("piece.mid"), { overflow: "clamp" });
loaded.tracks[0].notes[0].pitch += 1;
await writeFile("out.mid", sm.toMidi(loaded));

using synth = new sm.Synthesizer(await readFile(await downloadSoundfont()), { sampleRate: rate });
const audio = await synth.render(score, { sampleFrames: 30 * rate }); // exact 30 s
await writeFile("music.wav", audio.toWav());
```

<DetailBox title="JavaScript packages, numeric types and errors">

- **Packages and loading (0.8 open design).** The ESM package `symusic` ships the MIT MIDI Wasm module for Node.js, Bun and browsers. TS score objects work synchronously. Explicit optional plugin registration and custom Wasm loader injection (`init({ wasm, fluidsynth, abc })` for bundlers/CSP/offline) are open 0.8 items.
- **Stable Error Matching**: `err.code` is `"TYPE"` (`TypeError`), `"RANGE"` / `"OVERFLOW"` (`RangeError`), `"PARSE"` (`SyntaxError`), `"IO"` / `"UNSUPPORTED"` / `"DISPOSED"` (synthesizer only) (`Error`); cancellation uses `DOMException` matched via `err.name === "AbortError"` (never assigning a string to read-only numeric `DOMException.code`).
- **Wasm memory & unsigned normalization.** Within one linear memory, C code can borrow a packed score. After memory growth, rebuild typed views from the current `memory.buffer`. Independent modules and rendering Workers receive event data and build their own descriptors. Unsigned Wasm return values normalize explicitly via `>>> 0` / `BigInt.asUintN(64, v)`.
- **Integer precision & `PcmBuffer`.** A JS `number` represents every `i32` tick and `u32` field exactly. Validate integer inputs against the field range before writing a typed array or calling Wasm. Use `bigint` for full-width 64-bit integers and for products in video-frame conversion. `Quarter` and `Second` round to `f32`. Rendered audio uses `PcmBuffer` to avoid colliding with the Web Audio global `AudioBuffer`.
- **Column Interop**: JS `toColumns()` / `fromColumns(...)` mirror Python's `to_numpy()` / `from_numpy()` (`EventList` vs plain `Array` + standalone helpers stays open for 0.8).

</DetailBox>

### C99 Engine Library & Go `cgo` Boundary (`bindings/c/`, 0.8+)

Pairs cleanly with 0.7's `c_score_abi.h`: pure-MIT `libsymusic_c` takes and returns `SymusicCScore` directly for MIDI codecs and WAV (zero opaque handles) for Go `cgo`, Rust, and C callers, and may also expose `const SymusicCApiV1*` via Python `PyCapsule("symusic._C_API")`, while optional synth packages (`packages/symusic-fluidsynth/`) expose their own C99 headers taking `const SymusicCScore*` directly. Every `extern "C"` entry catches all C++ exceptions, omits C `enum`, and passes UTF-8 strings/paths as `(const char*, size_t)` rejecting embedded NUL.

<div class="rev-strip">
  <span><strong>Full C99 engine header (not collapsed):</strong> <a href="/headers.html#symusic-c-engine">Inspect complete <code>bindings/c/include/symusic_c.h</code> →</a></span>
</div>

</template>
</TabGroup>
