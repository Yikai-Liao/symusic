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
  <span><strong>Direct header links:</strong> <a href="/headers.html#symusic-c-abi">0.7 <code>include/symusic/c_score_abi.h</code></a> · <a href="/headers.html#symusic-c-engine">0.8+ <code>bindings/c/include/symusic_c.h</code></a> · <a href="/headers.html#pyvec-hpp"><code>pyvec.hpp</code></a> · <a href="/headers.html#meta-standards">Meta-standards</a></span>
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
  summary="Split in-memory codecs (from_midi / to_midi) from per-format file I/O (read_midi / write_midi, no unified from_file / to_file); strict=True is default; resample() (ticks per quarter, tpq) rounds once."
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
dirty = Score.read_midi("raw.mid", strict=False)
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

# Requires: pip install "symusic[fluidsynth]" (LGPL; or "symusic[prestosynth]" for MIT PrestoSynth)
cols = track.notes.to_numpy()
rebuilt = EventList.from_numpy(Note, **cols, ttype=Tick)
synth = FluidSynth(download_soundfont(), sample_rate=48000, interpolation="highest")
audio = synth.render(score)  # (frames, 2), zero-copy via __symusic_c_score__()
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
| Format I/O & Streams | `Score(path)`, `from_file()`, `dump_*()`, `dumps_*()` | In-memory `from_midi`/`to_midi` vs file & stream `read_midi`/`write_midi` (no `format=` on streams; caller-closed; handles short writes). `from_abc`/`read_abc`/`to_abc`/`write_abc` stay as thin lazy delegates to separately packaged GPL-2.0-or-later `symusic-abc` (`pip install "symusic[abc]"`), keeping the default `symusic` wheel 100% GPL-free |
| Sustain Pedals | Stored `track.pedals` list | Single truth in Control Change 64 (`CC64`) inside `track.controls`; `track.pedals() -> tuple[Pedal, ...]` derives closed pairs on demand (repeated presses merge, unclosed omitted; `clip` selects controls by timestamp) |
| Third-party C99 ABI | None (required C++ ABI coupling) | Arrow/DLPack-style `PyCapsule("symusic_c_score")` in **0.7**: `score.__symusic_c_score__(*, max_version=None)` + `Score.from_c_score(obj)` (accepting protocol objects or raw capsules) + `symusic.get_include()` (`c_score_abi.h`, zero-dep C99) |

<RefCopySvg />

<DetailBox title="NumPy dtypes, Exception Map & Global Interpreter Lock (GIL) / Reentrancy Guards">

| Fields | NumPy `dtype` | Notes |
|---|---|---|
| `time`, `duration` | `int32` (`Tick`) / `float32` (`Quarter`/`Second`) | Independent copy snapshots |
| `pitch`, `velocity`, `fifths` | Signed `int8` | `np.diff` of `0..127` values never wraps |
| `number`, `value` (CC), `numerator`, `denominator` | `uint8` | `TextEvent` raises `TypeError` |
| `value` (PitchBend), `mspq` (microseconds per quarter) | `int32` | `KeySignature.minor` exports as `bool` |

| Failure Category | Python Exception |
|---|---|
| Wrong type / float or `bool` for `Tick` / mismatched `ttype` | `TypeError` |
| Out-of-range value / NaN / Inf / callback structural mutation | `ValueError` |
| Malformed MIDI / ABC or `strict=True` data byte `> 127` | `symusic.ParseError` (`ValueError` subclass) |
| Time or WAV arithmetic overflow / List index | `OverflowError` / `IndexError` |
| File I/O / Cooperative cancel / External tool or missing FluidSynth | `OSError` (by `errno`) / `symusic.CancelledError` / `RuntimeError` |

- **Concurrency & Global Interpreter Lock (GIL)**: Targets standard GIL CPython; `render()` snapshots events under GIL then releases GIL; `sort(key=...)` and `filtered(fn)` enforce reentrancy guards (`ValueError` on structural mutation).

</DetailBox>

</template>

<template #ext-abi>

### How the Two C99 Headers Relate

| Header | Ships | Links `libsymusic`? | Role & Consumer |
|---|---|---|---|
| `include/symusic/c_score_abi.h` | **0.7** | **No** (copy-paste or `symusic.get_include()`) | **Zero-copy packed byte-view Array of Structures (AoS) data format (nouns):** defines `SymusicCScore` for the consumer's target ABI and fixed-width event records for compatible consumers (`SymusicCNote` 12 B, other numeric events 8 B, `const void*` numeric array views + `symusic_c_*_at()` `memcpy` accessors eliminating strict-aliasing UB, Arrow offsets for UTF-8 only) + stateless domain helpers; zero C++ ABI coupling and zero AoS ↔ Structure of Arrays (SoA) transpose |
| `bindings/c/include/symusic_c.h` | **0.8+** | **Yes** (`libsymusic_c`) | **Pure-MIT engine functions (verbs):** `#include`s `<symusic/c_score_abi.h>` and takes/returns `SymusicCScore` directly for MIDI codecs & WAV (zero opaque handles; Go `cgo` / Rust / C). Synth packages (`packages/symusic-fluidsynth/`) ship their own C99 headers taking `const SymusicCScore*` directly |

### Why AoS Instead of SoA? (True Zero-Copy)

| Path | AoS (0.7 Design) | If SoA Were Used |
|---|---|---|
| **C++ `std::vector` / Go `[]Note` export** | Passes backing pointer directly (**0 copy, 0 transpose**) | Splits into 4 arrays on every boundary crossing |
| **Python `pyvec v0.2` (`Flat` state) → GPU** | Pins `Flat` buffer via refcounted Copy-on-Write (CoW) for **0 copy** & single `cudaMemcpy`; only `Paged`/`Mixed` copies linearly once | Forces 4-way CPU transpose + 4 separate Direct Memory Access (DMA) transfers |
| **Rust / MusicXML → `Score.from_c_score`** | Single 12 B validation + linear copy into `std::vector` / `Flat PyVec` (~0.03 ms / 100k notes; **no transpose, zero cross-allocator UB**) | Builds 4 arrays then re-interleaves into 12 B structs |
| **Variable-length text (`lyrics`/`markers`) & NumPy** | Arrow offsets used only for UTF-8 strings (avoids N allocations); NumPy keeps `to_numpy()` | Forces every numeric event into split columns |

### Score Interchange by Host

| Host / Extension | `SymusicCScore` Carrier | Helper & Algorithm Reuse |
|---|---|---|
| **C++** (0.7) | `into_c_score(Score&&)` (`OwnedCScore`) / `borrow_c_score(const Score&)` (`CScoreView`, rvalue `= delete`) / `score_from_c_score(const SymusicCScore& \| OwnedCScore&&)` | `find_package(symusic)` uses the full C++20 core directly |
| **Python** (0.7) | `PyCapsule("symusic_c_score")` → `"used_symusic_c_score"` (`PyVec::FlatPin` CoW zero-copy via `__symusic_c_score__(*, max_version=None)` / `Score.from_c_score(obj)` accepting protocol objects or raw capsules) | `import symusic` runs `to()`, `clip()`, `pedals()`, `pianoroll()` natively (0.8+ adds optional `symusic._C_API`) |
| **Go** (0.8+) | `cgo` passes `runtime.Pinner`-pinned `[]Note` slices synchronously to `libsymusic_c` (zero-copy) | Native Go `Score` methods + `libsymusic_c` for codecs/synth |
| **JavaScript** (Node.js, Bun, browsers, 0.8+) | `Score` objects and typed event columns (`toColumns()` / `EventList.fromColumns()`) | TypeScript edits the score. For Wasm calls the binding packs a snapshot into the consuming module's memory. |
| **Rust** (0.7 / 0.8+) | `#[repr(C)]` in `symusic-abi` matches the native or Wasm target it is built for | Native consumers can link `libsymusic_c`. A Wasm extension uses the layout for its own Wasm target. |
| **Wasm C/C++ extension** (0.8+) | `const SymusicCScore*` borrows records in the same linear memory | Transfer the event data to an independent memory or Worker and rebuild the descriptors there. Release owned exports through the producer. |

### Anti-Dangling & Lifetime Safety Contract

| Boundary | Structural Anti-Dangling Guarantee |
|---|---|
| **Arrow-style movable `SymusicCScore` & safe capsule take-over** | `release(self)` frees **only** `private_data` (never `free(self)`), sets `release = NULL` / `private_data = NULL`, and never relies on `&self`. In Python `PyCapsule` hand-off, consumers validate capsule name (`"symusic_c_score"`) and the leading prefix (`struct_size >= sizeof(SymusicCScore)` and `abi_version == 1`) **before** moving out (`local = *ptr; ptr->release = NULL;` + rename `"used_symusic_c_score"`): prefix/version failures leave the capsule **unconsumed** for the producer's destructor, while post-takeover errors release once via RAII (capsule destructor frees only the outer shell). Double-consume raises `ValueError`. |
| **C++ compile-time escape prevention & borrow immutability** | `into_c_score(Score&&)` returns move-only Resource Acquisition Is Initialization (RAII) `OwnedCScore` (self-contained, `.release_ownership()` for C/`PyCapsule`). `borrow_c_score(const Score& s)` returns non-copyable, non-movable `CScoreView` with **`borrow_c_score(const Score&&) = delete`** and **no `release_ownership()`**, blocking escaping borrows at compile time; `s` must remain alive **and unmutated** (no `reserve`/edits) while the view lives. |
| **Python `PyVec::FlatPin` (ARM64-safe)** | `Flat` buffer carries atomic `export_pins`: `try_share_flat()` pins `Flat` numeric arrays (`relaxed`, 0 allocs; `Paged`/`Mixed` arrays copy linearly into `private_data`); `release()` decrements (`memory_order_release`) and drops `shared_ptr` with **zero `PyObject*` and zero GIL**. Every non-`const` container write and `share()`/`share_begin()` upgrade checks `export_pins.load(memory_order_acquire) != 0` and detaches via CoW first, keeping exported buffers 100% immutable (**C++ precondition:** calling `try_share_flat()` directly in C++ requires no live mutable `T&` borrows). `Track::name`, `lyrics`, `markers`, and `tracks` descriptors copy into `private_data` (never borrow mutable `std::string`). |
| **Go `cgo` (`cgocheck=2` clean)** | `libsymusic_c` borrows `const SymusicCScore*` strictly synchronously and never retains pointers past return. Go pins slice backing arrays with `runtime.Pinner` (`defer Unpin()`) and allocates `SymusicCTrack[]` descriptors in C memory (`defer C.free`), keeping zero-copy without nested-Go-pointer panics. |
| **Defensive validation, exact unit match & `release()` ownership** | Validation checks `struct_size`, `abi_version == 1`, `flags == 0`, `tpq >= 1`, `ttype <= 2`, non-`NULL` pointers when `count > 0`, monotonic `utf8_offsets`, and all field domains, reading numeric elements via `symusic_c_*_at()` into mutable `std::vector` / `Flat PyVec` (~0.03 ms / 100k notes; zero cross-CRT heap UB). **Unit match:** C++ `score_from_c_score<T>` requires `c.ttype == T` (throws `std::invalid_argument` on mismatch; convert explicitly via `to<T>()`). **`release()` rule:** borrowing `score_from_c_score(const SymusicCScore&)` **NEVER** invokes `release()` (owner keeps responsibility); consuming `score_from_c_score(OwnedCScore&&)` and Python `Score.from_c_score(obj)` (after capsule prefix/version take-over) invoke `release()` **exactly once** via RAII, even on validation failure. |

### Out-of-Tree Extension Example (0.7)

```python
import symusic, symusic_musicxml, symusic_gpu

# 1. Thin converter plugin returns symusic.Score directly (internally via Score.from_c_score)
score = symusic_musicxml.read_musicxml("bach.mxl")

# 2. Or any third-party object implementing __symusic_c_score__() converts via duck typing
score2 = symusic.Score.from_c_score(third_party_mxl_score)

# 3. Reuse host C++ algorithms, then zero-copy Flat export to GPU via __symusic_c_score__()
sec = score.to(symusic.Second)
audio = symusic_gpu.render(sec, soundfont="gm.sf3")
```

<div class="rev-strip">
  <span><strong>Full C99 header (not collapsed):</strong> <a href="/headers.html#symusic-c-abi">Inspect complete <code>include/symusic/c_score_abi.h</code> + C++ RAII wrappers →</a></span>
</div>

</template>

<template #multi>

### 4-Host Object Model & C++ Boundary Matrix

| Dimension | C++20 (`0.7`) | Python (`0.7`) | JS / TS · WASM (`0.8+`) | Go `cgo` · C99 ABI (`0.8+`) |
|---|---|---|---|---|
| **Why this model** | Value core; zero overhead | Slow loop + deterministic refcount → `pyvec v0.2` | `Array.push` is by-ref + fast JS engine + no C++ Garbage Collection (GC) finalizers | No `[]` overload + costly per-call `cgo` |
| **Storage & Lifetime** | `std::vector` · RAII (Resource Acquisition Is Initialization) | `pyvec v0.2` · RefCount + Python Stable ABI (`abi3`) wheel | Native TS classes & arrays (GC; only `Synthesizer` uses `dispose()`) | Go native structs & `[]Note` (GC; only `Synthesizer` uses `Close()`) |
| **Element Access** | `tracks[1].notes[2].pitch += 1` (`Note&`) | `tracks[1].notes[2].pitch += 1` (survives `sort()`) | `tracks[1].notes[2].pitch += 1` (survives `sort()`); `toColumns()` | `Tracks[1].Notes[2].Pitch += 1` (`12 B` slice) |
| **C++ Core Boundary** | Full core | Full core via `nanobind` | MIDI in the bundled Wasm module. ABC and FluidSynth in optional Wasm packages. | MIDI I/O & FluidSynth via `cgo` / C99 (`SymusicCScore`) |
| **Async Render** | Sync + `std::stop_token` | Releases Global Interpreter Lock (GIL) | Persistent rendering Worker + `AbortSignal` on all three hosts | Atomic `const uint8_t* cancel_flag` per block |
| **Errors** | C++ exceptions | Python built-in subclasses | JS `Error` + `err.code` (`PARSE`, `RANGE`, `Synthesizer DISPOSED`, `ABORT_ERR`) | `int32_t` status + `symusic_error_t*` (no Thread-Local Storage, TLS) |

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
const loaded = sm.fromMidi(await readFile("piece.mid"), { strict: false });
loaded.tracks[0].notes[0].pitch += 1;
await writeFile("out.mid", sm.toMidi(loaded));

using synth = new sm.Synthesizer(await readFile(await downloadSoundfont()), { sampleRate: rate });
const audio = await synth.render(score, { sampleFrames: 30 * rate }); // exact 30 s
await writeFile("music.wav", audio.toWav());
```

<DetailBox title="JavaScript packages, numeric types and errors">

- **Packages and loading.** The ESM package `symusic` ships the MIT MIDI Wasm module for Node.js, Bun and browsers. TS score objects work synchronously. `await init()` loads MIDI. The optional packages `@symusic/abc` and `@symusic/fluidsynth` provide the ABC converters and renderer. `sm.capabilities` reports available operations.
- **Stable Error Codes**: `TYPE` (`TypeError`), `RANGE` / `OVERFLOW` (`RangeError`), `PARSE` (`SyntaxError`), `IO` / `UNSUPPORTED` / `DISPOSED` (synthesizer only) (`Error`), `ABORT_ERR` (`DOMException`).
- **Wasm memory.** Within one linear memory, C code can borrow a packed score. After memory growth, rebuild typed views from the current `memory.buffer`. Independent modules and rendering Workers receive event data and build their own descriptors.
- **Integer precision.** A JS `number` represents every `i32` tick and `u32` field exactly. Validate integer inputs against the field range before writing a typed array or calling Wasm. Use `bigint` for full-width 64-bit integers and for products in video-frame conversion. `Quarter` and `Second` round to `f32`.
- **Column Interop**: JS `toColumns()` / `EventList.fromColumns(...)` mirror Python's `to_numpy()` / `from_numpy()`.

</DetailBox>

### C99 Engine Library & Go `cgo` Boundary (`bindings/c/`, 0.8+)

Pairs cleanly with 0.7's `c_score_abi.h`: pure-MIT `libsymusic_c` takes and returns `SymusicCScore` directly for MIDI codecs and WAV (zero opaque handles!) for Go `cgo`, Rust, and C callers, and may also expose `const SymusicCApiV1*` via Python `PyCapsule("symusic._C_API")`, while optional synth packages (`packages/symusic-fluidsynth/`, `packages/prestosynth/`) expose their own C99 headers taking `const SymusicCScore*` directly. Every `extern "C"` entry catches all C++ exceptions, omits C `enum`, and passes UTF-8 strings/paths as `(const char*, size_t)` rejecting embedded NUL.

<div class="rev-strip">
  <span><strong>Full C99 engine header (not collapsed):</strong> <a href="/headers.html#symusic-c-engine">Inspect complete <code>bindings/c/include/symusic_c.h</code> →</a></span>
</div>

</template>
</TabGroup>
