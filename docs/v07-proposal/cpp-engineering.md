# Engineering Meta-Standards, Repo Layouts, CMake & C99 ABI

One unified engineering contract across **`symusic`**, **`minimidi`**, and **`pyvec`**: naming, architecture, file and directory structure, comments and documentation, commits and pull requests, standardized CMake options and presets, automated CLI/CI enforcement, and the two-header C99 ABI.

## 1. Unified Engineering Meta-Standards & CLI / CI Enforcement

Every rule below applies uniformly to `symusic`, `minimidi`, and `pyvec`. Anything that can be checked mechanically is enforced by existing toolchain gates (`clice`, `ruff`, `mypy`, `pyright`, Catch2, and CMake compile tests), wired into both local git hooks (`prek.toml`) and GitHub Actions CI so local checks and CI gates never diverge.

### 1.1 Naming Meta-Standard (C++20, C99 ABI, Files & Bindings)

| Entity | Rule (`symusic` · `minimidi` · `pyvec`) | Examples & Bans |
|---|---|---|
| C++ types, concepts, enums, enumerators | `PascalCase` | `TimeSignature`, `TimeEvent`, `ClipMode::Cut`, `PyVec`, `MidiFile`; ban lowercase type names (replaces legacy `pycontainer::pyvec`) |
| C++ functions, variables, public struct fields | `snake_case` | `shift_time`, `min_duration`, `note_count`; ban `get_` prefix, ban `*_inplace`, ban arbitrary abbreviations (`dur`, `vel`, `num`) except established MIDI units (`tpq`, `qpm`, `mspq`) & `ttype` |
| Private `class` data members | `snake_case_` (trailing underscore) | `tpq_`, `ext_owners_`; never leading `_` + uppercase (`_Ty`) or double underscore (`__COUNT`, reserved by C++) |
| Constants (`constexpr` / `static const`) | `UPPER_CASE` | `DEFAULT_TPQ`, `PAGE_CAP`, `SORT_DOC` |
| Template parameters | `PascalCase`; `T` unit, `E` event, `R` range | `template<TType T>`, `template<TimeEvent E>`, `template<std::ranges::input_range R>` |
| Boolean predicates | `is_*` on domain types (`is_empty`, `is_silent`, `is_sorted`) | STL sequence containers (`std::vector`, `pyvec::PyVec`) keep `.empty()`; bindings use host idiom (`isEmpty()` JS, `IsEmpty()` Go) |
| Mutators vs producers & I/O verbs | Plain verb `void` mutates; `const` returning produces; `from_*`/`to_*` memory codecs vs `read_*`/`write_*` file/stream I/O | `score.shift_time(dt)` (`void`), `score.clip(...)` (`const`), `Score::from_midi` / `Score::read_midi`; never `inplace=` flags or fluent `self` chaining |
| Preprocessor macros | `<REPO>_UPPER_CASE` (`SYMUSIC_*`, `MINIMIDI_*`, `PYVEC_*`) | Compiler/platform conditionals only (`SYMUSIC_COLD`); codegen macros (`REPEAT_ON`, X-macros) are banned |
| Namespaces | Root `<repo>` + `<repo>::detail`; optional sub-modules `<repo>::<ext>` | `symusic`, `symusic::detail`, `symusic::py`, `minimidi`, `pyvec`; ban `using namespace` in headers and `namespace std` injection |
| Files & headers | `snake_case.h`/`.cpp` (`symusic`); `snake_case.hpp` (standalone `minimidi`, `pyvec`) | `<lib>/<lib>.hpp` entry + `<lib>/detail/`; `*_impl.h` templates stay in repo-private `src/`; one concept per header |
| C99 ABI (`c_score_abi.h` / `symusic_c.h`) | `SymusicC*` data structs; `symusic_*` functions & `symusic_*_t` types; `SYMUSIC_*` `#define`s | Zero C `enum` in ABI signatures/structs; explicit `<stdint.h>` widths & `(ptr, len)` strings |
| Bindings & tests | PEP 8 `snake_case` (Python), `lowerCamelCase` (JS/TS), `PascalCase` exported (Go), `snake_case` (Rust); tests `test_<subject>_<case>` | Single spelling per concept across every binding; regression files in `tests/testcases/` named after issue/bug |

### 1.2 Architecture & API Design Meta-Standard

- **Unidirectional dependency DAG:** `bindings/*` → `symusic::symusic` (`std::vector` event lists, C++20, **pure MIT**: zero GPL, zero LGPL, zero `dlopen`, zero `Threads`) → `PRIVATE` implementation deps (`minimidi`, `{fmt}`). `pyvec` is isolated inside `bindings/python/`. License-separated companions live in independently packaged **`packages/`** subfolders (`packages/symusic-fluidsynth/` LGPL, `packages/symusic-abc/` GPL), consuming frozen `v1` `c_score_abi.h` (`SymusicCScore`) or MIDI bytes with independent versioning outside core `symusic`'s 0.7 stability promise (0.6 `prestosynth` is removed from `symusic`).
- **One authority per piece of knowledge:** Event field descriptors, field ranges, closed-set enums, error mappings, and cross-binding rules (`conformance/semantics.md`) each live in one place.
- **Validate at the boundary, trust the type inside:** Constructors, setters, parsers, `from_numpy`, and mutators validate every value before writing. Direct assignment to a public C++ struct field is unchecked, never compromises memory safety, and encoders validate every field they write.
- **Strict CQS & strong exception guarantee:** Mutators return `void` (Python `None`) and validate/compute before committing so failures leave objects unchanged. Producers are `[[nodiscard]] const` returning fresh objects. Container protocols (`MutableSequence.pop`, `__iadd__`, `std::vector::erase`) keep host standard-library return values.
- **Values own, views borrow:** Default to value semantics (`std::vector`, rule of zero, `explicit` 1-arg ctors, zero `new`/`delete`/`malloc`). `std::span` / `std::string_view` appear only as parameters or locals, never escaping or stored as members; `std::shared_ptr` appears only in `bindings/python/` (`pyvec::PyVec`).
- **Options structs, never boolean flag chains:** Two or more optional settings (or an extensible set) take one namespace-scope aggregate `const *Options& opts = {}` with defaults for every field (append new fields at the end for designated initializers). A single closed choice takes an `enum class` (`SortOrder`), never `bool`.
- **Fixed error taxonomy:** Only `std::invalid_argument`, `ParseError`, `std::overflow_error`, `std::out_of_range` (indexes only), `std::filesystem::filesystem_error`, `std::runtime_error`, `std::logic_error` (only for calls on a consumed `minimidi::MidiFileWriter`), and implicit `std::bad_alloc` (ban `std::range_error`, `std::length_error`, `std::ios_base::failure`, bare `std::exception`; zero exceptions across `extern "C"`).
- **Safety, concurrency & integer aliases:** `noexcept` only where throwing is impossible (moves, `swap`, dtors); named casts only; zero union/`reinterpret_cast` type punning; `std::in_range` / checked narrowing; zero mutable globals (`I.2`/`I.22`), zero RTTI/`dynamic_cast`, zero virtual inheritance, zero `<iostream>` in core headers, no C++20 modules. Standalone `minimidi` and `pyvec` use `std::uint*_t`/`std::int*_t`; `symusic` keeps `u8..f64` inside `namespace symusic` and drops `using size_t` pollution.

### 1.3 File & Header Structure Meta-Standard

`repr.h` has no global `fmt::formatter<std::shared_ptr<T>>` specialization, which is an ODR hazard for host projects using `fmt`.

- **Stdlib-only public C++ headers:** Every file under `include/symusic/` uses C++20 standard-library headers only (`<iosfwd>` in headers, `<ostream>` in `.cpp`, zero `<fmt/...>`, `<minimidi/...>`, `<pyvec/...>`, `<zpp_bits...>`, or `vendor/`). `symusic::symusic` is a **static-only** C++20 library (no Windows DLL export macros). Public `include/symusic/track.h` and `score.h` provide complete class template declarations for `Track<T>` and `Score<T>`, while out-of-line member function definitions and the event-range algorithms the Python binding shares (`*_impl.h`), `shift_time`, MIDI I/O, and `{fmt}` repr live in repo-private `src/` with explicit per-unit instantiations. `EventColumns<E>` and `events_from_columns` are header-only inline in `soa.h`.
- **Include guards & include ordering:** C++ headers use `#pragma once` only (no `#ifndef`); ISO C99 headers (`c_score_abi.h`, `symusic_c.h`) use strict `#ifndef SYMUSIC_*_H` guards. Strict IWYU in 4 blank-line-separated alphabetical groups: (1) own header, (2) C/C++ standard library `<...>`, (3) third-party `<...>`, (4) project `"..."`.
- **Workspace & dependency hygiene:** Submodules live under `3rdparty/` pinned to release tags (never edited in place or tracking branch heads); build directories stay outside the source tree (only `build/` for `clice lint`).

### 1.4 Comments & Documentation Meta-Standard

- **Language:** Code, comments and logs are in English; documentation may be in English or Chinese.
- **Code comments:** Write the interface comment before implementing a public type or function (state what it hides, caller contract, units, and failure modes), as a `/** */` block with NumPy docstring sections (`Parameters`, `Returns`, `Throws`, `Notes`, `Examples`) and no `@` tags. Inline comments explain **invariants, units, ownership, alignment/aliasing, and non-obvious trade-offs**—never restate signatures, narrate edit history, or retain commented-out dead code. Every `TODO` must cite a `ROADMAP.md` item.
- **Python docstrings:** Single source at the binding site (`NAME_DOC` in `bindings/python/`), propagated into generated `_core.pyi` (never hand-edit generated stubs).
- **Single-owner documentation (`tessera-order` rule):** Each architectural fact lives in **one** owning document (§5). Update the owning document and delete obsolete text; never accumulate dated reports or decision-record graveyards.
- **User guides & skills (`skills/symusic/`):** Plain CommonMark + GitHub tables only (zero Sphinx/MyST directives, roles, or `(label)=` targets so agents, GitHub, and Read the Docs share one file). Document what callers cannot infer (semantics, units, defaults, copy vs mutate, pitfalls); every code snippet runs in CI; omit unmeasured performance claims and prose restating adjacent code; new Markdown paragraphs occupy one line.

### 1.5 Commit Title, Commit Message & Pull Request Meta-Standard

- **Title format (Commits & PRs, identical across all 3 repos):** [Conventional Commits v1.0.0](https://www.conventionalcommits.org/en/v1.0.0/) — `<type>(<scope>): <summary>` (or `<type>: <summary>` when repo-wide): **imperative, lowercase, no trailing period, at most 64 characters**. Append `!` before `:` for breaking changes (`feat(core)!: drop pyvec from public headers`).
- **Allowed types:** `feat` (new public API/capability), `fix` (bug fix), `perf` (measured speedup), `refactor` (structure without behavior change), `docs` (docs/docstrings/comments), `test` (tests only), `ci` (workflows/CI scripts), `build` (CMake/packaging/deps), `style` (formatting only), `chore` (other maintenance), `revert`.
- **Allowed scopes per repo:**
  - `symusic`: `core`, `io`, `synth`, `pianoroll`, `abi`, `python`, `js`, `go`, `c`, `cli`, `typing`, `cmake`, `docs`, `deps`, `ci`
  - `minimidi`: `stream`, `dom`, `writer`, `wire`, `cmake`, `bench`, `docs`, `ci`
  - `pyvec`: `flat`, `paged`, `pool`, `cmake`, `bench`, `docs`, `ci`
- **Commit body (when non-trivial):** Blank line after title, wrapped at 72 chars; explain **why** (problem, invariant, rejected alternative), not a line-by-line diff recap; include `Fixes #...` / `Refs #...` and `BREAKING CHANGE: <migration>` footer when applicable.
- **Pull request discipline:** One clear goal per PR—keep behavior changes (`feat`/`fix`), structural refactors (`refactor`), and performance optimizations (`perf`) in **separate commits and PRs**. The PR title becomes the squash-merge commit and feeds auto-generated release notes. Every PR body states: (1) user-visible summary & motivation, (2) exact verification commands run & what is left to CI, (3) `bench/ab.py` A/B table when touching `src/`/`include/` hot paths, and (4) AI-tool disclosure if AI-assisted.

### 1.6 Automated CLI & CI/CD Enforcement Matrix

Use standard existing tooling (`clice`, `ruff`, `mypy`, `pyright`, Catch2, CMake compile tests) rather than maintaining duplicated regex linters across 3 repositories:

| Rule Category | Local CLI / Hook (`prek.toml` · CMake) | CI/CD Gate (GitHub Actions) |
|---|---|---|
| **Formatting** | `prek run` (`clice format` / `.clang-format`, `ruff format --check`, trailing whitespace/EOF) | Required check on all 3 repos (identical `.clang-format`) |
| **C++20 static lint & naming** | `clice lint` (`.clang-tidy`: `readability-identifier-naming`, `modernize-use-nodiscard`, `google-explicit-constructor`, `bugprone-exception-escape`, `bugprone-dangling-handle`, `cppcoreguidelines-owning-memory`, `avoid-non-const-global-variables`) | Required `lint` job using compiled `build/compile_commands.json` |
| **Public header stdlib-only gate** | Dedicated CMake compile-test target including every `include/symusic/*.h` **without** linking `fmt`/`minimidi`/`pyvec`/`zpp_bits` under `-std=c++20 -pedantic-errors -Wall -Wextra -Werror` (compiler-enforced, zero regex scripts) | Required `header-audit` job on Linux/macOS/Windows |
| **C99 ABI (frozen `v1`)** | CMake compile & runtime test compiling `c_score_abi.h` (no `-lm`) with `gcc -std=c99 -pedantic-errors -Wall -Wextra -Werror` plus overflow, alignment, UTF-8, `symusic_c_score_move`, and `release()` round-trip assertions | Required `c-abi` job + `cgo` test under `GOEXPERIMENT=cgocheck2` (0.8+) |
| **CMake consumer matrix** | `cmake --preset dev && ctest --preset dev` | Required `cmake-consumers` matrix across GCC, Clang, and MSVC (static `symusic::symusic`): `consumer_submodule`, `consumer_fetchcontent`, `consumer_find_package` (clean prefix with no system `fmt`, calling `score.to_string()`), `consumer_host_fmt`, WASM configure, and CMake `3.21` floor |
| **Sanitizers** | `cmake --preset asan-ubsan && cmake --build --preset asan-ubsan -j2 && ctest --preset asan-ubsan` | Required `sanitizers` (ASan + UBSan) on all 3 repos |
| **Python typing & stubs** | `ruff check`, `pytest tests/typecheck` (`mypy` & `pyright` against installed base + extras wheels with `py.typed`; `ty` runs advisory until post-1.0) | Required `python-typing` (`mypy`, `pyright`; `ty` advisory) + 0.6→0.7 public diff migration check |
| **Docs & skill guides** | `pytest tests/test_docs_examples.py` (executes snippets, rejects Sphinx/MyST directives in `skills/symusic/`) + `sphinx-build -W` | Required `docs` job (`sphinx -W` + `linkcheck` + example execution) |
| **Commit & PR titles** | Conventional Commits (`<type>(<scope>): <summary>`, `<= 64` chars) | Required `pr-title` GitHub Action |
| **Shared semantics** | C++ Catch2 + Python `pytest` suites verifying [semantics.md](./semantics.md) (cross-language `conformance/` fixture runner joins in 0.8+ with JS/Go) | Required C++ & Python test suites |

## 2. Repository Directory Layouts (`0.6 → 0.7`)

### `symusic` (`0.6 → 0.7` Reorganization)

```text
symusic/
  include/
    symusic.h                   # Public umbrella header (C++20 stdlib-only)
    symusic/                    # Public C++20 declarations (stdlib-only) + frozen v1 C99 ABI
      mtype.h                   # u8..f64 aliases, concepts, ParseError, enums, *Options
      time_unit.h               # Tick / Quarter / Second time units
      event.h                   # TimeStamp<T> empty tag + 8 events + shift_time
      track.h                   # Public single-param using Track<T = Tick> + derived pedals()
      score.h                   # Public single-param using Score<T = Tick> (read-only tpq(), MIDI I/O)
      ops.h                     # Free sort_tracks / sort_events / is_sorted
      conversion.h              # Free convert_time (point and batch overloads)
      soa.h                     # Header-only inline ColumnEvent + EventColumns<E> + events_from_columns
      pianoroll.h               # TrackPianoroll / ScorePianoroll (vec<u8>, O(1) take())
      audio.h                   # [NEW] Pure-MIT AudioBuffer, RenderOptions, to_wav/write_wav (replaces core synth.h)
      c_score_abi.h             # [NEW] Frozen v1 standalone pure-C99 copying AoS interchange ABI
      c_score.h                 # [NEW] Minimal C++20 RAII bridge (OwnedCScore / to_c_score / score_from_c_score)
  src/                          # Pure-MIT static C++20 core sources + repo-private out-of-line *_impl.h
    *_impl.h                    # [MOVED] Out-of-line Score/Track/ops definitions + event-range algorithms shared with bindings/python
    io/                         # [MOVED] Private minimidi adapter (no public include/symusic/io/)
    repr.cpp                    # [MOVED] Private {fmt} formatting (no public include/symusic/repr.h)
  bindings/                     # [NEW] Multi-binding root (replaces top-level py_src/ & python/)
    python/                     # [MOVED] nanobind + pyvec v0.2 + private zpp_bits SYMZ v2 pickle; PEP 562 lazy exports
    js/                         # [0.8+] TypeScript model + Wasm MIDI I/O on Node.js, Bun and browsers
    c/                          # [0.8+] Pure-MIT C99 MIDI/WAV engine library (bindings/c/include/symusic_c.h)
    go/                         # [0.8+] Native Go structs + cgo over bindings/c/
  packages/                     # [NEW] Independently licensed/versioned companion packages (excluded from symusic sdist/CMake & 0.7 stability promise)
    symusic-fluidsynth/         # [NEW] LGPL-2.1-or-later FluidSynth 2.6.3 backend (`pip install "symusic[fluidsynth]"`, via c_score_abi.h)
    symusic-abc/                # [NEW] GPL-2.0-or-later ABC backend (`pip install "symusic[abc]"`, per-call zero-temp-file subprocess over pipes + memfs overlay; WASI .wasm on JS)
  assets/soundfonts.json        # [NEW] Declarative SoundFont manifest (IDs, URLs, SHA-384, licenses; shared across synth backends)
  conformance/ & testdata/      # [NEW] Shared semantics spec (conformance/semantics.md) & MIDI fixtures
  bench/                        # [MOVED] Repeatable microbenchmarks
  docs/ & skills/               # Single-owner docs (docs/README.md) & CommonMark agent skill
  CMakePresets.json & cmake/    # [NEW] Standard presets (dev/debug/asan-ubsan/coverage/release/wasm) + ConfigVersion
```

**Removed from `symusic` core/distributions in 0.7:** `pySmartDL` (replaced by stdlib `urllib.request` + SHA-384 + atomic temp-file rename with zero fast-refresh progress bars), `3rdparty/prestosynth` & core `include/symusic/synth.h` / `src/synth.cpp` (0.6 `prestosynth` removed from `symusic`; third-party backends can consume `c_score_abi.h` externally), `include/argparse.h`, `include/symusic/io/*`, `include/symusic/repr.h`, `include/symusic/vendor/`, `src/io/zpp.cpp` (moved private into `bindings/python/`), `cmake/abcmidi/` & `py_src/utils/process_runner.cpp` & `python/symusic/_abc.py` (moved into separately packaged **`packages/{symusic-fluidsynth,symusic-abc}/`**, excluded from root `symusic` sdists, wheels, and CMake targets), `3rdparty/MetaMacro.h`, `3rdparty/pdqsort`, dead `unordered_dense.h`, `MANIFEST.in`, redundant `setuptools`/`scikit-build` build deps, and stray `pre_commit.sh` / `build_docs_with_pagefind.sh`.

### `minimidi` (`v0.10`)

```text
minimidi/
  CMakeLists.txt & CMakePresets.json # CMake 3.21+, minimidi::minimidi target + dev/asan-ubsan/release presets
  cmake/                             # minimidiConfig.cmake + ConfigVersion.cmake
  include/minimidi/
    minimidi.hpp                     # Zero-dep C++20 single header: unified Event, MidiFileReader/Writer, 24B arena MidiFile + raw payload replay
  bindings/python/                   # Optional standalone Python binding (pip install minimidi, zero dep on symusic)
  tests/ & bench/                    # Malformed VLQ/SMPTE/SysEx corpus & streaming vs materialized benchmarks
  docs/ & AGENTS.md                  # Wire-format contract, unified C++20 rules, agent routing
```

### `pyvec` (`v0.2` — Zero-Dependency C++20 Single Header)

```text
pyvec/
  CMakeLists.txt & CMakePresets.json # Root CMake 3.21+ entry (pyvec::pyvec) + dev/asan-ubsan/release presets
  LICENSE                            # Dual-licensed MIT OR Apache-2.0
  include/pyvec/pyvec.hpp            # Zero-dependency C++20 single header (PyVec<T>, make_handle<T>)
  tests/                             # Self-reinsert, cross-list cycle, is_flat, throwing-T exception safety, ASan/UBSan suite
  bench/                             # Shared PR benchmark harness
```

*(A future Rust companion crate for `pyvec` remains an independent post-0.7 idea and is not part of `symusic 0.7`.)*

## 3. Standardized CMake Options, Presets & Universal Consumption

All three core repositories (`symusic`, `minimidi`, `pyvec`) require **CMake 3.21+** (`PROJECT_IS_TOP_LEVEL`; companion `packages/symusic-fluidsynth/` explicitly checks **CMake 3.25+** when bundling FluidSynth), drop `LANGUAGES C` from core `project()`, export `VERSION` + `ConfigVersion.cmake`, and follow one option grammar with three prefixes:

- **`<PREFIX>_BUILD_<TARGET>`** — extra targets, language bindings, tests, benchmarks, examples (all default `OFF`, so `add_subdirectory` / `FetchContent` builds only the pure-MIT core library).
- **`<PREFIX>_INSTALL`** — install & `find_package` export rules (default `${PROJECT_IS_TOP_LEVEL}`, so embedding never pollutes a parent project's `cmake --install`).
- **`<PREFIX>_<BINDING>_<OPT>`** — binding-scoped knobs (`SYMUSIC_PYTHON_STUB`).

### 3.1 Pure-MIT Core `symusic` CMake Options (`SYMUSIC_*`)

The core has six options in 0.7; `SYMUSIC_BUILD_C_API` is added in 0.8.

| Option | Type | Default | Purpose |
|---|---|---|---|
| `SYMUSIC_BUILD_PYTHON` | `BOOL` | `OFF` (`ON` via `pyproject.toml`) | Build `symusic._core` nanobind extension (`bindings/python/`, consumes `pyvec v0.2`) |
| `SYMUSIC_BUILD_C_API` | `BOOL` | `OFF` *(0.8+)* | Build pure-MIT `libsymusic_c` C99 MIDI/WAV engine library (`bindings/c/`) |
| `SYMUSIC_BUILD_TESTS` | `BOOL` | `OFF` | Build C++20 Catch2 test suite (`tests/cpp/`) |
| `SYMUSIC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build C++20 microbenchmarks (`bench/`) |
| `SYMUSIC_BUILD_EXAMPLES` | `BOOL` | `OFF` | Build C++20 examples (`examples/cpp/`) |
| `SYMUSIC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` (`OFF` in `pyproject.toml`) | Generate `install()` rules & `symusicConfig.cmake` (`symusic::symusic`) |
| `SYMUSIC_PYTHON_STUB` | `FILEPATH` | `""` | Pre-generated `_core.pyi` from native build of the same revision (required for cross-compiling Python wheels) |

*(Companion packages under `packages/` own their own scoped `CMakeLists.txt` options—for example `SYMUSIC_FLUIDSYNTH_USE_SYSTEM` inside `packages/symusic-fluidsynth/`, which links a system FluidSynth instead of the vendored static build—never polluting root `symusic`.)*

### 3.2 `minimidi` (`MINIMIDI_*`) & `pyvec` (`PYVEC_*`) CMake Options

| Repo | Option | Type | Default | Purpose |
|---|---|---|---|---|
| `minimidi` | `MINIMIDI_BUILD_TESTS` | `BOOL` | `OFF` | Build unit & malformed-SMF corpus test suite |
| `minimidi` | `MINIMIDI_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build streaming (`MidiFileReader`) vs materialized (`MidiFile`) throughput benchmarks |
| `minimidi` | `MINIMIDI_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | Install headers & `minimidiConfig.cmake` (`minimidi::minimidi`) |
| `pyvec` | `PYVEC_BUILD_TESTS` | `BOOL` | `OFF` | Build C++20 cycle, exception-safety & ASan/UBSan tests |
| `pyvec` | `PYVEC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build C++ benchmark harness |
| `pyvec` | `PYVEC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | Install `<pyvec/pyvec.hpp>` & `pyvecConfig.cmake` (`pyvec::pyvec`) |

### 3.3 Standard CMake Variables Honored & Retired 0.6 Flags

Never reinvent standard CMake controls or mutate global `CMAKE_CXX_FLAGS_*` inside `CMakeLists.txt`:

- **Static-only C++20 core & honored standard CMake variables:** `symusic::symusic` builds as a **static library** (`add_library(symusic STATIC ...)`, no Windows DLL export macros). Standard variables honored: `CMAKE_BUILD_TYPE`, `CMAKE_INTERPROCEDURAL_OPTIMIZATION` (applied to `symusic` core only, explicitly disabled on nanobind `_core` so binding compiles stay fast, and **never** leaked onto `INTERFACE`), `CMAKE_INSTALL_PREFIX`, `FETCHCONTENT_FULLY_DISCONNECTED` (forbids network fetch in offline/distro builds).
- **Retired 0.6 / draft flags → 0.7 replacements:**
  - `SYMUSIC_WARN_ON_LEAKS` → **deleted in 0.7** together with the binding's `nb::set_leak_warnings(false)` call, so nanobind's default shutdown leak report stays on (the false reports are fixed upstream)
  - `SYMUSIC_ENABLE_LTO` → standard **`CMAKE_INTERPROCEDURAL_OPTIMIZATION`** + `release` preset
  - `SYMUSIC_FAST_BUILD` → **`CMakePresets.json` `dev` preset** (`RelWithDebInfo`, IPO `OFF`)
  - `SYMUSIC_SANITIZE` → **`CMakePresets.json` `asan-ubsan` preset**
  - `SYMUSIC_ENABLE_COVERAGE` → **`CMakePresets.json` `coverage` preset**
  - `SYMUSIC_TIME_BUILD_RULES` → standard **`-DCMAKE_CXX_COMPILER_LAUNCHER="cmake;-E;time" -DCMAKE_CXX_LINKER_LAUNCHER="cmake;-E;time"`** (Makefile and Ninja generators)
  - Draft `SYMUSIC_ENABLE_SYNTH` / `SYMUSIC_BUILD_FLUIDSYNTH` / `SYMUSIC_WITH_ABC` → **eliminated from core `symusic`** (FluidSynth & ABC live in `packages/{symusic-fluidsynth,symusic-abc}/`)
  - Pre-0.6.1 aliases (`BUILD_SYMUSIC_*`, `ENABLE_LTO`, `ENABLE_COVERAGE`, `MEM_LEAK_WARNING`) → **deleted in 0.7**

**Standard `CMakePresets.json` presets (`symusic`; `minimidi` & `pyvec` ship `dev`, `asan-ubsan`, `release`):**

| Preset | Configuration |
|---|---|
| `dev` | `RelWithDebInfo`, `SYMUSIC_BUILD_TESTS=ON`, `CMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON` |
| `debug` | `Debug`, `SYMUSIC_BUILD_TESTS=ON`, `SYMUSIC_BUILD_EXAMPLES=ON`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON` |
| `asan-ubsan` | `Debug`, `SYMUSIC_BUILD_TESTS=ON`, `-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer` |
| `coverage` | `Debug`, `SYMUSIC_BUILD_TESTS=ON`, `--coverage` |
| `release` | `Release`, `CMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` |
| `wasm` | Emscripten toolchain (the core uses no `Threads` or `dlopen`) |

**Root `pyproject.toml` wheel configuration (`scikit-build-core` — pure MIT, ~1–2 MB default wheel):**

```toml
[project]
dependencies = ["numpy", "platformdirs", "click"]  # MIT/BSD; no rich, no pySmartDL; click imported lazily in _cli only

[project.scripts]
symusic = "symusic._cli:main"  # 0.7 AI-Native skill CLI (`symusic skill ...`, `version`); 0.8+ adds MIDI/render commands

[project.optional-dependencies]
# Bounded pre-1.0 ranges on companion packages prevent a pinned symusic==0.7 from resolving
# a future breaking 0.8 companion while packages/* remain outside core 0.7 stability.
fluidsynth  = ["symusic-fluidsynth>=0.1,<0.2"]  # LGPL-2.1-or-later (packages/symusic-fluidsynth/)
abc         = ["symusic-abc>=0.1,<0.2"]         # GPL-2.0-or-later  (packages/symusic-abc/)
# Explicit opt-in convenience bundle (mixed licenses: MIT core + LGPL FluidSynth + GPL ABC; primarily for CLI/workstation users)
all         = ["symusic-fluidsynth>=0.1,<0.2", "symusic-abc>=0.1,<0.2"]

[tool.scikit-build.sdist]
exclude = ["packages/**", "3rdparty/abcmidi/**"]

[tool.scikit-build.cmake.define]
SYMUSIC_BUILD_PYTHON = "ON"
SYMUSIC_INSTALL      = "OFF"
```

### 3.4 4-Tier `PRIVATE` Dependency Resolution Pipeline (`fmt` & `minimidi`)

```text
1. Existing TARGET (reuse host fmt::fmt-header-only / minimidi::minimidi at build time)
   └─▶ 2. find_package() (system / vcpkg / Conan)
       └─▶ 3. 3rdparty/ (offline git submodule)
           └─▶ 4. FetchContent (online core-only fallback; disabled when FETCHCONTENT_FULLY_DISCONNECTED=ON)
```

Because `minimidi` is header-only and `{fmt}` is compiled privately in `FMT_HEADER_ONLY` mode (`fmt::fmt-header-only`, `PRIVATE`, `$<BUILD_INTERFACE:...>`) inside the single `src/repr.cpp` translation unit, installed static `symusic::symusic` (`libsymusic.a` / `symusic.lib`) is self-contained and exports zero third-party include directories or `find_dependency()` calls—eliminating both ODR clashes with host libraries (`libtorch`, `spdlog`) and static-library `undefined reference to fmt::...::vformat` link errors. (If a distro packager explicitly overrides `{fmt}` to link a compiled `libfmt.a` into a static `libsymusic.a`, `symusicConfig.cmake` must emit `find_dependency(fmt)` for that configuration.) At the CMake 3.21 floor this pipeline is written explicitly (`if(TARGET)`, `find_package`, `add_subdirectory`, `FetchContent`), because `FetchContent_Declare(... FIND_PACKAGE_ARGS)` requires CMake 3.24.

- **Prerequisite for zero-vendor public headers:** Move MIDI wire parsing (`midi_impl.h`), string formatting (`repr.h` / `<fmt/...>`), and out-of-line `*_impl.h` member definitions into `src/` **before** marking `minimidi` and `fmt` `PRIVATE` and deleting `include/symusic/vendor/`.
- **4 mandatory CI consumer tests (GCC, Clang, and MSVC):** `consumer_submodule`, `consumer_fetchcontent`, `consumer_find_package` (clean prefix with no system `fmt`, calling `score.to_string()` so `{fmt}` linkage is actually exercised), and `consumer_host_fmt`.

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
# Host may already define fmt::fmt-header-only — symusic reuses existing TARGETs first
add_subdirectory(3rdparty/symusic)
target_link_libraries(my_app PRIVATE symusic::symusic)
```

## 4. Two C99 Headers: Interchange Data (`c_score_abi.h`, Frozen `v1` in 0.7) vs Engine Library (`symusic_c.h`, 0.8+)

The two C99 headers split **data layout** from **engine calls**, with one single C99 `Score` representation (`SymusicCScore`) across both—no redundant opaque `symusic_score_t*` handle or bridge conversion:

> [!IMPORTANT]
> **Permanently frozen as ABI `v1` in 0.7 (`SYMUSIC_C_ABI_VERSION == 1`):** `c_score_abi.h` freezes this copying linear snapshot layout permanently as **`v1`** in 0.7 so companion packages (`packages/symusic-fluidsynth`) and native extensions (`symusic-musicxml`, or external renderers) share an unbroken binary contract across 0.7.x and 1.x with zero C++ ABI coupling and zero `PyVec` CoW / `const void*` complexity. (`symusic-abc` exchanges MIDI bytes directly via `from_midi`/`to_midi` and does not need the C ABI.) The `v1` struct layout never changes. `flags` must be `0` and `struct_size` must equal `sizeof(SymusicCScore)`, so `v1` has no compatible extension point: a new field or flag is a new layout. `__symusic_c_score__()` called without arguments always returns `v1`; an incompatible layout would ship under a new capsule name with its own request.

| Header | Ships | Links `libsymusic`? | Role & Consumer |
|---|---|---|---|
| `include/symusic/c_score_abi.h` | **0.7** (**frozen `v1`**) | **No** (copy-paste or `symusic.get_include()`) | **Simple copying AoS snapshot + stateless domain helpers:** defines `SymusicCScore` with real typed pointers (`const SymusicCNote*` 12 B, `const SymusicCControl*`/`PitchBend`/`Tempo`/`TimeSignature`/`KeySignature` 8 B, Arrow-style `SymusicCTexts` for variable-length UTF-8) allocated inside one self-contained arena freed by `release(self)`, plus `static inline` domain helpers (`qpm_to_mspq`, `mspq_to_qpm`, `key_tonic`, field predicates). Because every export copies into genuine C99 structs, there is zero strict-aliasing UB, zero `const void*` + `memcpy` accessor ceremony, and zero `PyVec` CoW pinning |
| `bindings/c/include/symusic_c.h` | **0.8+** | **Yes** (`libsymusic_c`) | **Pure-MIT C99 engine functions:** `#include`s `<symusic/c_score_abi.h>` and takes/returns `SymusicCScore` directly for MIDI codecs and WAV encoding (zero opaque handles; serves Go `cgo`, Rust, and C callers). Optional synth packages (e.g., `packages/symusic-fluidsynth/`) ship their own C99 headers taking `const SymusicCScore*` directly |

**Why a simple copying AoS snapshot (instead of zero-copy borrowing):** One linear copy into a contiguous arena costs little next to audio rendering, and that cost is accepted. Always copying into real C99 `SymusicCNote*` arrays eliminates 5 stacked soundness mechanisms at once (no `const void*` byte views, no 7 `memcpy` element accessors, no `PyVec::FlatPin` atomic CoW fences, no `CScoreView` / `borrow_c_score` dangling hazards, and complete immunity to subsequent edits or `del score` in Python/C++). `Track::name`, `lyrics`, `markers`, and `SymusicCTrack[]` live in the same arena freed by one `release(self)` call. NumPy columnar workflows keep `to_numpy()` / `from_numpy()`.

| Host / Extension | Data Carrier for `SymusicCScore` | Helper & Algorithm Reuse |
|---|---|---|
| **C++** (0.7) | `to_c_score(const Score<T>&)` (`OwnedCScore`) / `score_from_c_score(const SymusicCScore& \| OwnedCScore&&)` (`include/symusic/c_score.h`) | `find_package(symusic)` accesses the full static C++20 core directly |
| **Python** (0.7) | `PyCapsule("symusic_c_score")` (`__symusic_c_score__()` / `Score.from_c_score(obj)` accepting protocol objects or raw capsules) | `import symusic` runs `to()`, `clip()`, `pedals()`, `pianoroll()` natively |
| **Go** (0.8+) | `cgo` passing `*C.SymusicCScore` (borrowed state: `release == NULL && private_data == NULL`) synchronously to `libsymusic_c`, with `runtime.Pinner` pinning every Go buffer the struct reaches (track array, event slices, text bytes and offsets) | `import symusic` uses native Go methods; heavy codecs/synth call `libsymusic_c` |
| **JavaScript** (0.8+, Node.js, Bun and browsers) | Public TS `Score` and typed event columns | One npm package supplies the TS methods and Wasm codecs on all three hosts |
| **Rust** (0.8+) | `#[repr(C)]` mirror crate built for the consumer's target | Native callers link `libsymusic_c` in 0.8+ |

#### Lifetime & Validation Contract

| Surface | Guarantee |
|---|---|
| **Borrowed vs owned states, `symusic_c_score_move` & `PyCapsule` shell/arena split** | A valid `SymusicCScore` is in exactly one of two ownership states: **(1) owned snapshot (`release != NULL`)** — every exported snapshot owns a complete, immutable linear copy in `private_data` (editing or deleting the source `Score` never affects it); `release(self)` frees **only** `private_data` (never `free(self)`), then zero-initializes `*self` as `symusic_c_score_move` does, so a released snapshot fails validation (`struct_size == 0`) instead of passing as a borrowed view; it never depends on `&self` (zero `PyObject*`, zero GIL); **(2) synchronous borrowed view (`release == NULL && private_data == NULL`)** — e.g., a stack-allocated C or Go `cgo` struct passed to `const SymusicCScore*`, which the callee never retains or releases. The half-populated state `release == NULL && private_data != NULL` is invalid and rejected by validation. Ownership transfers in C use `symusic_c_score_move(&dst, &src)`, which copies `*src` and assigns a zero-initialized `SymusicCScore` (`{0}` in C99 / `{}` in C++20 — never `memset` over function pointers). In Python `PyCapsule("symusic_c_score")` hand-off, the producer heap-allocates the `SymusicCScore` shell stored in the capsule: **the capsule destructor** always frees the `SymusicCScore` shell itself (after calling `ptr->release(ptr)` if `ptr->release != NULL`), while consumers validate capsule name (`"symusic_c_score"`), `struct_size == sizeof(SymusicCScore)`, `abi_version == SYMUSIC_C_ABI_VERSION`, and `release != NULL` (a capsule always carries an owned snapshot) **before** taking ownership (`symusic_c_score_move(&local, ptr)` + rename `"used_symusic_c_score"`), taking only `private_data` + `release` and **never** calling `free(ptr)`. Header failures leave the capsule unconsumed for the producer's destructor; post-takeover errors release `private_data` once via RAII; double-consume raises `ValueError`. |
| **C++ `OwnedCScore`** | `to_c_score(const Score<T>&)` returns move-only RAII `OwnedCScore` (`from_raw(SymusicCScore&&)`, `explicit operator bool()`, `get() const &` with `get() const && = delete` blocking `to_c_score(s).get()`, and `release_ownership() &&` for C/`PyCapsule`). No `CScoreView` or borrowing pointers into live `std::vector`s. |
| **Defensive validation, alignment, UTF-8, overflow checks & `release()` ownership** | Validation checks `struct_size == sizeof(SymusicCScore)`, `abi_version == SYMUSIC_C_ABI_VERSION`, `flags == 0`, `tpq >= 1`, `ttype <= 2`, ownership-state invariant (`!(release == NULL && private_data != NULL)`), non-`NULL` pointers whenever `count > 0` (including `track.name != NULL` when `name_len > 0`), **natural alignment (`(uintptr_t)p % alignof(T) == 0`) on every non-empty typed array pointer** (`tracks`, `tempos`, `time_signatures`, `key_signatures`, `notes`, `controls`, `pitch_bends`, `time_bits`, `utf8_offsets`), **valid UTF-8 on `track.name` (when `name_len > 0`) as well as all `lyrics`/`markers`**, `track.is_drum <= 1`, `key_sig.minor <= 1`, **overflow-checked `count * sizeof(T)` (`symusic_c_mul_overflow`) and `text.count < SIZE_MAX` / `(text.count + 1) * sizeof(size_t)`**, and **when `text.count > 0`**: `utf8_offsets != NULL`, `utf8_offsets[0] == 0`, monotonic offsets, non-`NULL` `utf8_data` whenever `utf8_offsets[count] > 0`, valid UTF-8, and all field ranges, copying into fresh `std::vector` / `Flat PyVec`. **Unit matching:** C++ `score_from_c_score<T>` requires `c.ttype == T` (throws `std::invalid_argument` on mismatch). **`release()` rule:** borrowing `score_from_c_score(const SymusicCScore&)` **NEVER** invokes `release()`; consuming `score_from_c_score(OwnedCScore&&)` and Python `Score.from_c_score(obj)` (after header take-over) invoke `release()` **exactly once** via RAII, even on validation failure. |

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

**Deferred to 0.8+ (`bindings/c/include/symusic_c.h`):** The pure-MIT C99 engine library (`bindings/c/`) directly `#include`s `<symusic/c_score_abi.h>` and accepts/returns `SymusicCScore` directly alongside its first C-FFI consumer (`bindings/go` `cgo` in 0.8+) for MIDI codecs and WAV encoding, while optional synth backends (`packages/symusic-fluidsynth/`) expose their own C99 libraries taking `const SymusicCScore*` directly. The [npm binding](./js-cli.md#packages-and-loading) uses the Wasm build of the C++ MIDI codec and keeps scores, tracks and events in TypeScript. In Go (`bindings/go`), `Score`, `Track`, and events are **native Go structs and slices** (so `score.Tracks[1].Notes[2].Pitch += 1` works natively with zero per-field `cgo` overhead and no `Score.Close()`), while `cgo` over `bindings/c/` handles MIDI I/O (`minimidi`) and optional synth packages handle FluidSynth (`defer synth.Close()`). The C99 ABI rules are fixed now so core changes stay compatible with it:

| Rule | Contract |
|---|---|
| Opaque handles | Core `libsymusic_c` needs **zero** opaque handles (`Score` always crosses directly as `SymusicCScore`); companion synth C99 libraries expose one opaque backend handle (`symusic_fluidsynth_t*`) taking `const SymusicCScore*`, and zero C++ structs or STL types appear in C headers |
| Explicit ABI scalars | Integer fields and statuses use `<stdint.h>` fixed-width types (`int32_t`, `uint8_t`, ...), floating-point times and samples use IEEE-754 `float`/`double`, and host buffer lengths use `size_t`. No C `enum` appears in a signature or struct, because its size depends on the compiler |
| Buffers and strings | Explicit `(uint8_t** out_data, size_t* out_len)` outputs and read-only `(const uint8_t*, size_t)` inputs; an empty input may pass `NULL` with length 0. Strings and paths are UTF-8 with an explicit length: an embedded NUL is rejected rather than truncating, and Windows paths are converted from UTF-8 |
| Paired deallocation | Every allocated handle or byte buffer pairs with `symusic_*_free(...)`, so allocator boundaries never cross. Freeing `NULL` does nothing; a double free is undefined |
| Status and error | Every call returns an `int32_t` status: one stable code per row of the [error contract](../development/conventions.md#errors) (`INVALID_ARGUMENT`, `PARSE_ERROR`, `OVERFLOW`, `OUT_OF_RANGE`, `IO_ERROR`, `RUNTIME_ERROR`, `BAD_ALLOC`), plus `UNKNOWN_ERROR`. Detail goes into an optional caller-allocated, zero-initialized `symusic_error_t*` (`NULL` allowed; holds `code`, `int32_t sys_errno`, `const char* message`, `size_t message_len`, `uint8_t has_byte_offset`, and `size_t byte_offset`) released with `symusic_error_clear(&err)` before reuse. There is no thread-local last error, because consecutive `cgo` calls may move across OS threads. When allocation fails, the status alone reports it and `message` stays `NULL` |
| Failure outputs | On failure every out pointer is set to `NULL`, every out length to 0, and any `SymusicCScore* out_score` is zero-initialized via struct assignment (`SymusicCScore empty = {0}; *out_score = empty;`) |
| Options | Every options struct starts with its own `size`, so a newer library reads an older caller's struct and uses defaults for the fields it lacks |
| Copying AoS `SymusicCScore` snapshots | `libsymusic_c` takes `const SymusicCScore*` synchronous borrows (never retaining pointers past return) and returns self-contained arena-owned `SymusicCScore` snapshots with real typed pointers (`const SymusicCNote*`, etc.) and `release()`; callers release returned scores via `release()` or `symusic_c_score_move` |
| Exception boundary | Every `extern "C"` entry is exported via `SYMUSIC_C_API` and wraps its body in `try { ... } catch (...)` — zero C++ exceptions unwind across C |
| Versions | `symusic_c_api_version()` reports the `libsymusic_c` engine ABI version (`SYMUSIC_C_ENGINE_ABI_VERSION`, distinct from `SYMUSIC_C_ABI_VERSION` in `c_score_abi.h`); neither is the package version |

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
