# Engineering Meta-Standards, Repo Layouts, CMake & C99 ABI

One unified engineering contract across **`symusic`**, **`minimidi`**, and **`pyvec`**: naming, architecture, file and directory structure, comments and documentation, commits and pull requests, standardized CMake options and presets, automated CLI/CI enforcement, and the two-header C99 ABI.

## 1. Unified Engineering Meta-Standards & CLI / CI Enforcement

Every rule below applies uniformly to `symusic`, `minimidi`, and `pyvec`. Anything that can be checked mechanically is enforced by **one shared checker CLI (`tools/check.py`)**, wired into both local git hooks (`prek.toml`) and GitHub Actions CI so local checks and CI gates never diverge.

### 1.1 Naming Meta-Standard (C++20, C99 ABI, Files & Bindings)

| Entity | Rule (`symusic` · `minimidi` · `pyvec`) | Examples & Bans |
|---|---|---|
| C++ types, concepts, enums, enumerators | `PascalCase` | `TimeSignature`, `TimeEvent`, `ClipMode::Cut`, `PyVec`, `MidiFile`; ban lowercase type names (replaces legacy `pycontainer::pyvec`) |
| C++ functions, variables, public struct fields | `snake_case` | `shift_time`, `min_duration`, `note_count`; ban `get_` prefix, ban `*_inplace`, ban arbitrary abbreviations (`dur`, `vel`, `num`) except established MIDI units (`tpq`, `qpm`, `mspq`) & `ttype` |
| Private `class` data members | `snake_case_` (trailing underscore) | `tpq_`, `ext_owners_`; never leading `_` + uppercase (`_Ty`) or double underscore (`__COUNT`, reserved by C++) |
| Constants (`constexpr` / `static const`) | `kPascalCase` | `kDefaultTpq`, `kPageCap`, `kSortDoc` |
| Template parameters | `PascalCase`; `T` unit, `E` event, `S` storage | `template<TType T>`, `template<TimeEvent E>`, `template<TType T, StoragePolicy S>` |
| Boolean predicates | `is_*` on domain types (`is_empty`, `is_silent`, `is_sorted`) | STL sequence containers (`std::vector`, `pyvec::PyVec`) keep `.empty()`; bindings use host idiom (`isEmpty()` JS, `IsEmpty()` Go) |
| Mutators vs producers & I/O verbs | Plain verb `void` mutates; `const` returning produces; `from_*`/`to_*` memory codecs vs `read_*`/`write_*` file/stream I/O | `score.shift_time(dt)` (`void`), `score.clip(...)` (`const`), `Score::from_midi` / `Score::read_midi`; never `inplace=` flags or fluent `self` chaining |
| Preprocessor macros | `<REPO>_UPPER_CASE` (`SYMUSIC_*`, `MINIMIDI_*`, `PYVEC_*`) | Compiler/platform conditionals only (`SYMUSIC_COLD`); codegen macros (`REPEAT_ON`, X-macros) are banned |
| Namespaces | Root `<repo>` + `<repo>::detail`; optional sub-modules `<repo>::<ext>` | `symusic`, `symusic::detail`, `symusic::py`, `minimidi`, `pyvec`; ban `using namespace` in headers and `namespace std` injection |
| Files & headers | `snake_case.h`/`.cpp` (`symusic`); `snake_case.hpp` (standalone `minimidi`, `pyvec`) | `<lib>/<lib>.hpp` entry + `<lib>/detail/`; `*_impl.h` templates stay in repo-private `src/`; one concept per header |
| C99 ABI (`c_score_abi.h` / `symusic_c.h`) | `SymusicC*` data structs; `symusic_*` functions & `symusic_*_t` types; `SYMUSIC_*` `#define`s | Zero C `enum` in ABI signatures/structs; explicit `<stdint.h>` widths & `(ptr, len)` strings |
| Bindings & tests | PEP 8 `snake_case` (Python), `lowerCamelCase` (JS/TS), `PascalCase` exported (Go), `snake_case` (Rust); tests `test_<subject>_<case>` | Single spelling per concept across every binding; regression files in `tests/testcases/` named after issue/bug |

### 1.2 Architecture & API Design Meta-Standard

- **Unidirectional dependency DAG:** `bindings/*` → `symusic::symusic` (`ValueStorage`, C++20, **100% pure MIT**: zero GPL, zero LGPL, zero `dlopen`, zero `Threads`) → `PRIVATE` implementation deps (`minimidi`, `{fmt}`). `pyvec` is isolated inside `bindings/python/`. Companion backends live in separately packaged **`packages/`** subfolders (`packages/symusic-fluidsynth/` LGPL, `packages/prestosynth/` MIT, `packages/symusic-abc/` GPL), each consuming `c_score_abi.h` (`SymusicCScore`) or MIDI bytes with independent versioning outside core `symusic`'s 0.7 stability promise.
- **One authority per piece of knowledge:** Event field descriptors, field ranges, closed-set enums, error mappings, and cross-binding rules (`conformance/semantics.md`) each live in one place.
- **Validate at the boundary, trust the type inside:** Constructors, setters, parsers, `from_numpy`, and mutators validate every value before writing. Direct assignment to a public C++ struct field is unchecked, never compromises memory safety, and encoders validate every field they write.
- **Strict CQS & strong exception guarantee:** Mutators return `void` (Python `None`) and validate/compute before committing so failures leave objects unchanged. Producers are `[[nodiscard]] const` returning fresh objects. Container protocols (`MutableSequence.pop`, `__iadd__`, `std::vector::erase`) keep host standard-library return values.
- **Values own, views borrow:** Default to value semantics (`std::vector`, rule of zero, `explicit` 1-arg ctors, zero `new`/`delete`/`malloc`). `std::span` / `std::string_view` appear only as parameters or locals, never escaping or stored as members; `std::shared_ptr` appears only in `bindings/python/` (`pyvec::PyVec`).
- **Options structs, never boolean flag chains:** Two or more optional settings (or an extensible set) take one namespace-scope aggregate `const *Options& opts = {}` with defaults for every field (append new fields at the end for designated initializers). A single closed choice takes an `enum class` (`SortOrder`), never `bool`.
- **Fixed error taxonomy:** Only `std::invalid_argument`, `ParseError`, `std::overflow_error`, `std::out_of_range` (indexes only), `std::filesystem::filesystem_error`, `CancelledError`, `std::runtime_error`, and implicit `std::bad_alloc` (ban `std::range_error`, `std::length_error`, `std::ios_base::failure`, bare `std::exception`; zero exceptions across `extern "C"`).
- **Safety, concurrency & integer aliases:** `noexcept` only where throwing is impossible (moves, `swap`, dtors); named casts only; zero union/`reinterpret_cast` type punning; `std::in_range` / checked narrowing; zero mutable globals (`I.2`/`I.22`), zero RTTI/`dynamic_cast`, zero virtual inheritance, zero `<iostream>` in core headers, no C++20 modules. Standalone `minimidi` and `pyvec` use `std::uint*_t`/`std::int*_t`; `symusic` keeps `u8..f64` inside `namespace symusic` and drops `using size_t` pollution.

### 1.3 File & Header Structure Meta-Standard

- **Stdlib-only public C++ headers:** Every file under `include/symusic/` uses C++20 standard-library headers only (`<iosfwd>` in headers, `<ostream>` in `.cpp`, zero `<fmt/...>`, `<minimidi/...>`, `<pyvec/...>`, `<zpp_bits...>`, or `vendor/`). Heavy fixed-unit/storage-generic `*_impl.h` templates (`BasicScore`, `BasicTrack`, MIDI I/O, `{fmt}` repr) live in repo-private `src/` with explicit per-unit instantiations, while thin stdlib-only templates whose return type or callable depends on caller types (`EventColumns::column<I>()`, `EventColumns::for_each`, `events_from_columns`, `shift_time`) remain inline in the installed headers.
- **Include guards & include ordering:** C++ headers use `#pragma once` only (no `#ifndef`); ISO C99 headers (`c_score_abi.h`, `symusic_c.h`) use strict `#ifndef SYMUSIC_*_H` guards. Strict IWYU in 4 blank-line-separated alphabetical groups: (1) own header, (2) C/C++ standard library `<...>`, (3) third-party `<...>`, (4) project `"..."`.
- **Workspace & dependency hygiene:** Submodules live under `3rdparty/` pinned to release tags (never edited in place or tracking branch heads); optional GPL/LGPL build recipes live under `extras/`; build directories stay outside the source tree (only `build/` for `clice lint`).

### 1.4 Comments & Documentation Meta-Standard

- **Language:** All code, comments, logs, and canonical repository documentation are in English.
- **Code comments:** Write the interface comment before implementing a public type or function (state what it hides, caller contract, units, and failure modes). Inline comments explain **invariants, units, ownership, alignment/aliasing, and non-obvious trade-offs**—never restate signatures, narrate edit history, or retain commented-out dead code. Every `TODO` must cite a `ROADMAP.md` item.
- **Python docstrings:** Single source at the binding site (`kNameDoc` in `bindings/python/`), propagated into generated `_core.pyi` (never hand-edit generated stubs).
- **Single-owner documentation (`tessera-order` rule):** Each architectural fact lives in **one** owning document (§5). Update the owning document and delete obsolete text; never accumulate dated reports or decision-record graveyards.
- **User guides & skills (`skills/symusic/`):** Plain CommonMark + GitHub tables only (zero Sphinx/MyST directives, roles, or `(label)=` targets so agents, GitHub, and Read the Docs share one file). Document what callers cannot infer (semantics, units, defaults, copy vs mutate, pitfalls); every code snippet runs in CI; omit unmeasured performance claims and prose restating adjacent code; new Markdown paragraphs occupy one line.

### 1.5 Commit Title, Commit Message & Pull Request Meta-Standard

- **Title format (Commits & PRs, identical across all 3 repos):** [Conventional Commits v1.0.0](https://www.conventionalcommits.org/en/v1.0.0/) — `<type>(<scope>): <summary>` (or `<type>: <summary>` when repo-wide): **imperative, lowercase, no trailing period, at most 64 characters**. Append `!` before `:` for breaking changes (`feat(core)!: drop pyvec from public headers`).
- **Allowed types:** `feat` (new public API/capability), `fix` (bug fix), `perf` (measured speedup), `refactor` (structure without behavior change), `docs` (docs/docstrings/comments), `test` (tests only), `ci` (workflows/CI scripts), `build` (CMake/packaging/deps), `style` (formatting only), `chore` (other maintenance), `revert`.
- **Allowed scopes per repo:**
  - `symusic`: `core`, `io`, `synth`, `pianoroll`, `abi`, `python`, `js`, `go`, `c`, `cli`, `typing`, `cmake`, `docs`, `deps`, `ci`
  - `minimidi`: `stream`, `dom`, `writer`, `wire`, `cmake`, `bench`, `docs`, `ci`
  - `pyvec`: `flat`, `paged`, `cow`, `pool`, `rust`, `cmake`, `bench`, `docs`, `ci`
- **Commit body (when non-trivial):** Blank line after title, wrapped at 72 chars; explain **why** (problem, invariant, rejected alternative), not a line-by-line diff recap; include `Fixes #...` / `Refs #...` and `BREAKING CHANGE: <migration>` footer when applicable.
- **Pull request discipline:** One clear goal per PR—keep behavior changes (`feat`/`fix`), structural refactors (`refactor`), and performance optimizations (`perf`) in **separate commits and PRs**. The PR title becomes the squash-merge commit and feeds auto-generated release notes. Every PR body states: (1) user-visible summary & motivation, (2) exact verification commands run & what is left to CI, (3) `benchmarks/ab.py` A/B table when touching `src/`/`include/` hot paths, and (4) AI-tool disclosure if AI-assisted.

### 1.6 Automated CLI & CI/CD Enforcement Matrix

Every mechanically checkable rule above runs through **one repo CLI (`uv run tools/check.py --all`)**, invoked identically by local git hooks (`prek.toml`) and GitHub Actions CI across `symusic`, `minimidi`, and `pyvec`:

| Rule Category | Local CLI / Hook (`tools/check.py` · `prek.toml`) | CI/CD Gate (GitHub Actions) |
|---|---|---|
| **Formatting** | `prek run` (`clice format` / `.clang-format`, `ruff format --check`, trailing whitespace/EOF) | Required check on all 3 repos (identical `.clang-format`) |
| **C++20 static lint & naming** | `clice lint` (`.clang-tidy`: `readability-identifier-naming`, `modernize-use-nodiscard`, `google-explicit-constructor`, `bugprone-exception-escape`, `bugprone-dangling-handle`, `cppcoreguidelines-owning-memory`, `avoid-non-const-global-variables`) | Required `lint` job using compiled `build/compile_commands.json` |
| **Public header hygiene & stdlib-only gate** | `tools/check.py --headers`: scans `include/` for banned includes (`<fmt/`, `<minimidi/`, `<pyvec/`, `<zpp_bits`, `<iostream>`), `using namespace`, `#ifndef` in C++ headers, `*_inplace`, reserved `_[A-Z]`/`__`, banned exceptions (`range_error`/`length_error`/`ios_base::failure`), and compiles every public header standalone (`-std=c++20 -pedantic-errors -Wall -Wextra -Werror`) | Required `header-audit` job on Linux/macOS/Windows |
| **C99 ABI & layout parity** | `tools/check.py --c-abi`: compiles `c_score_abi.h` (no `-lm`) & `symusic_c.h` with `gcc -std=c99 -pedantic-errors -Wall -Wextra -Werror` and runs C++20 `static_assert` checking `std::is_standard_layout_v`, `std::is_trivially_copyable_v`, `sizeof`, `alignof`, and `offsetof` parity | Required `c-abi` job + `cgo` `cgocheck=2` test (0.8+) |
| **CMake option grammar & consumer matrix** | `tools/check.py --cmake`: validates every `option()`/`CACHE` var matches `<PREFIX>_{BUILD,INSTALL,<BINDING>}_*` (or `<PREFIX>_WITH_*` in optional packages), bans deprecated 0.6 aliases and `INTERFACE` LTO leaks | Required `cmake-consumers` matrix: `consumer_submodule`, `consumer_fetchcontent`, `consumer_find_package` (clean prefix), `consumer_host_fmt`, WASM configure, and CMake `3.21` floor |
| **Sanitizers & Rust Miri** | `cmake --preset asan-ubsan && ctest --preset asan-ubsan`; `cargo +nightly miri test` (`pyvec/rust/`) | Required `sanitizers` (ASan + UBSan) on all 3 repos + `miri` on `pyvec` |
| **File naming, comments & repo hygiene** | `tools/check.py --repo`: enforces `snake_case` filenames, English-only prose in code/comments, zero `3rdparty/` in-place edits, zero stray build artifacts, and `TODO` roadmap references | Required `repo-hygiene` job on all 3 repos |
| **Python typing & stubs** | `ruff check`, `pytest tests/typecheck` (`mypy` on generated `_core.pyi`) | Required `python-typing` + cross-wheel stub AST diff check |
| **Docs & skill guides** | `tools/check.py --docs` + `pytest tests/test_docs_examples.py` (executes snippets, checks links, rejects Sphinx/MyST directives in `skills/symusic/`) + `sphinx-build -W` | Required `docs` job (`sphinx -W` + `linkcheck` + example execution) |
| **Commit title, message & PR title** | `prek` `commit-msg` hook (`tools/check.py --commit-msg`): enforces Conventional Commit regex, repo-specific scope allowlist, lowercase imperative, `<= 64` chars, no trailing period, 72-char body wrap warning | Required `pr-title` GitHub Action (validates PR title + warns on missing verification / hot-path A/B bench note) |
| **Cross-binding semantics** | `conformance/` fixture runner (C++, Python, and 0.8+ JS/Go/CLI) | Required `conformance` matrix across every active binding |

## 2. Repository Directory Layouts (`0.6 → 0.7`)

### `symusic` (`0.6 → 0.7` Reorganization)

```text
symusic/
  include/
    symusic.h                   # Public umbrella header (C++20 stdlib-only)
    symusic/                    # Public C++20 declarations (stdlib-only) + 0.7 C99 ABI
      mtype.h                   # u8..f64 aliases, concepts, ParseError/CancelledError, enums, *Options
      time_unit.h               # Tick / Quarter / Second time units
      event.h                   # TimeStamp<T> empty tag + 8 standard-layout events + shift_time
      track.h                   # Public single-param using Track<T = Tick> + derived pedals()
      score.h                   # Public single-param using Score<T = Tick> (read-only tpq(), MIDI I/O)
      ops.h                     # Free sort_tracks / sort_events / is_sorted
      conversion.h              # Free convert_time / convert_times
      soa.h                     # ColumnEvent + EventColumns<E> + events_from_columns
      pianoroll.h               # TrackPianoroll / ScorePianoroll (vec<u8>, O(1) take())
      audio.h                   # [NEW] Pure-MIT AudioBuffer, RenderOptions, to_wav/write_wav (replaces core synth.h)
      c_score_abi.h             # [NEW] 0.7 zero-dep C99 AoS interchange ABI + OwnedCScore/CScoreView
      detail/                   # Internal ABI/tag helpers required by public declarations only
  src/                          # Pure-MIT C++20 core sources + repo-private *_impl.h (0 GPL, 0 LGPL, 0 dlopen, 0 Threads)
    *_impl.h                    # [MOVED] Storage-generic BasicScore/BasicTrack/ops/soa templates
    io/                         # [MOVED] Private minimidi adapter (no public include/symusic/io/)
    repr.cpp                    # [MOVED] Private {fmt} formatting (no public include/symusic/repr.h)
  bindings/                     # [NEW] Multi-binding root (replaces top-level py_src/ & python/)
    python/                     # [MOVED] nanobind + pyvec v0.2 + SYMZ v3 pickle; PEP 562 lazy exports for packages/*
    js/                         # [0.8+] TypeScript model + Wasm MIDI I/O on Node.js, Bun and browsers
    c/                          # [0.8+] Pure-MIT C99 MIDI/WAV engine library (bindings/c/include/symusic_c.h)
    go/                         # [0.8+] Native Go structs + cgo over bindings/c/
  packages/                     # [NEW] Independently licensed/versioned companion packages (excluded from symusic sdist/CMake & 0.7 stability promise)
    symusic-fluidsynth/         # [NEW] LGPL-2.1-or-later FluidSynth 2.6+ backend (`pip install "symusic[fluidsynth]"`, C99 + Python via c_score_abi.h)
    prestosynth/                # [NEW] MIT fast notes-only PrestoSynth backend (`pip install "symusic[prestosynth]"`, via c_score_abi.h)
    symusic-abc/                # [NEW] GPL-2.0-or-later ABC backend (`pip install "symusic[abc]"`, per-call subprocess on Python; WASI .wasm on JS/Node)
  assets/soundfonts.json        # [NEW] Declarative SoundFont manifest (IDs, URLs, SHA-384, licenses; shared across synth backends)
  conformance/ & testdata/      # [NEW] Cross-binding semantic contracts & shared MIDI fixtures
  bench/ & tools/               # [MOVED/NEW] Repeatable benchmarks & tools/check.py governance CLI
  docs/ & skills/               # Single-owner docs (docs/README.md) & CommonMark agent skill
  CMakePresets.json & cmake/    # [NEW] Standard presets (dev/debug/asan-ubsan/coverage/release/wasm) + ConfigVersion
```

**Removed from `symusic` core/distributions in 0.7:** `pySmartDL` (replaced by stdlib `urllib.request` + SHA-384 + atomic temp-file rename with zero fast-refresh progress bars), `include/argparse.h`, `include/symusic/io/*`, `include/symusic/repr.h`, `include/symusic/synth.h`, `include/symusic/vendor/`, `src/io/zpp.cpp`, `src/synth.cpp`, `cmake/abcmidi/` & `py_src/utils/process_runner.cpp` & `python/symusic/_abc.py` (moved into separately packaged **`packages/{symusic-fluidsynth,prestosynth,symusic-abc}/`**, excluded from root `symusic` sdists, wheels, and CMake targets), `3rdparty/zpp_bits`, `3rdparty/MetaMacro.h`, `3rdparty/pdqsort`, dead `unordered_dense.h`, `MANIFEST.in`, redundant `setuptools`/`scikit-build` build deps, and stray `pre_commit.sh` / `build_docs_with_pagefind.sh`.

### `minimidi` (`v0.10`)

```text
minimidi/
  CMakeLists.txt & CMakePresets.json # CMake 3.21+, minimidi::minimidi target + dev/asan-ubsan/release presets
  cmake/                             # minimidiConfig.cmake + ConfigVersion.cmake
  include/minimidi/
    minimidi.hpp                     # Zero-dep C++20 single header: unified Event, MidiFileReader/Writer, 24B arena MidiFile + raw payload replay
  bindings/python/                   # Optional standalone Python binding (pip install minimidi, zero dep on symusic)
  tests/ & bench/                    # Malformed VLQ/SMPTE/SysEx corpus & streaming vs materialized benchmarks
  tools/check.py                     # Shared repo hygiene / header / commit checker CLI
  docs/ & AGENTS.md                  # Wire-format contract, unified C++20 rules, agent routing
```

### `pyvec` (`v0.2` — C++ / Rust Miri Dual Monorepo)

```text
pyvec/
  CMakeLists.txt & CMakePresets.json # Root CMake 3.21+ entry (pyvec::pyvec) + dev/asan-ubsan/release presets
  Cargo.toml                         # Root Rust workspace for Miri UB verification companion
  LICENSE                            # Dual-licensed MIT OR Apache-2.0
  spec/                              # Shared invariants (3-state monotonicity, TaggedPtr, FlatPin CoW, zero cycles)
  cpp/
    include/pyvec/pyvec.hpp          # Zero-dependency C++20 single header (PyVec<T>, FlatPin, make_pinned<T>)
    tests/                           # Self-reinsert, cross-list cycle, FlatPin CoW, is_flat, ASan/UBSan suite
  rust/
    pyvec/                           # Companion Rust crate with Miri CI verification
  bench/ & tools/                    # Shared Bun PR benchmark harness & tools/check.py governance CLI
```

## 3. Standardized CMake Options, Presets & Universal Consumption

All three core repositories (`symusic`, `minimidi`, `pyvec`) require **CMake 3.21+** (`PROJECT_IS_TOP_LEVEL`; companion `packages/symusic-fluidsynth/` explicitly checks **CMake 3.25+** when bundling FluidSynth), drop `LANGUAGES C` from core `project()`, export `VERSION` + `ConfigVersion.cmake`, and follow one strict 4-prefix option grammar:

- **`<PREFIX>_BUILD_<TARGET>`** — extra targets, language bindings, tests, benchmarks, examples (all default `OFF` so `add_subdirectory` / `FetchContent` builds ONLY the pure-MIT core library!).
- **`<PREFIX>_WITH_<FEATURE>`** — optional capability compiled at the library layer (reserved for companion packages; pure-MIT core `symusic` needs **zero** feature toggles because `dlopen`/`Threads`/FluidSynth/ABC live in `packages/*`!).
- **`<PREFIX>_INSTALL`** — install & `find_package` export rules (default `${PROJECT_IS_TOP_LEVEL}`, so embedding never pollutes a parent project's `cmake --install`).
- **`<PREFIX>_<BINDING>_<OPT>`** — binding-scoped knobs (`SYMUSIC_PYTHON_STUB`).

### 3.1 Pure-MIT Core `symusic` CMake Options (`SYMUSIC_*` — Only 7 Options!)

| Option | Type | Default | Purpose |
|---|---|---|---|
| `SYMUSIC_BUILD_PYTHON` | `BOOL` | `OFF` (`ON` via `pyproject.toml`) | Build `symusic._core` nanobind extension (`bindings/python/`, consumes `pyvec v0.2`) |
| `SYMUSIC_BUILD_C_API` | `BOOL` | `OFF` *(0.8+)* | Build pure-MIT `libsymusic_c` C99 MIDI/WAV engine library (`bindings/c/`) |
| `SYMUSIC_BUILD_TESTS` | `BOOL` | `OFF` | Build C++20 Catch2 test suite (`tests/cpp/`) |
| `SYMUSIC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build C++20 microbenchmarks (`bench/`) |
| `SYMUSIC_BUILD_EXAMPLES` | `BOOL` | `OFF` | Build C++20 examples (`examples/cpp/`) |
| `SYMUSIC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` (`OFF` in `pyproject.toml`) | Generate `install()` rules & `symusicConfig.cmake` (`symusic::symusic`) |
| `SYMUSIC_PYTHON_STUB` | `FILEPATH` | `""` | Pre-generated `_core.pyi` from native build of the same revision (required for cross-compiling Python wheels) |

*(Companion packages under `packages/` own their own scoped `CMakeLists.txt` options—for example `SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED` inside `packages/symusic-fluidsynth/` requiring CMake `3.25+`—never polluting root `symusic`.)*

### 3.2 `minimidi` (`MINIMIDI_*`) & `pyvec` (`PYVEC_*`) CMake Options

| Repo | Option | Type | Default | Purpose |
|---|---|---|---|---|
| `minimidi` | `MINIMIDI_BUILD_TESTS` | `BOOL` | `OFF` | Build unit & malformed-SMF corpus test suite |
| `minimidi` | `MINIMIDI_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build streaming (`MidiFileReader`) vs materialized (`MidiFile`) throughput benchmarks |
| `minimidi` | `MINIMIDI_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | Install headers & `minimidiConfig.cmake` (`minimidi::minimidi`) |
| `pyvec` | `PYVEC_BUILD_TESTS` | `BOOL` | `OFF` | Build C++20 cycle, `FlatPin` CoW & ASan/UBSan tests |
| `pyvec` | `PYVEC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | Build C++ benchmark harness |
| `pyvec` | `PYVEC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | Install `<pyvec/pyvec.hpp>` & `pyvecConfig.cmake` (`pyvec::pyvec`) |

### 3.3 Standard CMake Variables Honored & Retired 0.6 Flags

Never reinvent standard CMake controls or mutate global `CMAKE_CXX_FLAGS_*` inside `CMakeLists.txt`:

- **Honored standard CMake variables:** `CMAKE_BUILD_TYPE`, `BUILD_SHARED_LIBS`, `CMAKE_INTERPROCEDURAL_OPTIMIZATION` (applied to `symusic` core only, explicitly disabled on nanobind `_core` so binding compiles stay fast, and **never** leaked onto `INTERFACE`), `CMAKE_INSTALL_PREFIX`, `FETCHCONTENT_FULLY_DISCONNECTED` (forbids network fetch in offline/distro builds).
- **Retired 0.6 / draft flags → 0.7 replacements:**
  - `SYMUSIC_WARN_ON_LEAKS` → **deleted in 0.7** (resolved upstream in current nanobind; no knob needed)
  - `SYMUSIC_ENABLE_LTO` → standard **`CMAKE_INTERPROCEDURAL_OPTIMIZATION`** + `release` preset
  - `SYMUSIC_FAST_BUILD` → **`CMakePresets.json` `dev` preset** (`RelWithDebInfo`, IPO `OFF`)
  - `SYMUSIC_SANITIZE` → **`CMakePresets.json` `asan-ubsan` preset**
  - `SYMUSIC_ENABLE_COVERAGE` → **`CMakePresets.json` `coverage` preset**
  - `SYMUSIC_TIME_BUILD_RULES` → standard **`-DCMAKE_RULE_LAUNCH_COMPILE="cmake -E time"`**
  - Draft `SYMUSIC_ENABLE_SYNTH` / `SYMUSIC_BUILD_FLUIDSYNTH` / `SYMUSIC_WITH_ABC` → **eliminated from core `symusic`** (synth & ABC live in `packages/{symusic-fluidsynth,prestosynth,symusic-abc}/`)
  - Pre-0.6.1 aliases (`BUILD_SYMUSIC_*`, `ENABLE_LTO`, `ENABLE_COVERAGE`, `MEM_LEAK_WARNING`) → **deleted in 0.7**

**Standard `CMakePresets.json` presets (`symusic`; `minimidi` & `pyvec` ship `dev`, `asan-ubsan`, `release`):**

| Preset | Configuration |
|---|---|
| `dev` | `RelWithDebInfo`, `SYMUSIC_BUILD_TESTS=ON`, `CMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON` |
| `debug` | `Debug`, `SYMUSIC_BUILD_TESTS=ON`, `SYMUSIC_BUILD_EXAMPLES=ON`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON` |
| `asan-ubsan` | `Debug`, `SYMUSIC_BUILD_TESTS=ON`, `-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer` |
| `coverage` | `Debug`, `SYMUSIC_BUILD_TESTS=ON`, `--coverage` |
| `release` | `Release`, `CMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` |
| `wasm` | Emscripten toolchain (core already has zero `Threads`/`dlopen`!) |

**Root `pyproject.toml` wheel configuration (`scikit-build-core` — 100% pure MIT, ~1–2 MB default wheel):**

```toml
[project]
dependencies = ["numpy", "platformdirs", "click"]  # MIT/BSD; no rich, no pySmartDL; click imported lazily in _cli only

[project.scripts]
symusic = "symusic._cli:main"  # 0.7 AI-Native skill CLI (`symusic skill ...`, `version`); 0.8+ adds MIDI/render commands

[project.optional-dependencies]
fluidsynth  = ["symusic-fluidsynth>=0.7"]   # LGPL-2.1-or-later (packages/symusic-fluidsynth/)
prestosynth = ["prestosynth>=0.7"]          # MIT               (packages/prestosynth/)
abc         = ["symusic-abc>=0.7"]          # GPL-2.0-or-later  (packages/symusic-abc/)
all         = ["symusic-fluidsynth>=0.7", "prestosynth>=0.7", "symusic-abc>=0.7"]

[tool.scikit-build.sdist]
exclude = ["packages/**", "3rdparty/abcmidi/**", "3rdparty/prestosynth/**"]

[tool.scikit-build.cmake.define]
SYMUSIC_BUILD_PYTHON = "ON"
SYMUSIC_INSTALL      = "OFF"
```

### 3.4 4-Tier `PRIVATE` Dependency Resolution Pipeline (`fmt` & `minimidi`)

```text
1. Existing TARGET (reuse host fmt::fmt / minimidi::minimidi at build time)
   └─▶ 2. find_package() (system / vcpkg / Conan)
       └─▶ 3. 3rdparty/ (offline git submodule)
           └─▶ 4. FetchContent (online core-only fallback; disabled when FETCHCONTENT_FULLY_DISCONNECTED=ON)
```

Because `minimidi` is header-only and `{fmt}` is compiled privately in `FMT_HEADER_ONLY` mode (`fmt::fmt-header-only`, `PRIVATE`, `$<BUILD_INTERFACE:...>`) inside the single `src/repr.cpp` translation unit, installed `symusic::symusic` (both static `libsymusic.a` and shared `libsymusic.so`) is 100% self-contained and exports zero third-party include directories or `find_dependency()` calls—eliminating both ODR clashes with host libraries (`libtorch`, `spdlog`) and static-library `undefined reference to fmt::...::vformat` link errors. (If a distro packager explicitly overrides `{fmt}` to link a compiled `libfmt.a` into a static `libsymusic.a`, `symusicConfig.cmake` must emit `find_dependency(fmt)` for that configuration.) At the CMake 3.21 floor this pipeline is written explicitly (`if(TARGET)`, `find_package`, `add_subdirectory`, `FetchContent`), because `FetchContent_Declare(... FIND_PACKAGE_ARGS)` requires CMake 3.24.

- **Prerequisite for zero-vendor public headers:** Move MIDI wire parsing (`midi_impl.h`), string formatting (`repr.h` / `<fmt/...>`), and heavy storage-generic `*_impl.h` templates into `src/` **before** marking `minimidi` and `fmt` `PRIVATE` and deleting `include/symusic/vendor/`.
- **4 mandatory CI consumer tests:** `consumer_submodule`, `consumer_fetchcontent`, `consumer_find_package` (clean prefix with no system `fmt`, testing **both static and shared** builds and calling `score.to_string()` so `{fmt}` linkage is actually exercised), and `consumer_host_fmt`.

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
| `include/symusic/c_score_abi.h` | **0.7** | **No** (copy-paste or `symusic.get_include()`) | **Zero-copy packed byte-view AoS data format + stateless domain helpers:** defines `SymusicCScore` using byte-identical AoS value structs (`SymusicCNote` 12 B, `SymusicCControl`/`PitchBend`/`Tempo`/`TimeSignature`/`KeySignature` 8 B, Arrow-style `SymusicCTexts` for variable-length UTF-8), `const void*` numeric array byte views + `static inline` `memcpy` value accessors (`symusic_c_*_at`, avoiding C/C++ strict-aliasing and pointer-arithmetic UB), and ~20 lines of `static inline` domain helpers (`qpm_to_mspq`, `key_tonic`, field predicates) so out-of-tree extensions (MusicXML, GPU renderers, Rust crates) exchange `Score` with zero C++ ABI coupling and zero AoS↔SoA transpose |
| `bindings/c/include/symusic_c.h` | **0.8+** | **Yes** (`libsymusic_c`) | **Pure-MIT C99 engine functions:** `#include`s `<symusic/c_score_abi.h>` and takes/returns `SymusicCScore` directly for MIDI codecs and WAV encoding (zero opaque handles; serves Go `cgo`, Rust, and C callers, and may expose `const SymusicCApiV1*` via a Python `PyCapsule`). Optional synth packages (e.g., `packages/symusic-fluidsynth/`) ship their own C99 headers taking `const SymusicCScore*` directly |

**Why AoS (not SoA) in `c_score_abi.h` — and honest export cost per path:** Every native consumer and producer in the ecosystem stores numeric events as contiguous AoS (`std::vector<Note<T>>` in C++, `Flat` `PyVec` in Python, `[]Note` in Go, `Vec<Note>` in Rust, and `cudaMemcpy` batches on GPU). Using packed AoS byte views lets C++ `into_c_score` / `borrow_c_score`, Python `Flat` `PyVec` (via zero-allocation `FlatPin` Copy-on-Write pin released by `release()`), and Go `[]Note` → `libsymusic_c` achieve **O(1) zero-copy export for contiguous numeric event arrays** without transposing 4 separate arrays at every boundary. Export is **not** globally O(1) across the entire `Score` when non-flat or text data is present: `Paged`/`Mixed` `PyVec` numeric arrays copy linearly into contiguous backing buffers inside `private_data`, and `SymusicCTrack[]` descriptors, `Track::name`, and variable-length UTF-8 `lyrics`/`markers` (Arrow-style `(utf8_data, utf8_offsets)`) are packed into `private_data` so exported snapshots never borrow mutable `std::string`s. NumPy columnar workflows keep `to_numpy()` / `from_numpy()`.

Extensions reuse core logic across three layers without duplicating algorithms:

- **Layer 1 (0.7 — `c_score_abi.h`):** Pure C99 zero-copy AoS `SymusicCScore` v1 plus zero-link `static inline` domain formulas/validators; an extension such as a Rust MusicXML crate builds the same source against the ABI for its native or Wasm target. Its exported score borrows or owns buffers in that target's address space.
- **Layer 2 (0.7 C++ & Python; 0.8+ Go & JS/TS):** Extensions running inside a host language import `symusic` natively and call `Score`/`Track`/`Event` methods (`to`, `resample`, `clip`, `pedals`, `beats`, `pianoroll`) directly before or after crossing `SymusicCScore` (for example a GPU renderer calls `score.to(Second)` in the host before DMA-copying `notes` straight to GPU memory).
- **Layer 3 (0.8+ — `bindings/c/` `libsymusic_c`):** Language-agnostic C99 engine library operating directly on `SymusicCScore` for Go `cgo` / Rust / C callers, optionally surfaced via Python `PyCapsule("symusic._C_API")` so native plugins reuse heavy C++ ops without linking a second library.

| Host / Extension | Data Carrier for `SymusicCScore` | Helper & Algorithm Reuse |
|---|---|---|
| **C++** (0.7) | `into_c_score(Score&&)` (`OwnedCScore`) / `borrow_c_score(const Score&)` (`CScoreView`, rvalue `= delete`) / `score_from_c_score(const SymusicCScore& \| OwnedCScore&&)` | `find_package(symusic)` accesses the full C++20 core directly |
| **Python** (0.7) | `PyCapsule("symusic_c_score")` (`__symusic_c_score__(*, max_version=None)` zero-copy via `PyVec::FlatPin` CoW / `Score.from_c_score(obj)` accepting protocol objects or raw capsules) | `import symusic` runs `to()`, `clip()`, `pedals()`, `pianoroll()` natively (0.8+ adds optional `symusic._C_API` capsule) |
| **Go** (0.8+) | `cgo` passing `*C.SymusicCScore` directly over `runtime.Pinner`-pinned `[]Note` slices (zero-copy synchronous borrow) | `import symusic` uses native Go methods; heavy codecs/synth call `libsymusic_c` |
| **JavaScript** (0.8+, Node.js, Bun and browsers) | Public TS `Score` and typed event columns | One npm package supplies the TS methods and Wasm codecs on all three hosts |
| **Rust** (0.7 / 0.8+) | `#[repr(C)]` mirror crate `symusic-abi` built for the consumer's target | Native callers can link `libsymusic_c` in 0.8+. A Wasm build can consume a score in the same linear memory |
| **Inside Wasm** (0.8+) | Runtime-local `SymusicCScore*`, with offsets and `size_t` for that Wasm target | Borrow buffers in the same memory. Across independent instances transfer the data and rebuild descriptors in the destination ([Wasm interchange](./js-cli.md#score-interchange-with-wasm)) |

#### Anti-Dangling & Lifetime Safety Contract

| Surface | Structural Guarantee |
|---|---|
| **Arrow-style movable `SymusicCScore` & safe capsule take-over** | `release(self)` frees **only** backing buffers in `private_data` (never `free(self)`), sets `self->release = NULL` and `self->private_data = NULL`, and never depends on `&self`. In Python `PyCapsule` hand-off, consumers **must validate capsule name (`"symusic_c_score"`) and the leading prefix (`struct_size >= sizeof(SymusicCScore)` and `abi_version == 1`) before taking ownership** (`SymusicCScore local = *ptr; ptr->release = NULL;` + rename to `"used_symusic_c_score"`). If capsule name, `struct_size`, or `abi_version` fails, leave the capsule **unconsumed** so the producer's capsule destructor cleans it up; once ownership is taken, any subsequent validation error releases via RAII **exactly once** (while the capsule destructor frees only the outer shell). Double-consume raises `ValueError`. |
| **C++ compile-time escape prevention & borrow immutability** | `into_c_score(Score&&)` returns move-only RAII `OwnedCScore` (100% self-contained, `.release_ownership()` for C/`PyCapsule`). `borrow_c_score(const Score& s)` returns non-copyable, non-movable `CScoreView` with **`borrow_c_score(const Score&&) = delete`** and **no `release_ownership()`**, making borrowed pointers impossible to leak into temporaries or `PyCapsule`s; caller precondition: `s` must remain alive **and unmutated** (no `reserve`/reallocation or edits) while `CScoreView` exists. |
| **Python `PyVec::FlatPin` CoW (ARM64-safe)** | `PyVec`'s `Flat` buffer holds `std::atomic<uint32_t> export_pins`. `__symusic_c_score__()` pins `Flat` numeric arrays via `try_share_flat()` (`relaxed` increment, 0 allocs; `Paged`/`Mixed` arrays copy linearly into `private_data`); `release()` decrements (`memory_order_release`) and drops `shared_ptr` with **zero `PyObject*` and zero GIL**. Every non-`const` container write AND `share()`/`share_begin()` promotion checks `export_pins.load(memory_order_acquire) != 0` and detaches via CoW first, leaving exported snapshots 100% immutable even under `del score` or subsequent Python edits. **C++ `PyVec` precondition:** calling `try_share_flat()` directly in C++ requires no live mutable `T&` element borrows (mutating a pre-existing raw `T&` bypasses CoW; Python bindings never hold `T&` across calls). `Track::name`, `lyrics`, `markers`, and `SymusicCTrack[]` descriptors are copied into `private_data` (never borrow mutable `std::string`). |
| **Go `cgo` (`cgocheck=2` clean)** | `libsymusic_c` strictly borrows `const SymusicCScore*` synchronously and never retains pointers past return. Go pins every slice backing array with `runtime.Pinner` (`defer pinner.Unpin()`) and allocates the tiny `SymusicCTrack[]` descriptor array in C memory (`defer C.free`), achieving zero-copy without violating Go's nested-pointer rule. |
| **Defensive validation, exact unit match & `release()` ownership** | Validation checks `struct_size >= sizeof(SymusicCScore)`, `abi_version == 1`, `flags == 0`, `tpq >= 1`, `ttype <= 2`, non-`NULL` pointers whenever `count > 0`, monotonic `utf8_offsets`, and all field ranges per `semantics.md`, reading numeric elements through `symusic_c_*_at()` into mutable `std::vector` / `Flat PyVec` (~0.03 ms per 100k notes, zero cross-allocator `delete`). **Unit matching:** C++ `score_from_c_score<T>` requires `c.ttype` to match `T` (`Tick` ↔ `TICK`, `Quarter` ↔ `QUARTER`, `Second` ↔ `SECOND`) and throws `std::invalid_argument` on mismatch (never reinterprets float bits as integers or silently converts; callers needing conversion import in the source unit and call `score.to<T>()`). **`release()` rule:** borrowing `score_from_c_score(const SymusicCScore&)` **NEVER** invokes `release()` (on success or on failure—the caller's owner remains responsible, so one `OwnedCScore` can be borrowed by multiple consumers); consuming `score_from_c_score(OwnedCScore&&)` and Python `Score.from_c_score(obj)` (after passing capsule name/`struct_size`/`abi_version` take-over checks) take ownership and invoke `release()` **exactly once** via RAII, including on validation failure. |

```c
#ifndef SYMUSIC_C_SCORE_ABI_H
#define SYMUSIC_C_SCORE_ABI_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

/* Zero-copy AoS event value types: byte-identical to C++20 standard-layout events & Go slices.
 * Array pointers in SymusicCTexts / SymusicCTrack / SymusicCScore use `const void*` packed byte
 * views (read via symusic_c_*_at() memcpy helpers below) to avoid C/C++ strict-aliasing and
 * mismatched-pointer-arithmetic UB when pointing directly at C++ std::vector<Note<T>> storage. */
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
 * item i is utf8_data[utf8_offsets[i]..utf8_offsets[i + 1]]; time is packed SymusicCTime bytes. */
typedef struct {
    size_t         count;
    const void*    time; /* packed SymusicCTime[count]; read via symusic_c_time_at */
    const uint8_t* utf8_data;
    const size_t*  utf8_offsets;
} SymusicCTexts;

typedef struct {
    const char*   name;
    size_t        name_len; /* UTF-8, explicit length */
    uint8_t       program;  /* 0..127 */
    uint8_t       is_drum;  /* 0 or 1 */
    const void*   notes;    /* packed SymusicCNote[note_count]; read via symusic_c_note_at */
    size_t        note_count;
    const void*   controls; /* packed SymusicCControl[control_count]; read via symusic_c_control_at */
    size_t        control_count;
    const void*   pitch_bends; /* packed SymusicCPitchBend[pitch_bend_count] */
    size_t        pitch_bend_count;
    SymusicCTexts lyrics;
} SymusicCTrack;

typedef struct SymusicCScore {
    size_t               struct_size; /* sizeof(SymusicCScore) for forward compatibility */
    uint32_t             abi_version; /* SYMUSIC_C_ABI_VERSION (1) */
    uint32_t             flags;       /* reserved, must be 0 in v1 */
    int32_t              tpq;         /* >= 1 */
    uint8_t              ttype;       /* SYMUSIC_TTYPE_{TICK,QUARTER,SECOND} */
    const SymusicCTrack* tracks;      /* real SymusicCTrack[track_count] allocated in private_data */
    size_t               track_count;
    const void*          tempos;      /* packed SymusicCTempo[tempo_count] */
    size_t               tempo_count;
    const void*          time_signatures; /* packed SymusicCTimeSignature[time_signature_count] */
    size_t               time_signature_count;
    const void*          key_signatures;  /* packed SymusicCKeySignature[key_signature_count] */
    size_t               key_signature_count;
    SymusicCTexts        markers;
    /* Frees private_data only (never free(self)) and sets release = NULL; movable by value */
    void (*release)(struct SymusicCScore* self);
    void* private_data;
} SymusicCScore;

/* Zero-UB value accessors over packed byte views (compile to a single load at -O2/-O3) */
static inline SymusicCTime symusic_c_time_at(const void* times, size_t index) {
    SymusicCTime out;
    memcpy(&out, (const unsigned char*)times + index * sizeof(out), sizeof(out));
    return out;
}

static inline SymusicCNote symusic_c_note_at(const void* notes, size_t index) {
    SymusicCNote out;
    memcpy(&out, (const unsigned char*)notes + index * sizeof(out), sizeof(out));
    return out;
}

static inline SymusicCControl symusic_c_control_at(const void* controls, size_t index) {
    SymusicCControl out;
    memcpy(&out, (const unsigned char*)controls + index * sizeof(out), sizeof(out));
    return out;
}

static inline SymusicCPitchBend symusic_c_pitch_bend_at(const void* pitch_bends, size_t index) {
    SymusicCPitchBend out;
    memcpy(&out, (const unsigned char*)pitch_bends + index * sizeof(out), sizeof(out));
    return out;
}

static inline SymusicCTempo symusic_c_tempo_at(const void* tempos, size_t index) {
    SymusicCTempo out;
    memcpy(&out, (const unsigned char*)tempos + index * sizeof(out), sizeof(out));
    return out;
}

static inline SymusicCTimeSignature symusic_c_time_signature_at(
    const void* time_signatures, size_t index
) {
    SymusicCTimeSignature out;
    memcpy(&out, (const unsigned char*)time_signatures + index * sizeof(out), sizeof(out));
    return out;
}

static inline SymusicCKeySignature symusic_c_key_signature_at(
    const void* key_signatures, size_t index
) {
    SymusicCKeySignature out;
    memcpy(&out, (const unsigned char*)key_signatures + index * sizeof(out), sizeof(out));
    return out;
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

**Deferred to 0.8+ (`bindings/c/include/symusic_c.h`):** The pure-MIT C99 engine library (`bindings/c/`) directly `#include`s `<symusic/c_score_abi.h>` and accepts/returns `SymusicCScore` directly alongside its first C-FFI consumer (`bindings/go` `cgo` in 0.8+) for MIDI codecs and WAV encoding, while optional synth backends (`packages/symusic-fluidsynth/`, `packages/prestosynth/`) expose their own C99 libraries taking `const SymusicCScore*` directly. The [npm binding](./js-cli.md#packages-and-loading) uses the Wasm build of the C++ MIDI codec and keeps scores, tracks and events in TypeScript. In Go (`bindings/go`), `Score`, `Track`, and events are **native Go structs and slices** (so `score.Tracks[1].Notes[2].Pitch += 1` works natively with zero per-field `cgo` overhead and no `Score.Close()`), while `cgo` over `bindings/c/` handles MIDI I/O (`minimidi`) and optional synth packages handle FluidSynth (`defer synth.Close()`). The C99 ABI rules are fixed now so core changes stay compatible with it:

| Rule | Contract |
|---|---|
| Opaque handles | Core `libsymusic_c` needs **zero** opaque handles (`Score` always crosses directly as `SymusicCScore`); companion synth C99 libraries expose one opaque backend handle (`symusic_fluidsynth_t*`) taking `const SymusicCScore*`, and zero C++ structs or STL types appear in C headers |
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
