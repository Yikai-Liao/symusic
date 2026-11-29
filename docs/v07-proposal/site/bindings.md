---
title: Bindings
---

<TrackBanner
  track="Bindings"
  version="Python & Ext ABI 0.7 · Multi-Host 0.8+"
  versionTone="blue"
  title="Language Bindings"
  summary="Python 0.7 uses anchorvec privately for C++-backed stable element handles and ships the cross-language zero-dependency C99 interchange protocol (c_score_abi.h); 0.8+ JavaScript / TypeScript (JS/TS) and Go keep Score/Track/events natively in the host language and call C++ via Node-API (N-API), WebAssembly (WASM), or the C99 Application Binary Interface (ABI) / cgo (Go's C foreign-function interface) strictly for MIDI/ABC I/O and FluidSynth."
/>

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
from symusic import EventList, Note, Synthesizer, Tick, download_soundfont, write_wav

cols = track.notes.to_numpy()
rebuilt = EventList.from_numpy(Note, **cols, ttype=Tick)
synth = Synthesizer(download_soundfont(), sample_rate=48000)
audio = synth.render(score)  # (frames, 2)
soundtrack = synth.render(score, sample_frames=30 * 48000)
write_wav("out.wav", audio, 48000)  # or soundfile.write for FLAC/MP3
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
| Format I/O & Streams | `Score(path)`, `from_file()`, `dump_*()`, `dumps_*()` | In-memory `from_midi`/`to_midi`, `from_abc`/`to_abc` vs per-format file & stream `read_midi`/`write_midi`, `read_abc`/`write_abc` (no `format=` on streams; caller-closed; handles short writes) |
| Sustain Pedals | Stored `track.pedals` list | Single truth in Control Change 64 (`CC64`) inside `track.controls`; `track.pedals() -> tuple[Pedal, ...]` derives closed pairs on demand (repeated presses merge, unclosed omitted; `clip` selects controls by timestamp) |
| Third-party C99 ABI | None (required C++ ABI coupling) | Arrow/DLPack-style `PyCapsule("symusic_c_score")` in **0.7**: `score.__symusic_c_score__()` + `Score.from_capsule(obj)` + `symusic.get_include()` (`c_score_abi.h`, zero-dep C99) |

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
| `include/symusic/c_score_abi.h` | **0.7** | **No** (copy-paste or `symusic.get_include()`) | **Zero-copy Array of Structures (AoS) data format (nouns):** defines `SymusicCScore` byte-identical to C++/Go/Rust/GPU (`SymusicCNote` 12 B, other numeric events 8 B, Arrow offsets for variable-length UTF-8 only) + stateless domain helpers; zero C++ ABI coupling and zero AoS ↔ Structure of Arrays (SoA) transpose |
| `bindings/c/include/symusic_c.h` | **0.8+** | **Yes** (`libsymusic_c`) | **Engine functions (verbs):** `#include`s `<symusic/c_score_abi.h>` and takes/returns `SymusicCScore` directly for MIDI/ABC codecs & FluidSynth (Go `cgo` / Rust / C; `symusic_synthesizer_t` is the sole opaque handle) |

### Why AoS Instead of SoA? (True Zero-Copy)

| Path | AoS (0.7 Design) | If SoA Were Used |
|---|---|---|
| **C++ `std::vector` / Go `[]Note` export** | Passes backing pointer directly (**0 copy, 0 transpose**) | Splits into 4 arrays on every boundary crossing |
| **Python `anchorvec` (`Flat` state) → GPU** | Pins `Flat` buffer via refcounted Copy-on-Write (CoW) for **0 copy** & single `cudaMemcpy`; only `Paged`/`Mixed` copies linearly once | Forces 4-way CPU transpose + 4 separate Direct Memory Access (DMA) transfers |
| **Rust / MusicXML → `Score.from_capsule`** | Sequential 12 B validation pass into C++, **no transpose** | Builds 4 arrays then re-interleaves into 12 B structs |
| **Variable-length text (`lyrics`/`markers`) & NumPy** | Arrow offsets used only for UTF-8 strings (avoids N allocations); NumPy keeps `to_numpy()` | Forces every numeric event into split columns |

### 6-Host Data Carrier & Helper Reuse

| Host / Extension | `SymusicCScore` Carrier | Helper & Algorithm Reuse |
|---|---|---|
| **C++** (0.7) | `into_c_score(Score&&)` (`OwnedCScore`) / `borrow_c_score(const Score&)` (`CScoreView`, rvalue `= delete`) / `score_from_c_score` | `find_package(symusic)` uses the full C++20 core directly |
| **Python** (0.7) | `PyCapsule("symusic_c_score")` → `"used_symusic_c_score"` (`AnchorVec::FlatPin` CoW zero-copy / `Score.from_capsule()`) | `import symusic` runs `to()`, `clip()`, `pedals()`, `pianoroll()` natively (0.8+ adds optional `symusic._C_API`) |
| **Go** (0.8+) | `cgo` passes `runtime.Pinner`-pinned `[]Note` slices synchronously to `libsymusic_c` (zero-copy) | Native Go `Score` methods + `libsymusic_c` for codecs/synth |
| **Node / Bun** (0.8+) | `napi_external` wrapping `SymusicCScore*` (`fromCScore` / `exportCScore`) | Native TS `Score` methods (0.8+ may expose `SymusicCApiV1`) |
| **Rust** (0.7 / 0.8+) | Zero-dep `#[repr(C)]` crate `symusic-abi` (same 12 B / 8 B layout) | One crate feeds Python/Go/Node/C++; links `libsymusic_c` (0.8+) when standalone |
| **Browser JS / WASM** (0.8+) | Isomorphic `TypedArray` column mirror (`toColumns()` / `Score.fromColumns()`) | Native TS `Score`/`Track`/`Event` classes; no raw C pointers |

### Anti-Dangling & Lifetime Safety Contract

| Boundary | Structural Anti-Dangling Guarantee |
|---|---|
| **Arrow-style movable `SymusicCScore`** | `release(self)` frees **only** `private_data` (never `free(self)`), sets `release = NULL` / `private_data = NULL`, and never relies on `&self`. Unified across C/C++/Go stack structs and Python `PyCapsule` move-out (`local = *ptr; ptr->release = NULL;` + rename `"used_symusic_c_score"`, while the capsule destructor frees the outer shell). Double-consume raises `ValueError`. |
| **C++ compile-time escape prevention** | `into_c_score(Score&&)` returns move-only Resource Acquisition Is Initialization (RAII) `OwnedCScore` (self-contained, `.release_ownership()` for C/`PyCapsule`). `borrow_c_score(const Score&)` returns non-copyable, non-movable `CScoreView` with **`borrow_c_score(const Score&&) = delete`** and **no `release_ownership()`**, blocking escaping borrows at compile time. |
| **Python `AnchorVec::FlatPin` (ARM64-safe)** | `Flat` buffer carries atomic `export_pins`: `try_share_flat()` increments (`relaxed`, 0 allocs); `release()` decrements (`memory_order_release`) and drops `shared_ptr` with **zero `PyObject*` and zero GIL**. Every non-`const` write and `share()`/`share_begin()` upgrade checks `export_pins.load(memory_order_acquire) != 0` and detaches via CoW first, keeping exported buffers 100% immutable. `Track::name`, `lyrics`, `markers`, and `tracks` descriptors copy into `private_data` (never borrow mutable `std::string`). |
| **Go `cgo` (`cgocheck=2` clean)** | `libsymusic_c` borrows `const SymusicCScore*` strictly synchronously and never retains pointers past return. Go pins slice backing arrays with `runtime.Pinner` (`defer Unpin()`) and allocates `SymusicCTrack[]` descriptors in C memory (`defer C.free`), keeping zero-copy without nested-Go-pointer panics. |
| **Defensive consumer validation** | `Score.from_capsule` / `score_from_c_score` verify `struct_size`, `abi_version == 1`, `flags == 0`, `tpq >= 1`, `ttype <= 2`, non-`NULL` pointers when `count > 0`, monotonic `utf8_offsets`, and all field domains; RAII always invokes `release()` once even on validation errors. |

### Out-of-Tree Extension Example (0.7)

```python
import symusic, symusic_musicxml, symusic_gpu

score = symusic_musicxml.read_musicxml(
    "bach.mxl"
)  # validates via symusic.Score.from_capsule(cap)
sec = score.to(symusic.Second)  # reuses host C++ tempo-map conversion directly
audio = symusic_gpu.render(
    sec, soundfont="gm.sf3"
)  # zero-copy Flat export via __symusic_c_score__()
```

<DetailBox title="Full Zero-Dependency Header: include/symusic/c_score_abi.h (0.7, zero-copy AoS, repo clang-format)">

```c
#ifndef SYMUSIC_C_SCORE_ABI_H
#define SYMUSIC_C_SCORE_ABI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SYMUSIC_C_ABI_VERSION 1u
#define SYMUSIC_TTYPE_TICK 0u
#define SYMUSIC_TTYPE_QUARTER 1u
#define SYMUSIC_TTYPE_SECOND 2u

/* 4-byte time scalar: .tick when ttype == TICK, else .value (Quarter / Second) */
typedef union {
    int32_t tick;
    float   value;
} SymusicCTime;

/* Zero-copy AoS event structs: byte-identical to C++20 standard-layout events & Go slices */
typedef struct {
    SymusicCTime time;
    SymusicCTime duration;
    int8_t       pitch;
    int8_t       velocity;
    uint8_t      _pad[2];
} SymusicCNote; /* 12 bytes */

typedef struct {
    SymusicCTime time;
    uint8_t      number;
    uint8_t      value;
    uint8_t      _pad[2];
} SymusicCControl; /* 8 bytes */

typedef struct {
    SymusicCTime time;
    int32_t      value;
} SymusicCPitchBend; /* 8 bytes */

typedef struct {
    SymusicCTime time;
    int32_t      mspq;
} SymusicCTempo; /* 8 bytes */

typedef struct {
    SymusicCTime time;
    uint8_t      numerator;
    uint8_t      denominator;
    uint8_t      _pad[2];
} SymusicCTimeSignature; /* 8 bytes */

typedef struct {
    SymusicCTime time;
    int8_t       fifths;
    uint8_t      minor; /* 0 or 1 */
    uint8_t      _pad[2];
} SymusicCKeySignature; /* 8 bytes */

/* Variable-length UTF-8 text: Arrow-style offsets avoid N per-string allocations.
 * utf8_offsets has (count + 1) entries (NULL allowed when count == 0);
 * item i is utf8_data[utf8_offsets[i]..utf8_offsets[i + 1]]. */
typedef struct {
    size_t              count;
    const SymusicCTime* time;
    const uint8_t*      utf8_data;
    const size_t*       utf8_offsets;
} SymusicCTexts;

typedef struct {
    const char*              name;
    size_t                   name_len; /* UTF-8, explicit length */
    uint8_t                  program;  /* 0..127 */
    uint8_t                  is_drum;  /* 0 or 1 */
    const SymusicCNote*      notes;
    size_t                   note_count;
    const SymusicCControl*   controls;
    size_t                   control_count;
    const SymusicCPitchBend* pitch_bends;
    size_t                   pitch_bend_count;
    SymusicCTexts            lyrics;
} SymusicCTrack;

typedef struct SymusicCScore {
    size_t                       struct_size; /* sizeof(SymusicCScore) for forward compatibility */
    uint32_t                     abi_version; /* SYMUSIC_C_ABI_VERSION (1) */
    uint32_t                     flags;       /* reserved, must be 0 in v1 */
    int32_t                      tpq;         /* >= 1 */
    uint8_t                      ttype;       /* SYMUSIC_TTYPE_{TICK,QUARTER,SECOND} */
    const SymusicCTrack*         tracks;
    size_t                       track_count;
    const SymusicCTempo*         tempos;
    size_t                       tempo_count;
    const SymusicCTimeSignature* time_signatures;
    size_t                       time_signature_count;
    const SymusicCKeySignature*  key_signatures;
    size_t                       key_signature_count;
    SymusicCTexts                markers;
    /* Frees private_data only (never free(self)) and sets release = NULL; movable by value */
    void (*release)(struct SymusicCScore* self);
    void* private_data;
} SymusicCScore;

/* Pure C99 stateless domain helpers (zero linking, no <math.h> / -lm required) */
static inline int symusic_is_valid_midi7(int64_t v) { return v >= 0 && v <= 127; }

static inline int symusic_is_valid_pitch_bend(int64_t v) { return v >= -8192 && v <= 8191; }

static inline int symusic_is_valid_key_fifths(int64_t fifths) {
    return fifths >= -7 && fifths <= 7;
}

static inline int symusic_is_valid_time_sig(int64_t num, int64_t den) {
    return num >= 1 && num <= 255 && den >= 1 && den <= 128 && (den & (den - 1)) == 0;
}

static inline int symusic_note_is_silent_tick(int32_t duration, int8_t velocity) {
    return duration == 0 || velocity == 0;
}

static inline int symusic_note_is_silent_f32(float duration, int8_t velocity) {
    return duration == 0.0f || velocity == 0;
}

static inline uint8_t symusic_key_tonic(int8_t fifths, uint8_t minor) {
    int r = (7 * (int)fifths + 9 * (minor ? 1 : 0)) % 12;
    return (uint8_t)(r < 0 ? r + 12 : r);
}

static inline double symusic_mspq_to_qpm(int32_t mspq) { return 60000000.0 / (double)mspq; }

/* Bit-exact round half away from zero; returns 0 if qpm <= 0, NaN/Inf, or out of 1..INT32_MAX */
static inline int32_t symusic_qpm_to_mspq(double qpm) {
    double  raw;
    int64_t trunc_val;
    if (!(qpm > 0.0)) return 0;
    raw = 60000000.0 / qpm;
    if (!(raw >= 0.5 && raw < 2147483647.5)) return 0;
    trunc_val = (int64_t)raw;
    return (int32_t)(trunc_val + ((raw - (double)trunc_val) >= 0.5 ? 1 : 0));
}

#ifdef __cplusplus
}
#endif
#endif /* SYMUSIC_C_SCORE_ABI_H */
```

</DetailBox>

</template>

<template #multi>

### 4-Host Object Model & C++ Boundary Matrix

| Dimension | C++20 (`0.7`) | Python (`0.7`) | JS / TS · WASM (`0.8+`) | Go `cgo` · C99 ABI (`0.8+`) |
|---|---|---|---|---|
| **Why this model** | Value core; zero overhead | Slow loop + deterministic refcount → `anchorvec` | `Array.push` is by-ref + fast JS engine + no C++ Garbage Collection (GC) finalizers | No `[]` overload + costly per-call `cgo` |
| **Storage & Lifetime** | `std::vector` · RAII (Resource Acquisition Is Initialization) | `anchorvec` · RefCount + Python Stable ABI (`abi3`) wheel | Native TS classes & arrays (GC; only `Synthesizer` uses `dispose()`) | Go native structs & `[]Note` (GC; only `Synthesizer` uses `Close()`) |
| **Element Access** | `tracks[1].notes[2].pitch += 1` (`Note&`) | `tracks[1].notes[2].pitch += 1` (survives `sort()`) | `tracks[1].notes[2].pitch += 1` (survives `sort()`); `toColumns()` | `Tracks[1].Notes[2].Pitch += 1` (`12 B` slice) |
| **C++ Core Boundary** | Full core | Full core via `nanobind` | MIDI/ABC I/O & FluidSynth via N-API / WASM (`EventColumns`) | MIDI/ABC I/O & FluidSynth via `cgo` / C99 (`SymusicCScore`) |
| **Async Render** | Sync + `std::stop_token` | Releases Global Interpreter Lock (GIL) | Native: `napi_create_async_work`; WASM: Worker + `AbortSignal` | Atomic `const uint8_t* cancel_flag` per block |
| **Errors** | C++ exceptions | Python built-in subclasses | JS `Error` + `err.code` (`PARSE`, `RANGE`, `Synthesizer DISPOSED`, `ABORT_ERR`) | `int32_t` status + `symusic_error_t*` (no Thread-Local Storage, TLS) |

### JS / TS Example (Node · Bun · WASM, 0.8+)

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

<DetailBox title="JS Packaging, Error Codes & Wasm 3.0 GC Details">

- **Packaging & Loading**: Single ECMAScript Modules (ESM)-only `symusic` package with prebuilt N-API `.node` addons (`optionalDependencies`, including `linux-x64-musl` / `linux-arm64-musl`) + MIT WASM fallback. `Score`/`Track`/events work synchronously; `await init({ backend: "auto" | "native" | "wasm" })` loads MIDI/ABC/FluidSynth lazily (two runtimes may coexist in one process; `sm.capabilities` reports available features). Float times round via `Math.fround`.
- **Stable Error Codes**: `TYPE` (`TypeError`), `RANGE` / `OVERFLOW` (`RangeError`), `PARSE` (`SyntaxError`), `IO` / `UNSUPPORTED` / `DISPOSED` (synthesizer only) (`Error`), `ABORT_ERR` (`DOMException`).
- **Wasm 3.0 GC vs linear memory**: C++20 runs in linear memory; WasmGC `struct`/`array` heaps are neither C++-addressable nor equipped with finalizers for `shared_ptr` refcounts. Simple Score/Track operations in TS and Go are verified in Continuous Integration (CI) against the shared `conformance/` suite.
- **Column Interop**: JS `toColumns()` / `EventList.fromColumns(...)` mirror Python's `to_numpy()` / `from_numpy()`.

</DetailBox>

### C99 Engine Library & Go `cgo` Boundary (`bindings/c/`, 0.8+)

Pairs cleanly with 0.7's `c_score_abi.h`: `libsymusic_c` takes and returns `SymusicCScore` directly (no redundant opaque `symusic_score_t*` handle; `symusic_synthesizer_t` is the sole handle) for Go `cgo`, Rust, and C callers, and may also expose the same `const SymusicCApiV1*` function table via Python `PyCapsule("symusic._C_API")` / Node `napi_external`. Every `extern "C"` entry catches all C++ exceptions, omits C `enum`, and passes UTF-8 strings/paths as `(const char*, size_t)` rejecting embedded NUL.

<DetailBox title="Full C99 Engine Header: bindings/c/include/symusic_c.h (0.8+, repo clang-format)">

```c
#include <symusic/c_score_abi.h>

/* Synthesizer is the sole opaque handle; Score always crosses directly as SymusicCScore */
typedef struct symusic_synthesizer symusic_synthesizer_t;

/* Stable int32_t status codes matching the C++ error taxonomy */
#define SYMUSIC_OK 0
#define SYMUSIC_INVALID_ARGUMENT 1
#define SYMUSIC_PARSE_ERROR 2
#define SYMUSIC_OVERFLOW 3
#define SYMUSIC_OUT_OF_RANGE 4
#define SYMUSIC_IO_ERROR 5
#define SYMUSIC_CANCELLED 6
#define SYMUSIC_RUNTIME_ERROR 7
#define SYMUSIC_BAD_ALLOC 8
#define SYMUSIC_UNKNOWN_ERROR 9

typedef struct {
    int32_t     code;
    int32_t     sys_errno;   /* non-zero for IO_ERROR only */
    const char* message;     /* UTF-8; released via symusic_error_clear */
    uint64_t    byte_offset; /* optional parser offset */
} symusic_error_t;

typedef struct {
    size_t  size;   /* caller sets sizeof(*opts); newer libs default trailing fields */
    uint8_t strict; /* 1: reject >127 channel data bytes; 0: clamp to 127 */
} symusic_midi_read_options_t;

typedef struct {
    size_t      size;          /* caller sets sizeof(*settings) */
    int32_t     sample_rate;   /* 8000..96000 Hz, default 44100 */
    int32_t     polyphony;     /* 1..65535, default 256 */
    double      gain;          /* 0.0..10.0, default 0.2 */
    int32_t     interpolation; /* FluidSynth 2.6 fluid_interp code, default 4 */
    uint8_t     reverb;
    uint8_t     chorus;
    int32_t     cpu_cores;    /* 1..256, default 1 */
    const char* library_path; /* optional UTF-8 absolute path; NULL => bundled -> system */
    size_t      library_path_len;
} symusic_synth_settings_t;

typedef struct {
    size_t         size;
    uint8_t        channels; /* 1 (Mono) or 2 (Stereo) */
    uint8_t        has_frames;
    size_t         sample_frames;
    double         tail_seconds;
    const uint8_t* cancel_flag; /* optional; polled atomically per render block */
} symusic_render_options_t;

typedef struct {
    float*   samples; /* interleaved (sample_frames * channels) */
    size_t   sample_frames;
    uint32_t channels; /* 1 or 2 */
    int32_t  sample_rate;
} symusic_audio_buffer_t;

uint32_t symusic_abi_version(void);
int32_t  symusic_has_feature(const char* name, size_t name_len);
void     symusic_error_clear(symusic_error_t* err);

/* MIDI / ABC codecs operating directly on SymusicCScore (caller calls out_score->release) */
int32_t symusic_from_midi(
    const uint8_t*                     data,
    size_t                             len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
int32_t symusic_read_midi(
    const char*                        path,
    size_t                             path_len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
int32_t symusic_to_midi(
    const SymusicCScore* score, uint8_t** out_data, size_t* out_len, symusic_error_t* err
);
int32_t symusic_write_midi(
    const SymusicCScore* score, const char* path, size_t path_len, symusic_error_t* err
);
int32_t symusic_from_abc(
    const char* text, size_t len, uint8_t strict, SymusicCScore* out_score, symusic_error_t* err
);
int32_t symusic_to_abc(
    const SymusicCScore* score, char** out_text, size_t* out_len, symusic_error_t* err
);

/* FluidSynth synthesis & zero-dependency WAV */
int32_t symusic_synthesizer_new(
    const char*                     sf_path,
    size_t                          sf_path_len,
    const symusic_synth_settings_t* settings,
    symusic_synthesizer_t**         out_synth,
    symusic_error_t*                err
);
int32_t symusic_synthesizer_from_bytes(
    const uint8_t*                  sf_data,
    size_t                          sf_len,
    const symusic_synth_settings_t* settings,
    symusic_synthesizer_t**         out_synth,
    symusic_error_t*                err
);
int32_t symusic_synthesizer_render(
    const symusic_synthesizer_t*    synth,
    const SymusicCScore*            score,
    const symusic_render_options_t* opts,
    symusic_audio_buffer_t*         out_audio,
    symusic_error_t*                err
);
int32_t symusic_to_wav(
    const symusic_audio_buffer_t* audio,
    uint8_t                       encoding,
    uint8_t**                     out_data,
    size_t*                       out_len,
    symusic_error_t*              err
);

void symusic_synthesizer_free(symusic_synthesizer_t* synth);
void symusic_audio_free(symusic_audio_buffer_t* audio);
void symusic_bytes_free(uint8_t* ptr);
void symusic_string_free(char* ptr);
```

</DetailBox>

</template>
</TabGroup>
