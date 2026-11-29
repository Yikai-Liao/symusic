# Style Contract, Repo Layout & Universal CMake

One C++20 engineering contract across `symusic`, `minimidi`, and `anchorvec`, paired with a `tessera-order`-inspired repository layout, universal CMake consumption, and a minimal C99 ABI contract.

## 1. Unified C++ Style & Engineering Contract

| Pillar | Enforceable Contract (`symusic` · `minimidi` · `anchorvec`) |
|---|---|
| Naming | `PascalCase` types, `snake_case` functions, variables and data members, `kPascalCase` constants (the [naming table](../development/conventions.md#names)); no `get_` prefix; uniform `is_*` predicates (`is_empty()`, `is_silent()`, `is_sorted()`) in C++ and Python, while later bindings follow their host's spelling (`isEmpty()` in JS, `IsEmpty()` in Go) (STL `.empty()` only on sequence containers like `std::vector` / `anchorvec`); English-only code, comments, and logs |
| Namespace & Headers | Public `include/symusic/` exposes declarations and C++20 standard-library headers only (`<iosfwd>` in headers, `<ostream>` in `.cpp`, zero `<fmt/...>` or `<minimidi/...>`); storage-generic `*_impl.h` headers live in repo-private `src/`; internal sub-library headers live under `<lib>/detail/`; no `using namespace` in headers or `namespace std` injection; strict IWYU |
| Ownership & Parameters | Pure `ValueStorage` (`std::vector`) by default; non-owning views (`span`, `string_view`) and explicit owning `const std::filesystem::path&` for filesystem paths; aggregate `*Options` structs instead of boolean flag chains |
| Error Taxonomy | The [error contract](../development/conventions.md#errors) owns the list: `std::invalid_argument`, domain `ParseError`, `std::overflow_error`, `std::out_of_range` (indexes only), `std::filesystem::filesystem_error`, `CancelledError` and `std::runtime_error`; `std::range_error`, `std::length_error`, `std::ios_base::failure` and bare `std::exception` are banned; zero exceptions across `extern "C"` |
| Qualifiers & Safety | `[[nodiscard]]` on pure/returning APIs, `const`-correctness, `noexcept` where non-throwing, strict aliasing/alignment/lifetime discipline (`std::uninitialized_copy` + `std::launder`, no union or `reinterpret_cast` type punning, checked narrowing) |
| Integer Aliases | Standalone `minimidi` and `anchorvec` use standard `std::uint*_t` / `std::int*_t`; `symusic` keeps `u8..f64` inside `namespace symusic` and drops `using size_t` pollution |
| Unified Tooling | Identical `.clang-format` and `.clang-tidy` across all 3 repos; `-std=c++20 -pedantic-errors -Wall -Wextra -Wpedantic`; mandatory ASan + UBSan CI lanes |

## 2. C++-First Multi-Binding Directory Layout

**symusic**

```text
include/symusic/            # Public C++20 declarations (stdlib-only) + zero-dep C99 c_score_abi.h (0.7)
src/                        # Core C++20 sources + repo-private *_impl.h + private MIDI wire unit + optional symusic::abc
bindings/
  python/                   # nanobind + anchorvec SharedStorage + private C++20 SYMZ v3 pickle codec
  js/                       # Native TS model + Node/Bun (N-API) & WASM for MIDI/ABC/FluidSynth (deferred to 0.8+)
  c/                        # C99 ABI for Go/Rust/C consumers (zero exceptions across extern "C"; deferred to 0.8+)
  go/                       # cgo over bindings/c (deferred to 0.8+)
extras/
  abcmidi/                  # Shared GPLv2 external converter recipe
  fluidsynth/               # Shared LGPL dynamic runtime recipe
assets/soundfonts.json      # Declarative SoundFont manifest (IDs, URLs, SHA-384, licenses)
conformance/ & testdata/    # Cross-binding semantic contracts & shared MIDI/ABC fixtures
bench/ & tools/             # Repeatable microbenchmarks & agent-first verification CLI
docs/ & skills/             # Single-owner docs (docs/README.md) & bundled agent skill
CMakePresets.json & cmake/  # Standard presets + ConfigVersion.cmake
```

**minimidi**

```text
include/minimidi/           # Tier-1 streaming SMF + Tier-2 lossless MidiFile DOM headers (C++20)
include/minimidi/detail/    # Private VLQ, status-byte, and wire encoder helpers
tests/ & bench/             # Malformed VLQ/SMPTE/SysEx corpus & throughput benches
cmake/                      # minimidi::minimidi install export + ConfigVersion.cmake
docs/ & AGENTS.md           # Wire-format contract, unified C++20 rules, agent routing
```

**anchorvec (C++ / Rust Dual Monorepo)**

```text
CMakeLists.txt              # Root CMake entry for C++20 single-header library
Cargo.toml                  # Root Rust workspace
LICENSE                     # Dual-licensed MIT OR Apache-2.0
spec/                       # Shared invariants (3-state monotonicity, TaggedPtr, zero cycles)
cpp/
  include/anchorvec/anchorvec.hpp # Zero-dependency C++20 single header + make_pinned<T>
  tests/                    # Self-reinsert, cross-list cycle, is_flat, ASan/UBSan suite
rust/
  anchorvec/                   # Companion Rust crate with Miri CI verification
bench/                      # Shared tessera-order-style Bun PR benchmark & plotting harness
```

**Legacy Cleanup**

```text
- Remove MANIFEST.in (scikit-build-core uses pyproject.toml sdist rules)
- Remove redundant setuptools & scikit-build from build-system.requires
- Remove include/symusic/vendor/ (after moving MIDI wire parsing, formatting, and *_impl.h out of public headers)
- Remove dead unordered_dense.h and stray pre_commit.sh / build_docs_with_pagefind.sh
```

## 3. Universal CMake Consumption

### 4-Tier `PRIVATE` Dependency Resolution Pipeline (`fmt` & `minimidi`)

```text
1. Existing TARGET (reuse host fmt::fmt / minimidi::minimidi at build time)
   └─▶ 2. find_package() (system / vcpkg / Conan)
       └─▶ 3. 3rdparty/ (offline git submodule)
           └─▶ 4. FetchContent (online core-only fallback)
```

Because both `fmt` and `minimidi` link **`PRIVATE`** (`$<BUILD_INTERFACE:...>`), installed `symusic::symusic` exports zero third-party include directories or `find_dependency()` calls, avoiding ODR clashes with host libraries such as `libtorch` or `spdlog`.

### Key CMake Hygiene Rules

- Require **CMake 3.21+** (for `PROJECT_IS_TOP_LEVEL`, controlling default test/install options while allowing host projects to opt into install explicitly). At this floor the 4-tier resolution above is written by hand (`if(TARGET)`, `find_package`, `add_subdirectory`, `FetchContent`), because `FetchContent_Declare(... FIND_PACKAGE_ARGS)` needs CMake 3.24.
- Split **`SYMUSIC_ENABLE_SYNTH`** (compiles `Synthesizer` in the core; `OFF` drops `Threads` and `dlopen` for single-threaded WASM and embedded builds) from **`SYMUSIC_BUILD_FLUIDSYNTH`** (builds the bundled LGPL FluidSynth + `libsndfile` runtime in `extras/fluidsynth/`, which requires **CMake 3.25+** and checks the version explicitly).
- **Prerequisite for zero-vendor public headers:** Move MIDI wire parsing (`midi_impl.h`), string formatting (`repr.h` / `<fmt/...>`), and storage-generic `*_impl.h` templates into `src/` **before** marking `minimidi` and `fmt` `PRIVATE` and deleting `include/symusic/vendor/`.
- Export `VERSION` + `ConfigVersion.cmake`, ship `CMakePresets.json`, drop `LANGUAGES C` from core `project()`, and stop leaking LTO flags onto `INTERFACE`.
- Enforce **4 mandatory CI consumer tests**: `consumer_submodule`, `consumer_fetchcontent`, `consumer_find_package` (in a clean prefix with no system `fmt`), and `consumer_host_fmt`.

### Consumer Snippets

**find_package**

```cmake
find_package(symusic 0.7 REQUIRED)
target_link_libraries(my_app PRIVATE symusic::symusic)
```

**FetchContent (Online)**

```cmake
include(FetchContent)
FetchContent_Declare(
  symusic
  GIT_REPOSITORY https://github.com/Yikai-Liao/symusic.git
  GIT_TAG v0.7.0
)
FetchContent_MakeAvailable(symusic)
target_link_libraries(my_app PRIVATE symusic::symusic)
```

**git submodule (Offline)**

```cmake
# Host may already define fmt::fmt — symusic reuses existing TARGETs first
add_subdirectory(3rdparty/symusic)
target_link_libraries(my_app PRIVATE symusic::symusic)
```

## 4. Two C99 Headers: Interchange Data (`c_score_abi.h`, 0.7) vs Engine Library (`symusic_c.h`, 0.8+)

The two C99 headers split **data layout** from **engine calls**, with one single C99 `Score` representation (`SymusicCScore`) across both—no redundant opaque `symusic_score_t*` handle or bridge conversion:

| Header | Ships | Links `libsymusic`? | Role & Consumer |
|---|---|---|---|
| `include/symusic/c_score_abi.h` | **0.7** | **No** (copy-paste or `symusic.get_include()`) | **Zero-copy AoS data format + stateless domain helpers:** defines `SymusicCScore` using byte-identical AoS structs (`SymusicCNote` 12 B, `SymusicCControl`/`PitchBend`/`Tempo`/`TimeSignature`/`KeySignature` 8 B, Arrow-style `SymusicCTexts` only for variable-length UTF-8) plus ~20 lines of `static inline` helpers (`qpm_to_mspq`, `key_tonic`, field predicates) so out-of-tree extensions (MusicXML, GPU renderers, Rust crates) exchange `Score` with zero C++ ABI coupling and zero AoS↔SoA transpose |
| `bindings/c/include/symusic_c.h` | **0.8+** | **Yes** (`libsymusic_c`) | **C99 engine functions:** `#include`s `<symusic/c_score_abi.h>` and takes/returns `SymusicCScore` directly for MIDI/ABC codecs, WAV encoding, and FluidSynth (`symusic_synthesizer_t` is the sole opaque handle); serves Go `cgo`, Rust, and C callers (and may expose the same `const SymusicCApiV1*` function table to Python/Node plugins via `PyCapsule` / `napi_external`) |

**Why AoS (not SoA) in `c_score_abi.h`:** Every native consumer and producer in the ecosystem stores numeric events as contiguous AoS (`std::vector<Note<T>>` in C++, `Flat` `AnchorVec` in Python, `[]Note` in Go, `Vec<Note>` in Rust, and `cudaMemcpy` batches on GPU). Using AoS lets C++ `into_c_score` / `borrow_c_score`, Python `Flat` `AnchorVec` (via zero-allocation `FlatPin` Copy-on-Write pin released by `release()`), and Go `[]Note` → `libsymusic_c` achieve **true O(1) zero-copy export** without transposing 4 separate arrays at every boundary; only variable-length UTF-8 `lyrics`/`markers` use Arrow-style `(utf8_data, utf8_offsets)` to avoid per-string heap allocations, while NumPy columnar workflows keep `to_numpy()` / `from_numpy()`.

Extensions reuse core logic across three layers without duplicating algorithms:

- **Layer 1 (0.7 — `c_score_abi.h`):** Pure C99 zero-copy AoS `SymusicCScore` v1 plus zero-link `static inline` domain formulas/validators; one native extension (for example a Rust MusicXML crate) builds `SymusicCScore` once and serves every host language.
- **Layer 2 (0.7 C++ & Python; 0.8+ Go & JS/TS):** Extensions running inside a host language import `symusic` natively and call `Score`/`Track`/`Event` methods (`to`, `resample`, `clip`, `pedals`, `beats`, `pianoroll`) directly before or after crossing `SymusicCScore` (for example a GPU renderer calls `score.to(Second)` in the host before DMA-copying `notes` straight to GPU memory).
- **Layer 3 (0.8+ — `bindings/c/` `libsymusic_c`):** Language-agnostic C99 engine library operating directly on `SymusicCScore` for Go `cgo` / Rust / C callers, optionally surfaced via `PyCapsule("symusic._C_API")` / `napi_external` so native plugins reuse heavy C++ ops without linking a second library.

| Host / Extension | Data Carrier for `SymusicCScore` | Helper & Algorithm Reuse |
|---|---|---|
| **C++** (0.7) | `into_c_score(Score&&)` (`OwnedCScore`) / `borrow_c_score(const Score&)` (`CScoreView`, rvalue `= delete`) / `score_from_c_score` | `find_package(symusic)` accesses the full C++20 core directly |
| **Python** (0.7) | `PyCapsule("symusic_c_score")` (`__symusic_c_score__()` zero-copy via `AnchorVec::FlatPin` CoW / `Score.from_capsule(obj)`) | `import symusic` runs `to()`, `clip()`, `pedals()`, `pianoroll()` natively (0.8+ adds optional `symusic._C_API` capsule) |
| **Go** (0.8+) | `cgo` passing `*C.SymusicCScore` directly over `runtime.Pinner`-pinned `[]Note` slices (zero-copy synchronous borrow) | `import symusic` uses native Go methods; heavy codecs/synth call `libsymusic_c` |
| **Node / Bun** (0.8+) | `napi_external` wrapping `SymusicCScore*` (`sm.fromCScore` / `exportCScore`) | `import { Score } from "symusic"` uses native TS methods (0.8+ may expose `SymusicCApiV1`) |
| **Rust** (0.7 / 0.8+) | Zero-dep `#[repr(C)]` mirror crate (`symusic-abi`) matching `c_score_abi.h` | One crate exports `SymusicCScore` to Python/Go/Node/C++ and links `libsymusic_c` (0.8+) when standalone |
| **Browser JS / WASM** (0.8+) | Isomorphic `TypedArray` column mirror (`toColumns()` / `Score.fromColumns()`) | Native TS `Score`/`Track`/`Event` classes; no raw C pointers required |

#### Anti-Dangling & Lifetime Safety Contract

| Surface | Structural Guarantee |
|---|---|
| **Arrow-style movable `SymusicCScore`** | `release(self)` frees **only** backing buffers in `private_data` (never `free(self)`), sets `self->release = NULL` and `self->private_data = NULL`, and never depends on `&self`. Works identically for stack-allocated structs in C/C++/Go and `PyCapsule` move-out (`SymusicCScore local = *ptr; ptr->release = NULL;` + rename to `"used_symusic_c_score"`, while the capsule destructor frees the outer shell and calls `ptr->release` only if unconsumed). Double-consume raises `ValueError`. |
| **C++ compile-time escape prevention** | `into_c_score(Score&&)` returns move-only RAII `OwnedCScore` (100% self-contained, `.release_ownership()` for C/`PyCapsule`). `borrow_c_score(const Score&)` returns non-copyable, non-movable `CScoreView` with **`borrow_c_score(const Score&&) = delete`** and **no `release_ownership()`**, making borrowed pointers impossible to leak into temporaries or `PyCapsule`s. |
| **Python `AnchorVec::FlatPin` CoW (ARM64-safe)** | `AnchorVec`'s `Flat` buffer holds `std::atomic<uint32_t> export_pins`. `__symusic_c_score__()` pins via `try_share_flat()` (`relaxed` increment, 0 allocs); `release()` decrements (`memory_order_release`) and drops `shared_ptr` with **zero `PyObject*` and zero GIL**. Every non-`const` mutation AND `share()`/`share_begin()` promotion checks `export_pins.load(memory_order_acquire) != 0` and detaches via CoW first, leaving exported buffers 100% immutable even under `del score` or concurrent edits. `Track::name`, `lyrics`, `markers`, and `SymusicCTrack[]` descriptors are copied into `private_data` (never borrow mutable `std::string`). |
| **Go `cgo` (`cgocheck=2` clean)** | `libsymusic_c` strictly borrows `const SymusicCScore*` synchronously and never retains pointers past return. Go pins every slice backing array with `runtime.Pinner` (`defer pinner.Unpin()`) and allocates the tiny `SymusicCTrack[]` descriptor array in C memory (`defer C.free`), achieving zero-copy without violating Go's nested-pointer rule. |
| **Defensive consumer validation** | `Score.from_capsule` / `score_from_c_score` check `struct_size >= sizeof(SymusicCScore)`, `abi_version == 1`, `flags == 0`, `tpq >= 1`, `ttype <= 2`, non-`NULL` pointers whenever `count > 0`, monotonic `utf8_offsets`, and all field ranges per `semantics.md`, always invoking `release()` via RAII even on validation failure. |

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

**Deferred to 0.8+ (`bindings/c/include/symusic_c.h`):** The C99 engine library (`bindings/c/`) directly `#include`s `<symusic/c_score_abi.h>` and accepts/returns `SymusicCScore` directly alongside its first C-FFI consumer (`bindings/go` `cgo` in 0.8+), rather than introducing a second opaque `Score` handle, and may also expose a `const SymusicCApiV1*` function table to Python (`PyCapsule("symusic._C_API")`) and Node/Bun (`napi_external`). Node and Bun link the C++ `ValueStorage` core directly via N-API for MIDI/ABC wire I/O and FluidSynth synthesis while keeping `Score`/`Track`/events as native TypeScript objects ([JS & CLI](./js-cli.md)). In Go (`bindings/go`), `Score`, `Track`, and events are **native Go structs and slices** (so `score.Tracks[1].Notes[2].Pitch += 1` works natively with zero per-field `cgo` overhead and no `Score.Close()`, with straightforward Score/Track operations implemented directly in Go and verified against the shared `conformance/` suite), while **`cgo` over `bindings/c/` handles only the heavy boundaries**: MIDI/ABC I/O (`minimidi` / `symusic::abc`) and FluidSynth synthesis (`Synthesizer`, the one handle requiring `defer synth.Close()`). The C99 ABI rules are fixed now so core changes stay compatible with it:

| Rule | Contract |
|---|---|
| Opaque handles | `typedef struct symusic_synthesizer symusic_synthesizer_t;` is the sole opaque handle — `Score` always crosses directly as `SymusicCScore`, and zero C++ structs or STL types appear in C headers |
| Explicit ABI scalars | Integer fields and statuses use `<stdint.h>` fixed-width types (`int32_t`, `uint8_t`, ...), floating-point times and samples use IEEE-754 `float`/`double`, and host buffer lengths use `size_t`. No C `enum` appears in a signature or struct, because its size depends on the compiler |
| Buffers and strings | Explicit `(uint8_t** out_data, size_t* out_len)` outputs and read-only `(const uint8_t*, size_t)` inputs; an empty input may pass `NULL` with length 0. Strings and paths are UTF-8 with an explicit length: an embedded NUL is rejected rather than truncating, and Windows paths are converted from UTF-8 |
| Paired deallocation | Every allocated handle or byte buffer pairs with `symusic_*_free(...)`, so allocator boundaries never cross. Freeing `NULL` does nothing; a double free is undefined |
| Status and error | Every call returns an `int32_t` status: one stable code per row of the [error contract](../development/conventions.md#errors) (`INVALID_ARGUMENT`, `PARSE_ERROR`, `OVERFLOW`, `OUT_OF_RANGE`, `IO_ERROR`, `CANCELLED`, `RUNTIME_ERROR`, `BAD_ALLOC`), plus `UNKNOWN_ERROR`. Detail goes into an optional caller-allocated `symusic_error_t*` (`NULL` allowed; holds `code`, `int32_t sys_errno` for `IO_ERROR`, `message`, and optional byte offset) released with `symusic_error_clear(&err)`. There is no thread-local last error, because consecutive `cgo` calls may move across OS threads. When allocation fails, the status alone reports it and `message` stays `NULL` |
| Cancellation | Long-running calls such as `symusic_synthesizer_render` accept an optional `const uint8_t* cancel_flag` polled atomically at block boundaries, returning `CANCELLED` on request |
| Failure outputs | On failure every out pointer is set to `NULL` and every out length to 0 |
| Options | Every options struct starts with its own `size`, so a newer library reads an older caller's struct and uses defaults for the fields it lacks |
| Values, not borrows | Events and tracks cross as value snapshots or whole columns (`EventColumns` / `events_from_columns`). No pointer into a `std::vector` crosses the boundary, and a note list moves in one call, not one call per note |
| Exception boundary | Every `extern "C"` entry wraps its body in `try { ... } catch (...)` — zero C++ exceptions unwind across C |
| Versions | `symusic_abi_version()` gives the C ABI version and `symusic_has_feature(...)` reports optional parts such as synthesis; neither is the package version |

## 5. `tessera-order` Docs Ownership Matrix

Every architectural fact lives in **one** owning document (`docs/README.md`):

| Fact / Concern | Single Owning Document |
|---|---|
| Public API & cross-binding invariants | `conformance/semantics.md` |
| Module boundaries & storage design | `docs/design/architecture.md` |
| Benchmarks & failed-experiment evidence | `docs/design/evidence.md` |
| Build, CI, sanitizers & consumer tests | `docs/development/ci.md` & `RELEASING.md` |
| Planned debt & follow-up items | `ROADMAP.md` |
| Agent routing & review guardrails | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |
