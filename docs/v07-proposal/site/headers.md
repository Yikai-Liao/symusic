---
title: Headers & Spec
---

<TrackBanner
  track="Reference · All 3 Repos"
  version="0.7 Core MIT · packages/* Pre-1.0"
  versionTone="green"
  title="Headers, Repo Layouts, CMake & Meta-Standards"
  summary="Direct, uncollapsed browser for every changed header across symusic, pyvec v0.2, and minimidi v0.10, plus repository directory layouts, standardized CMake options and presets, and the unified engineering meta-standards enforced by CLI and Continuous Integration (CI)."
/>

<HeaderExplorer
  initial="meta-standards"
  :groups="[
    {
      title: 'Governance & Build',
      items: [
        { id: 'meta-standards', label: 'Meta-Standards & CLI/CI', path: 'symusic · minimidi · pyvec — Engineering Meta-Standards', badge: 'All 3', tone: 'blue', summary: 'Unified naming, architecture, file layout, comments/docs, Conventional Commits & Pull Request (PR) rules, plus clice/ruff/mypy/pyright/CMake CI enforcement.' },
        { id: 'cmake-options',  label: 'CMake Options & Presets', path: 'CMakeLists.txt · CMakePresets.json · pyproject.toml', badge: '3.21+', tone: 'green', summary: 'Six-option (0.7) static-only pure-MIT core symusic CMake surface, MINIMIDI_* & PYVEC_* options, retired 0.6 flags, standard presets, and 4-tier PRIVATE dependency resolution.' },
        { id: 'layout-symusic', label: 'symusic/ Layout', path: 'symusic/ (0.6 → 0.7 Directory Reorganization)', badge: '0.7', tone: 'green', summary: 'pure-MIT static core layout with stdlib-only include/symusic/, repo-private src/*_impl.h, multi-binding bindings/, and independently packaged packages/*.' },
        { id: 'layout-minimidi',label: 'minimidi/ Layout', path: 'minimidi/ (v0.10)', badge: 'v0.10', tone: 'green', summary: 'Standalone C++20 Standard MIDI File (SMF) library linked PRIVATE inside symusic::symusic.' },
        { id: 'layout-pyvec',   label: 'pyvec/ Layout', path: 'pyvec/ (v0.2 · Single-Header C++20)', badge: 'v0.2', tone: 'purple', summary: 'Zero-dependency C++20 single-header library (PyVec<T> + make_pinned<T>), isolated inside bindings/python/.' }
      ]
    },
    {
      title: 'symusic (include/symusic/)',
      items: [
        { id: 'symusic-mtype', label: 'mtype.h · time_unit.h', path: 'include/symusic/mtype.h & time_unit.h', badge: '0.7', tone: 'green', summary: 'Aliases (u8..f64, vec), Tick/Quarter/Second units, closed C++20 concepts, ParseError, ByteOverflow/enums, and options structs.' },
        { id: 'symusic-event', label: 'event.h', path: 'include/symusic/event.h', badge: '0.7', tone: 'green', summary: 'Empty TimeStamp<T> tag + explicit first-field time on all 8 events (standard-layout), range-checked native i64/f64 inputs.' },
        { id: 'symusic-track', label: 'track.h', path: 'include/symusic/track.h', badge: '0.7', tone: 'green', summary: 'Public single-parameter using Track<T = Tick> over ValueStorage, derived CC64 pedals(), strict Command-Query Separation (CQS).' },
        { id: 'symusic-score', label: 'score.h', path: 'include/symusic/score.h', badge: '0.7', tone: 'green', summary: 'Public single-parameter class Score<T = Tick>, read-only tpq(), from_midi/read_midi/to_midi/write_midi, clip/adjust_time/to/resample/pianoroll.' },
        { id: 'symusic-ops',   label: 'ops.h · conversion.h', path: 'include/symusic/ops.h & conversion.h', badge: '0.7', tone: 'green', summary: 'Free ValueStorage helpers: sort_tracks, sort_events, is_sorted, convert_time, and batch convert_times.' },
        { id: 'symusic-soa',   label: 'soa.h · pianoroll.h', path: 'include/symusic/soa.h & pianoroll.h', badge: '0.7', tone: 'green', summary: 'Pure header-only EventColumns<E> + events_from_columns (replacing 8 *Arr structs), and copyable vec<u8>-backed TrackPianoroll / ScorePianoroll with O(1) take().' },
        { id: 'symusic-audio', label: 'audio.h', path: 'include/symusic/audio.h', badge: '0.7 MIT', tone: 'green', summary: 'Zero-dependency pure-MIT AudioBuffer, RenderOptions, and to_wav()/write_wav() shared across companion synth packages (FluidSynth lives in packages/symusic-fluidsynth/).' },
        { id: 'symusic-c-abi', label: 'c_score_abi.h · c_score.h', path: 'include/symusic/c_score_abi.h (Frozen v1 C99 ABI) & c_score.h (C++20 RAII)', badge: 'v1 ABI', tone: 'blue', summary: 'Frozen v1 pure-C99 copying AoS snapshot with real typed pointers, borrowed/owned states, and stateless inline helpers in c_score_abi.h, paired with minimal C++20 RAII OwnedCScore / to_c_score in c_score.h and Python Score.from_c_score.' }
      ]
    },
    {
      title: 'bindings/c/ (0.8+)',
      items: [
        { id: 'symusic-c-engine', label: 'symusic_c.h', path: 'bindings/c/include/symusic_c.h', badge: '0.8+', tone: 'amber', summary: 'Pure-MIT C99 MIDI/WAV engine library operating directly on SymusicCScore with zero opaque handles (for Go cgo, Rust, and C callers).' }
      ]
    },
    {
      title: 'pyvec & minimidi (0.7)',
      items: [
        { id: 'pyvec-hpp',     label: 'pyvec/pyvec.hpp', path: 'pyvec/include/pyvec/pyvec.hpp', badge: 'v0.2', tone: 'purple', summary: 'Zero-dependency C++20 single header (Slice, PyVec<T>, make_pinned<T>).' },
        { id: 'minimidi-hpp',  label: 'minimidi/minimidi.hpp', path: 'minimidi/include/minimidi/minimidi.hpp', badge: 'v0.10', tone: 'green', summary: 'Zero-dependency C++20 single header: symmetric MidiFile/MidiFileReader/MidiFileWriter + MidiTrack/MidiTrackReader/MidiTrackWriter, unified Event (4B ChannelMessage + zero-copy Meta/SysEx), and 24B arena-backed MidiFile with raw payload replay.' }
      ]
    }
  ]"
>

<template #meta-standards>

### 1. Naming Meta-Standard (`symusic` · `minimidi` · `pyvec`)

| Entity | Enforceable Rule | Examples & Bans |
|---|---|---|
| **C++ types, concepts, enums, enumerators** | `PascalCase` | `TimeSignature`, `TimeEvent`, `ClipMode::Cut`, `PyVec`, `MidiFile`; ban lowercase types (drops `pycontainer::pyvec`) |
| **C++ functions, variables, public fields** | `snake_case` | `shift_time`, `min_duration`, `note_count`; ban `get_` prefix, `*_inplace`, arbitrary abbreviations (`dur`, `vel`, `num`) except MIDI units (`tpq`, `qpm`, `mspq`) & `ttype` |
| **Private `class` data members** | `snake_case_` (trailing `_`) | `tpq_`, `ext_owners_`; ban leading `_[A-Z]` and double `__` (reserved by C++) |
| **Constants (`constexpr` / `static const`)** | `kPascalCase` | `kDefaultTpq`, `kPageCap`, `kSortDoc` |
| **Template parameters** | `PascalCase`; `T` unit, `E` event, `S` storage | `template<TType T>`, `template<TimeEvent E>`, `template<TType T, StoragePolicy S>` |
| **Boolean predicates** | `is_*` on domain types (`is_empty`, `is_silent`, `is_sorted`) | Sequence containers (`std::vector`, `pyvec::PyVec`) keep `.empty()`; bindings use host idiom (`isEmpty()` JS, `IsEmpty()` Go) |
| **Verbs & I/O** | `void` mutates; `[[nodiscard]] const` produces; `from_*`/`to_*` memory vs `read_*`/`write_*` files/streams | Never `inplace=` flags or fluent `self` chaining; aggregate `*Options` structs instead of `bool` flags |
| **Macros** | `<REPO>_UPPER_CASE` (`SYMUSIC_*`, `MINIMIDI_*`, `PYVEC_*`) | Platform/compiler conditionals only (`SYMUSIC_COLD`); codegen macros (`REPEAT_ON`, X-macros) are banned |
| **Namespaces & files** | `<repo>`, `<repo>::detail`; `snake_case.h/.cpp` (`symusic`), `snake_case.hpp` (`minimidi`, `pyvec`) | C++ uses `#pragma once` only; ISO C99 uses `#ifndef SYMUSIC_*_H`; ban `using namespace` in headers; strict 4-group sorted `#include` |
| **C99 ABI & tests** | `SymusicC*` data structs, `symusic_*` funcs, `SYMUSIC_*` `#define`s; tests `test_<subject>_<case>` | Zero C `enum` in ABI; explicit `<stdint.h>` widths & `(ptr, len)` strings; regression fixtures named after issue |

### 2. Architecture, Comments & Documentation Meta-Rules

- **Architecture**: Unidirectional dependency Directed Acyclic Graph (DAG) (`bindings/*` → pure-MIT `symusic::symusic` → `PRIVATE` `minimidi`/`{fmt}`; companion `packages/*` over frozen `v1` `c_score_abi.h` / MIDI); single authority per rule; boundary validation; strict CQS + strong exception guarantee; values own / views borrow (`span`/`string_view` never stored); fixed 8-class error taxonomy (`invalid_argument`, `ParseError`, `overflow_error`, `out_of_range`, `filesystem_error`, `runtime_error`, `std::logic_error` (only for calls on a consumed `minimidi::MidiFileWriter`), implicit `bad_alloc`; ban `range_error`, `length_error`, `ios_base::failure`); zero mutable globals, zero RTTI/`dynamic_cast`, zero `<iostream>` in core headers.
- **Comments**: English-only; write interface comment first (what it hides, contract, units, errors); inline comments explain invariants, units, ownership, and alignment/aliasing—never restate signatures, narrate edit history, or keep commented-out code; every `TODO` cites `ROADMAP.md`. Python docstrings live at the binding site (`kNameDoc`) and generate `_core.pyi`.
- **Docs (`tessera-order` single-owner rule)**: Each fact lives in one owning doc (`conformance/semantics.md`, `docs/design/architecture.md`, `docs/design/evidence.md`, `docs/development/conventions.md`, `docs/development/ci.md`, `ROADMAP.md`, `AGENTS.md`). `skills/symusic/` uses plain CommonMark + GitHub tables only (zero Sphinx/MyST directives) and runs every example in CI.

### 3. Commit Title, Commit Message & Pull Request Meta-Rules

- **Title (Commits & PRs)**: Conventional Commits `<type>(<scope>): <summary>` — imperative, lowercase, no trailing period, `<= 64` chars; append `!` before `:` + `BREAKING CHANGE:` footer for breaking work.
- **Types**: `feat`, `fix`, `perf`, `refactor`, `docs`, `test`, `ci`, `build`, `style`, `chore`, `revert`.
- **Repo scope allowlists**: `symusic` (`core`, `io`, `synth`, `pianoroll`, `abi`, `python`, `js`, `go`, `c`, `cli`, `typing`, `cmake`, `docs`, `deps`, `ci`); `minimidi` (`stream`, `dom`, `writer`, `wire`, `cmake`, `bench`, `docs`, `ci`); `pyvec` (`flat`, `paged`, `pool`, `cmake`, `bench`, `docs`, `ci`).
- **PR & body discipline**: Never bundle `feat`/`fix`, `refactor`, and `perf` in one PR; body wrapped at 72 chars explaining *why*; PR body includes summary, exact verification commands run, `bench/ab.py` table on hot-path changes, and AI-tool disclosure when applicable.

### 4. Automated CLI & CI/CD Enforcement Matrix

Use standard existing tooling (`clice`, `ruff`, `mypy`, `pyright`, Catch2, CMake compile tests) rather than custom regex scripts across 3 repositories:

| Check | Local CLI / `prek` Hook | CI/CD Gate |
|---|---|---|
| **Formatting & C++20 lint** | `prek run` (`clice format`, `ruff format --check`) + `clice lint` (`.clang-tidy` w/ `readability-identifier-naming`, `modernize-use-nodiscard`, `bugprone-exception-escape`) | Required on all 3 repos |
| **Stdlib-only headers** | Dedicated CMake compile-test target including every `include/symusic/*.h` **without** linking `fmt`/`minimidi`/`pyvec`/`zpp_bits` under `-std=c++20 -pedantic-errors -Wall -Wextra -Werror` | Required `header-audit` job (Linux/macOS/Windows) |
| **C99 ABI (frozen `v1`)** | CMake compile & runtime test compiling `c_score_abi.h` (no `-lm`) with `gcc -std=c99 -pedantic-errors -Wall -Wextra -Werror` + alignment, UTF-8, `symusic_c_score_move` & `release()` round-trip assertions | Required `c-abi` job |
| **CMake consumers (static)** | `cmake --preset dev && ctest --preset dev` | GCC/Clang/MSVC static `consumer_submodule`, `consumer_fetchcontent`, clean `consumer_find_package`, `consumer_host_fmt`, WASM, CMake `3.21` floor |
| **Sanitizers** | `cmake --preset asan-ubsan && cmake --build --preset asan-ubsan -j2 && ctest --preset asan-ubsan` | Required AddressSanitizer (ASan) + UndefinedBehaviorSanitizer (UBSan) on all 3 repos |
| **Python typing & docs** | `ruff check`, `pytest tests/typecheck` (`mypy` & `pyright`; `ty` advisory) + `pytest tests/test_docs_examples.py` + `sphinx -W` | Required `python-typing` & `docs` jobs (`sphinx -W` + `linkcheck`) |
| **Commit & PR titles** | Conventional Commits (`<type>(<scope>): <summary>`, `<= 64` chars) | Required `pr-title` Action + C++ Catch2 / Python pytest semantics suites |

</template>

<template #cmake-options>

### Pure-MIT Core `symusic` CMake Options (`SYMUSIC_*`, CMake `3.21+`)

The core has six options in 0.7; `SYMUSIC_BUILD_C_API` is added in 0.8.

All build targets default `OFF` so `add_subdirectory` / `FetchContent` builds ONLY pure-MIT `symusic::symusic` (zero `dlopen`, zero `Threads`, zero GPL/LGPL). Companion packages under `packages/` own their own scoped `CMakeLists.txt` options (e.g., `SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED` requiring CMake `3.25+` inside `packages/symusic-fluidsynth/`).

| Option | Type | Default | Purpose |
|---|---|---|---|
| `SYMUSIC_BUILD_PYTHON` | `BOOL` | `OFF` (`ON` via `pyproject.toml`) | Build `symusic._core` nanobind extension (`bindings/python/`, consumes `pyvec v0.2`) |
| `SYMUSIC_BUILD_C_API` | `BOOL` | `OFF` *(0.8+)* | Build pure-MIT `libsymusic_c` C99 MIDI/WAV engine library (`bindings/c/`) |
| `SYMUSIC_BUILD_TESTS` | `BOOL` | `OFF` | Build C++20 Catch2 test suite (`tests/cpp/`) |
| `SYMUSIC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build C++20 microbenchmarks (`bench/`) |
| `SYMUSIC_BUILD_EXAMPLES` | `BOOL` | `OFF` | Build C++20 examples (`examples/cpp/`) |
| `SYMUSIC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` (`OFF` in `pyproject.toml`) | Generate `install()` rules & `symusicConfig.cmake` (`symusic::symusic`) |
| `SYMUSIC_PYTHON_STUB` | `FILEPATH` | `""` | Pre-generated `_core.pyi` from native build (cross-compiling wheels) |

### `minimidi` (`MINIMIDI_*`) & `pyvec` (`PYVEC_*`) CMake Options (CMake `3.21+`)

| Repo | Option | Type | Default | Purpose |
|---|---|---|---|---|
| `minimidi` | `MINIMIDI_BUILD_TESTS` / `MINIMIDI_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build malformed-SMF test corpus / throughput benchmarks |
| `minimidi` | `MINIMIDI_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | Install headers & `minimidiConfig.cmake` (`minimidi::minimidi`) |
| `pyvec` | `PYVEC_BUILD_TESTS` / `PYVEC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build C++20 cycle / exception-safety / `is_flat` tests & benchmarks |
| `pyvec` | `PYVEC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | Install `<pyvec/pyvec.hpp>` & `pyvecConfig.cmake` (`pyvec::pyvec`) |

### Retired 0.6 Flags → Standard CMake & `CMakePresets.json`

| Retired Flag | 0.7 Standard Replacement |
|---|---|
| `SYMUSIC_ENABLE_LTO` | Standard `CMAKE_INTERPROCEDURAL_OPTIMIZATION` (core target only, never leaked to `INTERFACE`; `release` preset) |
| `SYMUSIC_FAST_BUILD` | `CMakePresets.json` `dev` preset (`RelWithDebInfo`, IPO `OFF`) |
| `SYMUSIC_SANITIZE` / `SYMUSIC_ENABLE_COVERAGE` | `CMakePresets.json` `asan-ubsan` & `coverage` presets |
| `SYMUSIC_TIME_BUILD_RULES` | Standard `-DCMAKE_CXX_COMPILER_LAUNCHER="cmake;-E;time" -DCMAKE_CXX_LINKER_LAUNCHER="cmake;-E;time"` (Makefile and Ninja generators) |
| `SYMUSIC_WARN_ON_LEAKS` | Deleted in 0.7 with the binding's `nb::set_leak_warnings(false)` call; nanobind's default leak report stays on (false reports fixed upstream) |
| Pre-0.6.1 aliases (`BUILD_SYMUSIC_*`, `ENABLE_LTO`, `MEM_LEAK_WARNING`) | Deleted in 0.7 |
| Static core & standard CMake vars | Static-only `symusic::symusic` (no DLL export macros); honors `CMAKE_BUILD_TYPE`, `CMAKE_INTERPROCEDURAL_OPTIMIZATION`, `CMAKE_INSTALL_PREFIX`, `FETCHCONTENT_FULLY_DISCONNECTED` |

### Root `pyproject.toml` (Pure-MIT ~1–2 MB Default Wheel)

```toml
[project]
dependencies = ["numpy", "platformdirs", "click"]  # MIT/BSD; no rich, no pySmartDL; lazy import in _cli only

[project.scripts]
symusic = "symusic._cli:main"  # 0.7 AI-Native skill CLI (`symusic skill ...`, `version`); 0.8+ adds MIDI/render commands

[project.optional-dependencies]
fluidsynth = ["symusic-fluidsynth>=0.7,<0.8"]  # LGPL-2.1-or-later (packages/symusic-fluidsynth/)
abc        = ["symusic-abc>=0.7,<0.8"]         # GPL-2.0-or-later  (packages/symusic-abc/, zero-/tmp memfs subprocess)
# Explicit opt-in mixed-license convenience bundle (MIT core + LGPL FluidSynth + GPL ABC)
all        = ["symusic-fluidsynth>=0.7,<0.8", "symusic-abc>=0.7,<0.8"]

[tool.scikit-build.sdist]
exclude = ["packages/**", "3rdparty/abcmidi/**"]

[tool.scikit-build.cmake.define]
SYMUSIC_BUILD_PYTHON = "ON"
SYMUSIC_INSTALL      = "OFF"
```

</template>

<template #layout-symusic>

```text
symusic/                              # pure-MIT static core (root LICENSE = MIT)
  include/
    symusic.h                         # Public umbrella header (C++20 stdlib-only)
    symusic/
      mtype.h                         # u8..f64 aliases, closed concepts, errors, ByteOverflow/enums, *Options
      time_unit.h                     # Tick / Quarter / Second
      event.h                         # TimeStamp<T> empty tag + 8 standard-layout events
      track.h                         # Single-param using Track<T = Tick> + derived pedals()
      score.h                         # Single-param using Score<T = Tick> (read-only tpq(), MIDI I/O)
      ops.h                           # Free sort_tracks / sort_events / is_sorted
      conversion.h                    # Free convert_time / convert_times
      soa.h                           # Pure header-only ColumnEvent + EventColumns<E> + events_from_columns
      pianoroll.h                     # Copyable TrackPianoroll / ScorePianoroll (vec<u8>, O(1) take())
      audio.h                         # [NEW] Pure-MIT AudioBuffer, RenderOptions, to_wav/write_wav
      c_score_abi.h                   # [NEW] Frozen v1 pure-C99 copying AoS snapshot ABI
      c_score.h                       # [NEW] Minimal C++20 RAII bridge (OwnedCScore / to_c_score) over c_score_abi.h
      detail/                         # Internal stdlib-only storage.h helper required by public declarations only
  src/                                # Pure-MIT static C++20 sources + repo-private *_impl.h
    *_impl.h                          # [MOVED] Storage-generic BasicScore/BasicTrack/ops templates
    io/                               # [MOVED] Private minimidi adapter (no public include/symusic/io/)
    repr.cpp                          # [MOVED] Private {fmt} formatting (no public include/symusic/repr.h)
  bindings/                           # [NEW] Multi-binding root (replaces top-level py_src/ & python/)
    python/                           # [MOVED] nanobind + pyvec v0.2 + private zpp_bits SYMZ v2 pickle; PEP 562 lazy exports
    js/                               # [0.8+] TypeScript model + Wasm MIDI I/O on Node.js, Bun and browsers
    c/                                # [0.8+] Pure-MIT C99 MIDI/WAV engine (bindings/c/include/symusic_c.h)
    go/                               # [0.8+] Native Go structs + cgo over bindings/c/
  packages/                           # [NEW] Independently licensed/versioned companion packages (excluded from symusic sdist/CMake & 0.7 promise)
    symusic-fluidsynth/               # [NEW] LGPL-2.1-or-later FluidSynth 2.6+ backend (C99 + Python via c_score_abi.h)
    symusic-abc/                      # [NEW] GPL-2.0-or-later ABC backend (zero-/tmp pipe subprocess + memfs overlay on Python; WASI .wasm on JS)
  assets/soundfonts.json              # [NEW] Shared declarative SoundFont manifest (IDs, URLs, SHA-384, licenses)
  conformance/ & testdata/            # [NEW] Shared semantic spec (conformance/semantics.md) & MIDI fixtures
  bench/                              # [MOVED] Microbenchmarks
  docs/ & skills/                     # Single-owner docs (docs/README.md) & CommonMark agent skill
  CMakePresets.json & cmake/          # [NEW] Standard presets (dev/debug/asan-ubsan/coverage/release/wasm) + ConfigVersion
```

**Deleted from `symusic` core/distributions in 0.7:** `pySmartDL` (replaced by stdlib `urllib.request` + SHA-384 with zero fast-refresh progress bars), `3rdparty/prestosynth` & core `include/symusic/synth.h` / `src/synth.cpp`, `include/argparse.h`, `include/symusic/io/*`, `include/symusic/repr.h`, `include/symusic/vendor/`, `src/io/zpp.cpp` (moved private into `bindings/python/`), `cmake/abcmidi/`, `py_src/utils/process_runner.cpp`, `python/symusic/_abc.py`, `3rdparty/MetaMacro.h`, `3rdparty/pdqsort`, `unordered_dense.h`, `MANIFEST.in`, redundant `setuptools`/`scikit-build`, `pre_commit.sh`, `build_docs_with_pagefind.sh`.

</template>

<template #layout-minimidi>

```text
minimidi/
  CMakeLists.txt & CMakePresets.json  # CMake 3.21+, minimidi::minimidi target + dev/asan-ubsan/release presets
  cmake/                              # minimidiConfig.cmake + ConfigVersion.cmake
  include/minimidi/
    minimidi.hpp                      # Zero-dependency C++20 single header (Event, MidiFileReader/Writer, 24B arena MidiFile + raw payload replay)
  bindings/python/                    # Optional standalone Python binding (pip install minimidi, zero dep on symusic)
  tests/ & bench/                     # Malformed VLQ/SMPTE/SysEx corpus & streaming vs materialized benchmarks
  docs/ & AGENTS.md                   # Wire-format contract, unified C++20 rules, agent routing
```

</template>

<template #layout-pyvec>

```text
pyvec/
  CMakeLists.txt & CMakePresets.json  # Root CMake 3.21+ entry (pyvec::pyvec) + dev/asan-ubsan/release presets
  LICENSE                             # Dual-licensed MIT OR Apache-2.0
  include/pyvec/pyvec.hpp             # Zero-dependency C++20 single header (PyVec<T>, make_pinned<T>)
  tests/                              # Self-reinsert, cross-list cycle, is_flat, throwing-T, ASan/UBSan suite
  bench/                              # Shared PR benchmark harness
```

</template>

<template #symusic-mtype>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace symusic {

// Static-only C++20 core (zero DLL export macros).
using i8  = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using f32 = float;
using f64 = double;
template<typename T>
using vec = std::vector<T>; // drops legacy `using size_t` & `pyvec` pollution

template<typename Unit>
struct TimeUnit {
    using unit = Unit;
};
struct Tick : TimeUnit<i32> {};
struct Quarter : TimeUnit<f32> {};
struct Second : TimeUnit<f32> {};

// Closed unit concept: rejects user-defined TimeUnit subclasses at compile time (never link time).
template<typename T>
concept TType = std::same_as<T, Tick> || std::same_as<T, Quarter> || std::same_as<T, Second>;

template<TType T>
struct TimeStamp {
    using ttype = T;
    using unit  = typename T::unit;
    bool operator==(const TimeStamp&) const = default; // Required so derived events' = default operator== compiles in C++20
};

// Native wide numeric inputs (standard C++ convention; range-checked before narrowing to storage types).
template<TType T>
using time_input_t = std::conditional_t<std::same_as<T, Tick>, i64, f64>;

class ParseError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

enum class SortOrder : u8 { Ascending, Descending };
enum class ByteOverflow : u8 { Raise, Clamp };
enum class ClipMode : u8 { Keep, Drop, Cut };
enum class PianorollMode : u8 { Onset, Frame, Offset };
enum class AudioChannels : u8 { Mono = 1, Stereo = 2 };
enum class AudioEncoding : u8 { Pcm16, Float32 };

struct MidiReadOptions {
    ByteOverflow overflow = ByteOverflow::Raise; // Raise: reject >127 MIDI channel data bytes; Clamp: clamp to 127
};

struct ClipOptions {
    ClipMode head = ClipMode::Drop;
    ClipMode tail = ClipMode::Keep;
};

struct PianorollOptions {
    vec<PianorollMode> modes           = {PianorollMode::Frame, PianorollMode::Onset};
    std::pair<u8, u8>  pitch_range     = {0, 128}; // half-open [low, high)
    bool               encode_velocity = false;
};

} // namespace symusic
```

</template>

<template #symusic-event>

```cpp
#pragma once

#include <concepts>
#include <iosfwd>
#include <string>
#include <type_traits>

#include "symusic/mtype.h"

namespace symusic {

// Every numeric event inherits empty TimeStamp<T> and declares `time` as its first member,
// keeping std::is_standard_layout_v & std::is_trivially_copyable_v true.
template<TType T = Tick>
struct Note : TimeStamp<T> {
    typename T::unit time{0};
    typename T::unit duration{0};
    i8               pitch{0};
    i8               velocity{64}; // MIDI 1.0 default 0x40

    Note() = default;
    Note(time_input_t<T> time, time_input_t<T> duration, i64 pitch, i64 velocity = 64);

    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] bool             is_silent() const; // duration == 0 || velocity == 0
    void                           shift_pitch(i64 offset);
    void                           shift_velocity(i64 offset);
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Note&) const = default;
};

template<TType T = Tick>
struct Pedal : TimeStamp<T> { // derived on demand by Track::pedals(); never stored
    typename T::unit time{0};
    typename T::unit duration{0};

    Pedal() = default;
    Pedal(time_input_t<T> time, time_input_t<T> duration);

    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Pedal&) const = default;
};

template<TType T = Tick>
struct ControlChange : TimeStamp<T> {
    typename T::unit time{0};
    u8               number{0};
    u8               value{0};

    ControlChange() = default;
    ControlChange(time_input_t<T> time, i64 number, i64 value); // both 0..127

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};

    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct KeySignature : TimeStamp<T> {
    typename T::unit time{0};
    i8               fifths{0}; // -7..7 (replaces key)
    bool             minor{false};

    KeySignature() = default;
    KeySignature(time_input_t<T> time, i64 fifths, bool minor = false);

    [[nodiscard]] u8          tonic() const; // (7 * fifths + 9 * minor) mod 12 floored, 0..11
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const KeySignature&) const = default;
};

template<TType T = Tick>
struct Tempo : TimeStamp<T> {
    typename T::unit time{0};
    i32              mspq{500000}; // microseconds per quarter (> 0)

    Tempo() = default; // no 2-number constructor: Tempo<Tick>{0, 120} does not compile
    [[nodiscard]] static Tempo         from_qpm(time_input_t<T> time, f64 qpm);
    [[nodiscard]] static Tempo         from_mspq(time_input_t<T> time, i64 mspq);
    [[nodiscard]] static i32           qpm_to_mspq(f64 qpm);
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq) {
        if (mspq <= 0) {
            throw std::invalid_argument("mspq must be positive");
        }
        return 60000000.0 / static_cast<f64>(mspq);
    }

    [[nodiscard]] f64         qpm() const;
    void                      set_qpm(f64 qpm);
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const Tempo&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};

    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value); // -8192..8191

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const PitchBend&) const = default;
};

template<TType T = Tick>
struct TextEvent : TimeStamp<T> { // renamed from TextMeta
    typename T::unit time{0};
    std::string      text{}; // UTF-8

    TextEvent() = default;
    TextEvent(time_input_t<T> time, std::string text);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TextEvent&) const = default;
};

// Closed event concept: only the 8 concrete event templates over TType (rejects TimeStamp<T> and custom subclasses).
template<typename E>
concept TimeEvent = requires { typename E::ttype; } && TType<typename E::ttype> && (
    std::same_as<E, Note<typename E::ttype>>
    || std::same_as<E, Pedal<typename E::ttype>>
    || std::same_as<E, ControlChange<typename E::ttype>>
    || std::same_as<E, TimeSignature<typename E::ttype>>
    || std::same_as<E, KeySignature<typename E::ttype>>
    || std::same_as<E, Tempo<typename E::ttype>>
    || std::same_as<E, PitchBend<typename E::ttype>>
    || std::same_as<E, TextEvent<typename E::ttype>>
);

template<typename T>
concept HasDuration = TimeEvent<T> && requires(T t) {
    { t.duration } -> std::convertible_to<typename T::unit>;
}; // fixes 0.6 HashDuration typo

template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset);

template<TimeEvent E>
std::ostream& operator<<(std::ostream& os, const E& event);

extern template struct Note<Tick>;
extern template struct Note<Quarter>;
extern template struct Note<Second>; // ... and likewise for all 8 events

} // namespace symusic
```

</template>

<template #symusic-track>

```cpp
#pragma once

#include <concepts>
#include <span>
#include <string>

#include "symusic/detail/storage.h"
#include "symusic/event.h"
#include "symusic/pianoroll.h"

namespace symusic {

// Complete class template declaration lives in installed headers (stdlib-only);
// out-of-line member definitions live in repo-private src/track_impl.h and are explicitly instantiated.
namespace detail {
template<TType T, StoragePolicy S>
struct BasicTrack {
    using ttype = T;
    using unit  = typename T::unit;
    template<typename E>
    using Vec = typename S::template Vec<E>;

    std::string           name;
    u8                    program = 0; // 0..127
    bool                  is_drum = false;
    Vec<Note<T>>          notes;
    Vec<ControlChange<T>> controls;
    Vec<PitchBend<T>>     pitch_bends;
    Vec<TextEvent<T>>     lyrics; // stored pedals removed; derived via pedals()

    BasicTrack() = default;
    explicit BasicTrack(std::string name, i64 program = 0, bool is_drum = false);
    BasicTrack(
        std::string           name,
        i64                   program,
        bool                  is_drum,
        Vec<Note<T>>          notes,
        Vec<ControlChange<T>> controls,
        Vec<PitchBend<T>>     pitch_bends,
        Vec<TextEvent<T>>     lyrics
    );

    [[nodiscard]] unit          start() const;
    [[nodiscard]] unit          end() const;
    [[nodiscard]] bool          is_empty() const;
    [[nodiscard]] vec<Pedal<T>> pedals() const; // derived from CC64 in controls
    [[nodiscard]] std::string   to_string() const;
    [[nodiscard]] std::string   summary() const;
    bool                        operator==(const BasicTrack& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicTrack clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;
    [[nodiscard]] BasicTrack adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;
    [[nodiscard]] TrackPianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;
};
} // namespace detail

// Public single-parameter alias backed by std::vector (ValueStorage)
template<TType T = Tick>
using Track = detail::BasicTrack<T, detail::ValueStorage>;

template<TType T>
std::ostream& operator<<(std::ostream& os, const Track<T>& track);

extern template struct detail::BasicTrack<Tick, detail::ValueStorage>;
extern template struct detail::BasicTrack<Quarter, detail::ValueStorage>;
extern template struct detail::BasicTrack<Second, detail::ValueStorage>;

} // namespace symusic
```

</template>

<template #symusic-score>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string>

#include "symusic/track.h"

namespace symusic {

// Complete class template declaration lives in installed headers (stdlib-only);
// out-of-line member definitions live in repo-private src/score_impl.h and are explicitly instantiated.
namespace detail {
template<TType T, StoragePolicy S>
class BasicScore {
public:
    using ttype      = T;
    using unit       = typename T::unit;
    using track_type = BasicTrack<T, S>;
    template<typename E>
    using Vec      = typename S::template Vec<E>;
    using TrackVec = typename S::template TrackVec<T>;

    TrackVec              tracks;
    Vec<TimeSignature<T>> time_signatures;
    Vec<KeySignature<T>>  key_signatures;
    Vec<Tempo<T>>         tempos;
    Vec<TextEvent<T>>     markers;

    BasicScore() = default;       // tpq() == 960
    explicit BasicScore(i64 tpq); // >= 1
    BasicScore(
        i64                   tpq,
        TrackVec              tracks,
        Vec<TimeSignature<T>> time_signatures,
        Vec<KeySignature<T>>  key_signatures,
        Vec<Tempo<T>>         tempos,
        Vec<TextEvent<T>>     markers
    );

    // Core MIDI: in-memory codecs (from_*/to_*) vs file I/O (read_*/write_*); no DataFormat enum
    [[nodiscard]] static BasicScore from_midi(
        std::span<const u8> bytes, const MidiReadOptions& opts = {}
    );
    [[nodiscard]] static BasicScore read_midi(
        const std::filesystem::path& path, const MidiReadOptions& opts = {}
    );
    [[nodiscard]] vec<u8> to_midi() const; // requires tpq() in 1..32767
    void                  write_midi(const std::filesystem::path& path) const;

    [[nodiscard]] i32         tpq() const;
    [[nodiscard]] unit        start() const;
    [[nodiscard]] unit        end() const;
    [[nodiscard]] std::size_t note_count() const;
    [[nodiscard]] std::size_t track_count() const;
    [[nodiscard]] bool        is_empty() const;
    [[nodiscard]] vec<unit>   beats(time_input_t<T> start = 0) const;
    [[nodiscard]] vec<unit>   downbeats(time_input_t<T> start = 0) const;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool                      operator==(const BasicScore& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicScore clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;
    [[nodiscard]] BasicScore adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;
    template<TType To>
    [[nodiscard]] BasicScore<To, S> to(time_input_t<To> min_duration = 0) const;
    [[nodiscard]] BasicScore<Tick, S> resample(i64 tpq, i64 min_duration = 0) const;
    [[nodiscard]] ScorePianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;

private:
    i32 tpq_ = 960;
};
} // namespace detail

// Public single-parameter alias backed by std::vector (ValueStorage)
template<TType T = Tick>
using Score = detail::BasicScore<T, detail::ValueStorage>;

template<TType T>
std::ostream& operator<<(std::ostream& os, const Score<T>& score);

extern template class detail::BasicScore<Tick, detail::ValueStorage>;
extern template class detail::BasicScore<Quarter, detail::ValueStorage>;
extern template class detail::BasicScore<Second, detail::ValueStorage>;

extern template Score<Tick> Score<Tick>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Tick>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second> Score<Tick>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick> Score<Quarter>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Quarter>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second> Score<Quarter>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick> Score<Second>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Second>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second> Score<Second>::to<Second>(time_input_t<Second>) const;

} // namespace symusic
```

</template>

<template #symusic-ops>

```cpp
#pragma once

#include <concepts>
#include <span>

#include "symusic/score.h"

namespace symusic {

// ops.h — vector/span operations for ValueStorage callers (keys per conformance/semantics.md)
template<TType T>
void sort_tracks(vec<Track<T>>& tracks, SortOrder order = SortOrder::Ascending);

template<TimeEvent E>
void sort_events(vec<E>& events, SortOrder order = SortOrder::Ascending);

template<TimeEvent E>
[[nodiscard]] bool is_sorted(std::span<const E> events, SortOrder order = SortOrder::Ascending);

// conversion.h — point and batch time conversion through a score's tempo map without copying
template<TType To, TType From>
[[nodiscard]] typename To::unit convert_time(
    time_input_t<From> time, const Score<From>& context
);

template<TType To, TType From>
[[nodiscard]] vec<typename To::unit> convert_times(
    std::span<const typename From::unit> times, const Score<From>& context
);

} // namespace symusic
```

</template>

<template #symusic-soa>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <span>
#include <string_view>
#include <tuple>

#include "symusic/event.h"

namespace symusic {

// soa.h — pure header-only descriptor-driven column view (excludes TextEvent; KeySignature::minor as u8;
// zero extern-template declarations needed).
template<typename E>
concept ColumnEvent = TimeEvent<E> && !std::same_as<E, TextEvent<typename E::ttype>>;

template<ColumnEvent E>
class EventColumns {
public:
    explicit EventColumns(std::span<const E> events);
    [[nodiscard]] std::size_t size() const noexcept;
    template<std::size_t I>
    [[nodiscard]] auto& column() noexcept;
    template<std::size_t I>
    [[nodiscard]] const auto& column() const noexcept;
    void                 for_each(auto&& visit);
    void                 for_each(auto&& visit) const;
    [[nodiscard]] vec<E> to_events() const; // validates every row before building any event
};

template<ColumnEvent E, typename... T>
[[nodiscard]] vec<E> events_from_columns(std::span<const T>... columns);

// pianoroll.h — dense vec<pianoroll_t> (u8) row-major value types with O(1) take() and zeroing moves
using pianoroll_t = u8;

class TrackPianoroll { // axes: (mode, pitch, time); copyable & movable value type
public:
    TrackPianoroll(std::size_t mode_dim, std::size_t pitch_dim, std::size_t time_dim);
    TrackPianoroll(const TrackPianoroll&)            = default;
    TrackPianoroll& operator=(const TrackPianoroll&) = default;
    TrackPianoroll(TrackPianoroll&& other) noexcept;            // zeroes other's dims
    TrackPianoroll& operator=(TrackPianoroll&& other) noexcept; // self-move-safe; zeroes other's dims
    ~TrackPianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t&                 operator()(std::size_t mode, std::size_t pitch, std::size_t time);
    [[nodiscard]] const pianoroll_t&           operator()(std::size_t mode, std::size_t pitch, std::size_t time) const;
    void set(std::size_t mode, std::size_t pitch, std::size_t start, std::size_t duration, pianoroll_t value); // bounds-checked (out_of_range)
    void clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t>                                  take() && noexcept;
};

class ScorePianoroll { // axes: (mode, track, pitch, time); copyable & movable value type
public:
    ScorePianoroll(std::size_t mode_dim, std::size_t track_dim, std::size_t pitch_dim, std::size_t time_dim);
    ScorePianoroll(const ScorePianoroll&)            = default;
    ScorePianoroll& operator=(const ScorePianoroll&) = default;
    ScorePianoroll(ScorePianoroll&& other) noexcept;            // zeroes other's dims
    ScorePianoroll& operator=(ScorePianoroll&& other) noexcept; // self-move-safe; zeroes other's dims
    ~ScorePianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t& operator()(std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time);
    [[nodiscard]] const pianoroll_t& operator()(
        std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time
    ) const;
    void set(std::size_t mode, std::size_t track, std::size_t pitch, std::size_t start, std::size_t duration, pianoroll_t value); // bounds-checked (out_of_range)
    void clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t>                                               take() && noexcept;
};

} // namespace symusic
```

</template>

<template #symusic-audio>

```cpp
#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>

#include "symusic/mtype.h"

namespace symusic {

// Universal per-render contract shared across companion synth backend packages (packages/*)
struct RenderOptions {
    AudioChannels              channels      = AudioChannels::Stereo;
    std::optional<std::size_t> sample_frames = {}; // empty => backend-chosen length
    f64                        tail_seconds  = 1.0;
};

struct AudioBuffer {
    vec<f32>    samples; // interleaved (sample_frames * channels)
    std::size_t channels    = 0;
    int         sample_rate = 0;

    [[nodiscard]] std::size_t sample_frames() const;
    [[nodiscard]] vec<u8>     to_wav(AudioEncoding encoding = AudioEncoding::Pcm16) const;
};

// Zero-dependency pure-MIT WAV encoders (Pcm16 default; Float32 optional)
[[nodiscard]] vec<u8> to_wav(
    std::span<const f32> samples,
    int                  sample_rate,
    AudioChannels        channels,
    AudioEncoding        encoding = AudioEncoding::Pcm16
);
void write_wav(
    const std::filesystem::path& path,
    const AudioBuffer&           audio,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);
void write_wav(
    const std::filesystem::path& path,
    std::span<const f32>         samples,
    int                          sample_rate,
    AudioChannels                channels,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

} // namespace symusic
```

**Companion Synth Backend (separately packaged under `packages/`, bounded `>=0.7,<0.8`, backend options excluded from core 0.7 stability promise):**
- `packages/symusic-fluidsynth/` (`LGPL-2.1-or-later`, `pip install "symusic[fluidsynth]"`, `from symusic import FluidSynth`) — consumes `SymusicCScore` copying snapshots via frozen `v1` `c_score_abi.h`. (Legacy 0.6 `prestosynth` is removed from `symusic` in 0.7.)

</template>

<template #symusic-c-abi>

### C99 Zero-Dependency Interchange Header (`include/symusic/c_score_abi.h`, Frozen `v1` in 0.7)

```c
#ifndef SYMUSIC_C_SCORE_ABI_H
#define SYMUSIC_C_SCORE_ABI_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Frozen v1 interchange layout in symusic 0.7 (never modified across 0.7.x / 1.x;
 * an incompatible layout would ship under a new capsule name). */
#define SYMUSIC_C_ABI_VERSION 1u
#define SYMUSIC_TTYPE_TICK 0u
#define SYMUSIC_TTYPE_QUARTER 1u
#define SYMUSIC_TTYPE_SECOND 2u

/* 4-byte encoded time scalar: raw two's-complement int32_t (TICK) or IEEE-754 float32 (QUARTER / SECOND).
 * Stored as uint32_t and decoded via memcpy helpers below (zero union type-punning in C99 and C++20). */
typedef uint32_t SymusicCTimeBits;

static inline int32_t symusic_c_time_to_tick(SymusicCTimeBits bits) {
    int32_t out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

static inline float symusic_c_time_to_f32(SymusicCTimeBits bits) {
    float out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

static inline SymusicCTimeBits symusic_c_time_from_tick(int32_t tick) {
    SymusicCTimeBits out;
    memcpy(&out, &tick, sizeof(out));
    return out;
}

static inline SymusicCTimeBits symusic_c_time_from_f32(float value) {
    SymusicCTimeBits out;
    memcpy(&out, &value, sizeof(out));
    return out;
}

/* Checked size_t multiplication: returns 1 on overflow, 0 on success (writes *out). */
static inline int symusic_c_mul_overflow(size_t count, size_t elem_size, size_t* out) {
    if (elem_size != 0 && count > SIZE_MAX / elem_size) return 1;
    *out = count * elem_size;
    return 0;
}

/* Self-contained AoS event structs allocated by the producer's copying snapshot arena.
 * Consumers index typed arrays directly (track->notes[i]); `_pad` bytes are zero-initialized by the arena. */
typedef struct {
    SymusicCTimeBits time_bits;
    SymusicCTimeBits duration_bits;
    int8_t           pitch;
    int8_t           velocity;
    uint8_t          _pad[2];
} SymusicCNote; /* 12 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          number;
    uint8_t          value;
    uint8_t          _pad[2];
} SymusicCControl; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          value;
} SymusicCPitchBend; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          mspq;
} SymusicCTempo; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          numerator;
    uint8_t          denominator;
    uint8_t          _pad[2];
} SymusicCTimeSignature; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int8_t           fifths;
    uint8_t          minor; /* 0 or 1 */
    uint8_t          _pad[2];
} SymusicCKeySignature; /* 8 bytes */

/* Variable-length UTF-8 text: Arrow-style offsets avoid N per-string allocations.
 * utf8_offsets has (count + 1) entries (NULL allowed when count == 0; check count < SIZE_MAX);
 * when count > 0, utf8_offsets[0] == 0 and item i is utf8_data[utf8_offsets[i]..utf8_offsets[i + 1]]. */
typedef struct {
    size_t                  count;
    const SymusicCTimeBits* time_bits;
    const uint8_t*          utf8_data;
    const size_t*           utf8_offsets;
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
    size_t                       struct_size; /* must equal sizeof(SymusicCScore) */
    uint32_t                     abi_version; /* SYMUSIC_C_ABI_VERSION (1) */
    uint32_t                     flags;       /* reserved, must be 0 */
    int32_t                      tpq;         /* >= 1 */
    uint8_t                      ttype;       /* SYMUSIC_TTYPE_{TICK,QUARTER,SECOND} */
    uint8_t                      _pad[3];
    const SymusicCTrack*         tracks;
    size_t                       track_count;
    const SymusicCTempo*         tempos;
    size_t                       tempo_count;
    const SymusicCTimeSignature* time_signatures;
    size_t                       time_signature_count;
    const SymusicCKeySignature*  key_signatures;
    size_t                       key_signature_count;
    SymusicCTexts                markers;
    /* Owned snapshot: release != NULL (frees private_data only, never free(self), then zeroes *self).
     * Borrowed synchronous view: release == NULL && private_data == NULL. */
    void (*release)(struct SymusicCScore* self);
    void* private_data;
} SymusicCScore;

/* Arrow-style ownership transfer: moves *src to *dst (caller ensures *dst holds no unreleased score)
 * and zero-initializes *src via struct assignment (ISO C99 null-pointer safe, never memset). */
static inline void symusic_c_score_move(SymusicCScore* dst, SymusicCScore* src) {
    if (dst == src) return;
    *dst = *src;
#ifdef __cplusplus
    SymusicCScore empty{};
#else
    SymusicCScore empty = {0};
#endif
    *src = empty;
}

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

/* Returns 0.0 if mspq <= 0 (symmetric with symusic_qpm_to_mspq returning 0 on invalid qpm). */
static inline double symusic_mspq_to_qpm(int32_t mspq) {
    if (mspq <= 0) return 0.0;
    return 60000000.0 / (double)mspq;
}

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

### C++20 Resource Acquisition Is Initialization (RAII) Bridge (`include/symusic/c_score.h`)

```cpp
namespace symusic {

class OwnedCScore { // move-only RAII owner; safe across threads & PyCapsule hand-off
public:
    OwnedCScore() noexcept = default;
    [[nodiscard]] static OwnedCScore from_raw(SymusicCScore&& raw) noexcept; // requires an owned (release != NULL) or zeroed raw; adopts it & zeroes raw
    OwnedCScore(const OwnedCScore&)            = delete;
    OwnedCScore& operator=(const OwnedCScore&) = delete;
    OwnedCScore(OwnedCScore&&) noexcept;
    OwnedCScore& operator=(OwnedCScore&&) noexcept;
    ~OwnedCScore() noexcept; // invokes raw.release(&raw) if non-null
    [[nodiscard]] explicit operator bool() const noexcept; // false when empty / moved-from / released
    [[nodiscard]] const SymusicCScore* get() const & noexcept; // nullptr when empty / moved-from / released
    const SymusicCScore*               get() const && = delete; // blocks dangling to_c_score(s).get()
    [[nodiscard]] SymusicCScore        release_ownership() && noexcept;
};

template<TType T>
[[nodiscard]] OwnedCScore to_c_score(const Score<T>& score);               // copying linear snapshot
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore& c);         // borrowing: requires c.ttype == T (else invalid_argument); NEVER invokes c.release()
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(OwnedCScore&& owned);            // consuming: requires ttype == T (else invalid_argument); RAII releases once (even on throw)

} // namespace symusic
```

</template>

<template #symusic-c-engine>

```c
#ifndef SYMUSIC_C_H
#define SYMUSIC_C_H

#include <symusic/c_score_abi.h>

#if defined(SYMUSIC_C_SHARED)
  #if defined(_WIN32)
    #if defined(SYMUSIC_C_EXPORTS)
      #define SYMUSIC_C_API __declspec(dllexport)
    #else
      #define SYMUSIC_C_API __declspec(dllimport)
    #endif
  #elif defined(__GNUC__) || defined(__clang__)
    #define SYMUSIC_C_API __attribute__((visibility("default")))
  #else
    #define SYMUSIC_C_API
  #endif
#else
  #define SYMUSIC_C_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Pure-MIT C99 MIDI & WAV engine (0.8+): zero opaque handles — Score always crosses
 * directly as SymusicCScore. Optional synth packages (e.g. packages/symusic-fluidsynth/)
 * ship their own C99 headers taking `const SymusicCScore*`. */

#define SYMUSIC_OK 0
#define SYMUSIC_INVALID_ARGUMENT 1
#define SYMUSIC_PARSE_ERROR 2
#define SYMUSIC_OVERFLOW 3
#define SYMUSIC_OUT_OF_RANGE 4
#define SYMUSIC_IO_ERROR 5
#define SYMUSIC_RUNTIME_ERROR 6
#define SYMUSIC_BAD_ALLOC 7
#define SYMUSIC_UNKNOWN_ERROR 8

#define SYMUSIC_BYTE_OVERFLOW_RAISE 0u
#define SYMUSIC_BYTE_OVERFLOW_CLAMP 1u

typedef struct {
    int32_t     code;
    int32_t     sys_errno;       /* non-zero for IO_ERROR only */
    const char* message;         /* UTF-8; released via symusic_error_clear */
    size_t      message_len;
    size_t      byte_offset;     /* valid iff has_byte_offset != 0 */
    uint8_t     has_byte_offset; /* 0 or 1 */
} symusic_error_t;

typedef struct {
    size_t  size;     /* caller sets sizeof(*opts); newer libs default trailing fields */
    uint8_t overflow; /* SYMUSIC_BYTE_OVERFLOW_RAISE (0) or SYMUSIC_BYTE_OVERFLOW_CLAMP (1) */
} symusic_midi_read_options_t;

typedef struct {
    const float* samples; /* read-only interleaved (sample_frames * channels) */
    size_t       sample_frames;
    uint32_t     channels; /* 1 or 2 */
    int32_t      sample_rate;
} symusic_audio_buffer_t;

SYMUSIC_C_API uint32_t symusic_abi_version(void);   /* returns SYMUSIC_C_ABI_VERSION (1) */
SYMUSIC_C_API uint32_t symusic_c_api_version(void); /* engine function-table version */
SYMUSIC_C_API void     symusic_error_clear(symusic_error_t* err);

/* MIDI codecs operating directly on SymusicCScore (zeroes *out_score on failure;
 * on success caller invokes out_score->release(out_score)). */
SYMUSIC_C_API int32_t symusic_from_midi(
    const uint8_t*                     data,
    size_t                             len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
SYMUSIC_C_API int32_t symusic_read_midi(
    const char*                        path,
    size_t                             path_len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
SYMUSIC_C_API int32_t symusic_to_midi(
    const SymusicCScore* score, uint8_t** out_data, size_t* out_len, symusic_error_t* err
);
SYMUSIC_C_API int32_t symusic_write_midi(
    const SymusicCScore* score, const char* path, size_t path_len, symusic_error_t* err
);

/* Zero-dependency pure-MIT WAV encoder (encoding: 0 = Pcm16, 1 = Float32) */
SYMUSIC_C_API int32_t symusic_to_wav(
    const symusic_audio_buffer_t* audio,
    uint8_t                       encoding,
    uint8_t**                     out_data,
    size_t*                       out_len,
    symusic_error_t*              err
);

SYMUSIC_C_API void symusic_bytes_free(uint8_t* ptr);

#ifdef __cplusplus
}
#endif
#endif /* SYMUSIC_C_H */
```

</template>

<template #pyvec-hpp>

```cpp
#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace pyvec {

// Normalized C++ slice spec (step != 0; Python bindings normalize negative indices first)
struct Slice {
    std::size_t    start = 0;
    std::size_t    count = 0;
    std::ptrdiff_t step  = 1;
};

template<typename T>
class PyVec {
public:
    using value_type      = T;
    using handle_type     = std::shared_ptr<T>;
    using iterator        = /* random-access value iterator (T&) */;
    using const_iterator  = /* random-access const value iterator (const T&) */;
    using shared_iterator = /* random-access handle iterator (handle_type) */;

    PyVec() = default;
    PyVec(const PyVec& other); // Deep copy, matching std::vector
    PyVec(PyVec&& other) noexcept = default;
    PyVec& operator=(const PyVec& other);
    PyVec& operator=(PyVec&& other) noexcept = default;
    static PyVec adopt(std::vector<T>&& vec); // O(1) adopt into Mode::Flat

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t cap);
    void                      swap(PyVec& other) noexcept;
    [[nodiscard]] bool        is_flat() const noexcept;        // True only in Mode::Flat
    [[nodiscard]] T*          flat_data() noexcept;            // nullptr unless Flat
    [[nodiscard]] const T*    flat_data() const noexcept;      // nullptr unless Flat
    [[nodiscard]] T&          operator[](std::size_t i);
    [[nodiscard]] const T&    operator[](std::size_t i) const;
    [[nodiscard]] T&          at(std::size_t i); // Throws std::out_of_range
    [[nodiscard]] const T&    at(std::size_t i) const;
    [[nodiscard]] T&          front();
    [[nodiscard]] const T&    front() const;
    [[nodiscard]] T&          back();
    [[nodiscard]] const T&    back() const;

    iterator        begin() noexcept;        iterator        end() noexcept;
    const_iterator  begin() const noexcept;  const_iterator  end() const noexcept;
    const_iterator  cbegin() const noexcept; const_iterator  cend() const noexcept;
    shared_iterator share_begin();           shared_iterator share_end();

    [[nodiscard]] handle_type share(std::size_t i);
    void                      set_shared(std::size_t i, handle_type handle);
    void                      push_back(const T& value);
    void                      push_back(T&& value);
    template<typename... Args>
    T&                        emplace_back(Args&&... args);
    void                      push_back_shared(handle_type handle);
    void                      insert(std::size_t pos, const T& value);
    void                      insert(std::size_t pos, T&& value);
    void                      insert_shared(std::size_t pos, handle_type handle);
    [[nodiscard]] handle_type pop(std::size_t pos);
    void                      erase(std::size_t pos);
    template<typename Pred>
    std::size_t               erase_if(Pred pred);
    void                      clear() noexcept;

    void                extend(std::span<const T> values);
    void                extend_shared(PyVec& other);
    void                extend_shared(std::span<const handle_type> handles);
    [[nodiscard]] PyVec slice_shared(Slice s);
    void                replace_slice_shared(Slice s, PyVec& other);
    void                replace_slice_shared(Slice s, std::span<const handle_type> handles);
    void                erase_slice(Slice s);

    template<typename Compare = std::less<T>>
    void sort(Compare comp = {});
    void permute(std::span<const std::size_t> order);
    void reverse();

    [[nodiscard]] PyVec shallow_copy();
    bool                operator==(const PyVec& other) const;
};

// ~20-line thread-local 4KB page pool (aliasing std::shared_ptr<T>) for trivially destructible T <= 64 B;
// non-trivial types forward directly to std::make_shared<T>.
template<typename T, typename... Args>
[[nodiscard]] std::shared_ptr<T> make_pinned(Args&&... args);

} // namespace pyvec
```

</template>

<template #minimidi-hpp>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace minimidi {

using ByteSpan = std::span<const std::uint8_t>;

struct TpqDivision {
    std::uint16_t ticks_per_quarter;
    bool          operator==(const TpqDivision&) const = default;
};

struct SmpteDivision {
    std::int8_t  frames_per_second;
    std::uint8_t ticks_per_frame;
    bool         operator==(const SmpteDivision&) const = default;
};
using Division = std::variant<TpqDivision, SmpteDivision>;

struct Header {
    std::uint16_t format      = 1;
    std::uint16_t track_count = 0;
    Division      division    = TpqDivision{960};
    bool          operator==(const Header&) const = default;
};

enum class MetaType : std::uint8_t {
    Text          = 0x01,
    TrackName     = 0x03,
    Lyric         = 0x05,
    Marker        = 0x06,
    EndOfTrack    = 0x2F,
    SetTempo      = 0x51,
    SmpteOffset   = 0x54,
    TimeSignature = 0x58,
    KeySignature  = 0x59
};

struct TimeSignatureData {
    std::uint8_t numerator               = 4;
    std::uint8_t denominator             = 4;
    std::uint8_t clocks_per_click        = 24;
    std::uint8_t thirty_seconds_per_beat = 8;
    bool         operator==(const TimeSignatureData&) const = default;
};

struct KeySignatureData {
    std::int8_t fifths = 0; // -7..7
    bool        minor  = false;
    bool        operator==(const KeySignatureData&) const = default;
};

// Fixed-size channel voice payloads (1..2 B; preserve raw >127 data bytes verbatim)
struct NoteOff {
    std::uint8_t pitch    = 0;
    std::uint8_t velocity = 0;
    bool         operator==(const NoteOff&) const = default;
};

struct NoteOn {
    std::uint8_t       pitch    = 0;
    std::uint8_t       velocity = 0;
    [[nodiscard]] bool is_note_off() const noexcept { return velocity == 0; }
    bool               operator==(const NoteOn&) const = default;
};

struct PolyPressure {
    std::uint8_t pitch    = 0;
    std::uint8_t pressure = 0;
    bool         operator==(const PolyPressure&) const = default;
};

struct ControlChange {
    std::uint8_t number = 0;
    std::uint8_t value  = 0;
    bool         operator==(const ControlChange&) const = default;
};

struct ProgramChange {
    std::uint8_t program = 0;
    bool         operator==(const ProgramChange&) const = default;
};

struct ChannelPressure {
    std::uint8_t pressure = 0;
    bool         operator==(const ChannelPressure&) const = default;
};

struct PitchBend {
    std::uint8_t lsb = 0;
    std::uint8_t msb = 64; // center = 0 (8192 -> lsb=0, msb=64)

    [[nodiscard]] std::int16_t     value() const noexcept;
    [[nodiscard]] static PitchBend from_value(std::int32_t value); // wide checked encode (-8192..8191)
    bool                           operator==(const PitchBend&) const = default;
};

using ChannelBody = std::variant<
    NoteOff,
    NoteOn,
    PolyPressure,
    ControlChange,
    ProgramChange,
    ChannelPressure,
    PitchBend>; // 3 B (2 B payload + 1 B tag)

// Composed 4 B value shared identically by streaming MidiTrackReader & owning MidiTrack
struct ChannelMessage {
    std::uint8_t channel = 0; // 0..15; declared once instead of repeated 7x
    ChannelBody  body    = NoteOff{};

    [[nodiscard]] bool is_note_off() const noexcept;
    bool               operator==(const ChannelMessage&) const = default;
};

// Zero-copy Meta & SysEx payloads (explicit type/kind byte)
struct Meta {
    std::uint8_t type = 0;
    ByteSpan     data = {};

    [[nodiscard]] std::optional<std::uint32_t>     tempo_mspq() const noexcept;
    [[nodiscard]] std::optional<TimeSignatureData> time_signature() const noexcept;
    [[nodiscard]] std::optional<KeySignatureData>  key_signature() const noexcept;
    [[nodiscard]] std::string_view                 text() const noexcept;
};

struct SysEx {
    std::uint8_t kind = 0xF0; // 0xF0 or 0xF7
    ByteSpan     data = {};
};

using EventBody = std::variant<ChannelMessage, Meta, SysEx>;

// Single unified Event aggregate yielded by both streaming MidiTrackReader and owning MidiTrack
struct Event {
    std::uint64_t tick = 0;
    EventBody     body = ChannelMessage{};
};

struct ParseError : std::runtime_error {
    std::size_t byte_offset = 0;
    std::size_t track_index = 0;
    std::size_t event_index = 0;
    ParseError(const std::string& msg, std::size_t off, std::size_t trk, std::size_t ev);
};

class MidiTrackReader {
public:
    [[nodiscard]] std::size_t track_index() const noexcept;
    [[nodiscard]] ByteSpan    raw_bytes() const noexcept;

    // Streams Events in file order; stops early if fn returns false.
    // Returns eot_delta on End-of-Track, or std::nullopt on early stop / missing EOT.
    template<typename Fn>
        requires(std::invocable<Fn&, const Event&> && std::convertible_to<std::invoke_result_t<Fn&, const Event&>, bool>)
    [[nodiscard]] std::optional<std::uint32_t> for_each(Fn&& fn) const;
};

class MidiFileReader {
public:
    class Iterator {
    public:
        [[nodiscard]] MidiTrackReader operator*() const noexcept;
        Iterator&                     operator++();
        bool                          operator==(std::default_sentinel_t) const noexcept;
    };

    [[nodiscard]] static MidiFileReader   from_bytes(ByteSpan bytes); // O(1) header validation, 0 heap alloc
    [[nodiscard]] const Header&           header() const noexcept;
    [[nodiscard]] Iterator                begin() const; // for (MidiTrackReader t : reader)
    [[nodiscard]] std::default_sentinel_t end() const noexcept;
};

class MidiTrackWriter {
public:
    MidiTrackWriter(const MidiTrackWriter&)            = delete;
    MidiTrackWriter& operator=(const MidiTrackWriter&) = delete;

    void write(std::uint64_t delta, ChannelMessage msg);
    void write(std::uint64_t delta, Meta msg);
    void write(std::uint64_t delta, SysEx msg);
    void write(std::uint64_t delta, const EventBody& body);
    void write_tempo(std::uint64_t delta, std::uint32_t mspq);
    void write_time_signature(std::uint64_t delta, const TimeSignatureData& ts);
    void write_key_signature(std::uint64_t delta, const KeySignatureData& ks);
    void write_text(std::uint64_t delta, MetaType type, std::string_view text);
};

class MidiFileWriter {
public:
    MidiFileWriter(std::uint32_t format, Division division);
    MidiFileWriter(std::uint32_t format, std::uint32_t ticks_per_quarter);

    template<typename Fn>
        requires(std::invocable<Fn&, MidiTrackWriter&>)
    void write_track(Fn&& fn, std::uint64_t eot_delta = 0);

    // Finalizes and consumes writer (subsequent write_track / finish / write_file throw std::logic_error)
    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path);
};

// Arena-backed owning track: 24 B trivially copyable/destructible records + single contiguous bytes_ arena.
// Zero per-message malloc, zero destructor loop, zero third-party deps; yields const Event (blocks track[0] = ev).
class MidiTrack {
public:
    std::uint32_t eot_delta = 0;

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t event_count, std::size_t payload_bytes = 0);

    [[nodiscard]] const Event operator[](std::size_t i) const noexcept;
    [[nodiscard]] const Event at(std::size_t i) const;

    class Iterator {
    public:
        using difference_type = std::ptrdiff_t;
        using value_type      = Event;

        [[nodiscard]] const Event operator*() const noexcept;
        Iterator&                 operator++() noexcept;
        Iterator                  operator++(int) noexcept;
        bool                      operator==(const Iterator&) const noexcept = default;
    };

    [[nodiscard]] Iterator begin() const noexcept;
    [[nodiscard]] Iterator end() const noexcept;

    void push(std::uint64_t tick, ChannelMessage msg);
    void push(std::uint64_t tick, Meta msg);
    void push(std::uint64_t tick, SysEx msg);
    void push(const Event& ev); // Self-alias safe: stages Meta/SysEx spans from bytes_ before realloc
    void push_tempo(std::uint64_t tick, std::uint32_t mspq);
    void push_time_signature(std::uint64_t tick, const TimeSignatureData& ts);
    void push_key_signature(std::uint64_t tick, const KeySignatureData& ks);
    void push_text(std::uint64_t tick, MetaType type, std::string_view text);

    void replace(std::size_t i, const Event& ev); // Self-alias safe
    void erase(std::size_t i);
    void sort(); // Stable sort on 24 B POD records by tick
    void clear() noexcept;
    void compact(); // Reclaims unused bytes_ arena space left by replace() / erase()

    [[nodiscard]] bool operator==(const MidiTrack& other) const noexcept;

private:
    struct MetaRef {
        std::uint32_t offset;
        std::uint32_t len;
        std::uint8_t  type;
    };
    struct SysExRef {
        std::uint32_t offset;
        std::uint32_t len;
        std::uint8_t  kind;
    };
    struct Record {
        std::uint64_t                                   tick = 0;
        std::variant<ChannelMessage, MetaRef, SysExRef> body = ChannelMessage{};
    };
    std::vector<Record>       records_;
    std::vector<std::uint8_t> bytes_;
};

struct MidiFile {
    std::uint16_t          format   = 1;                // SMF Format 0, 1, or 2
    Division               division = TpqDivision{960}; // tracks.size() is the sole track-count authority (never desyncs)
    std::vector<MidiTrack> tracks;

    [[nodiscard]] static MidiFile from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile read_file(const std::filesystem::path& path);

    void sort();

    // Checked SMF writer (enforces wire limits; rejects unsorted ticks before unsigned subtraction)
    [[nodiscard]] std::vector<std::uint8_t> to_bytes() const;
    void                                    write_file(const std::filesystem::path& path) const;

    // Separate raw payload replay (rejects unsorted ticks; preserves exact ticks, order, raw payloads incl. >127 bytes, EOT delta;
    // status bytes may be re-encoded deterministically rather than preserving original running status)
    [[nodiscard]] std::vector<std::uint8_t> to_bytes_raw() const;
    void                                    write_file_raw(const std::filesystem::path& path) const;
    bool                                    operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

</template>

</HeaderExplorer>
