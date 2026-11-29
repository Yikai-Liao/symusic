# symusic 0.7 Design Proposal

> [!NOTE]
> **Temporary pre-release design proposal.** This directory is the canonical Markdown specification for the ecosystem milestone that `symusic 0.7` starts: the breaking Python API, a stabilized stdlib-only public C++ core, stable `minimidi v0.10` and `pyvec v0.2` releases, unified engineering/CMake/CI governance, and the groundwork for the TypeScript/Wasm npm package and Go (`cgo`) bindings. Contributors and coding agents read it directly during implementation; the preview site below renders these files, and where the two differ, the Markdown wins. Once 0.7 ships, stable contracts will move into `docs/design/` and `conformance/` and this directory will be cleaned up.

- **Bilingual Interactive Preview Site (EN / 中文):** https://symusic-v07-lyk.edge.randallflare.com/ (self-contained VitePress + Bun source in [`site/`](site/))
  - **Direct Headers, Repo Layouts, CMake & Meta-Standards Browser:** https://symusic-v07-lyk.edge.randallflare.com/headers.html (中文: `/zh/headers.html`)
- **Public RFC & Discussion:** [Issue #136](https://github.com/Yikai-Liao/symusic/issues/136)
- **Active Implementation PR Stack:** [PRs #129–#134](https://github.com/Yikai-Liao/symusic/pulls)

## Direct Index: Changed Headers, Layouts, CMake & Governance

| Target | Canonical Markdown Section | Preview Site Direct Link |
|---|---|---|
| **Unified Meta-Standards** (naming, architecture, file layout, comments/docs, commits/PRs, CLI/CI enforcement) | [cpp-engineering.md §1](cpp-engineering.md#1-unified-engineering-meta-standards-cli--ci-enforcement) | `/headers.html#meta-standards` |
| **Standardized CMake Options & Presets** (`SYMUSIC_*`, `MINIMIDI_*`, `PYVEC_*`) | [cpp-engineering.md §3](cpp-engineering.md#3-standardized-cmake-options-presets--universal-consumption) | `/headers.html#cmake-options` |
| **Repo Directory Layouts** (`symusic` 0.6→0.7, `minimidi`, `pyvec`) | [cpp-engineering.md §2](cpp-engineering.md#2-repository-directory-layouts-06--07) | `/headers.html#layout-symusic` |
| **`include/symusic/` C++20 Headers** (`mtype.h`, `event.h`, `track.h`, `score.h`, `ops.h`, `soa.h`, `pianoroll.h`, `audio.h`) | [cpp-core.md](cpp-core.md#finalized-c-07-api-synopsis) | `/headers.html#symusic-score` |
| **`include/symusic/c_score_abi.h`** (0.7 zero-dep C99 AoS ABI) & **`bindings/c/include/symusic_c.h`** (0.8+) | [cpp-engineering.md §4](cpp-engineering.md#4-two-c99-headers-interchange-data-c_score_abih-07-vs-engine-library-symusic_ch-08) | `/headers.html#symusic-c-abi` |
| **`pyvec/cpp/include/pyvec/pyvec.hpp`** (`PyVec<T>`, `FlatPin`, `make_pinned<T>`) | [cpp-boundaries.md §3](cpp-boundaries.md#3-pyvec-v02--zero-cycle-binding-vector-for-python) | `/headers.html#pyvec-hpp` |
| **`minimidi/include/minimidi/minimidi.hpp`** (single zero-dep stdlib header) | [cpp-boundaries.md §1](cpp-boundaries.md#1-minimidi--standalone-smf-wire-library) | `/headers.html#minimidi-hpp` |

## Building the Preview Site

This directory is self-contained and excluded from the Sphinx docs build (`docs/conf.py`). Run from `docs/v07-proposal/` with [Bun](https://bun.sh/):

```sh
cd docs/v07-proposal
bun install --frozen-lockfile
bun run dev       # local HMR dev server at http://127.0.0.1:8765/
bun run build     # static output in site/.vitepress/dist/
bun run preview   # preview built site at http://127.0.0.1:8765/
bun run deploy    # build, sync assets to RandallFlare R2, and deploy the Worker via `rr`
```

## Reading Guide

| Document | Scope |
|---|---|
| [python-api.md](python-api.md) | Python 0.7 public surface, `Tick`/`Quarter`/`Second`, generic `EventList[Note[Tick]]`, CQS split, uniform two-level reference model, CC64 pedals, FluidSynth & `download_soundfont()`. |
| [semantics.md](semantics.md) | Behaviour every binding shares: time precision, numeric input, unit conversion, bounds, sort keys, clip, `adjust_time`, copies, MIDI export and import, pianoroll, rendering and WAV. |
| [migration.md](migration.md) | Full 74-entry 0.6 → 0.7 migration table (58 Python + 16 C++ Core), highlighting silent traps. |
| [rfc-136.md](rfc-136.md) | Five open downstream feedback questions tracked in Issue #136. |
| [cpp-core.md](cpp-core.md) | Layered multi-binding architecture, stdlib-only Native C++ 0.7 API synopsis, 7 verified `07/pr6-api` defects, and the decision to stay on C++20. |
| [cpp-boundaries.md](cpp-boundaries.md) | Module boundaries across `minimidi v0.10` (single zero-dep header: `MidiFileReader`/`MidiFileWriter` + 24B arena `MidiFile`/`MidiTrack` over unified `Event`), NoteOn/NoteOff pairing, `pyvec v0.2` (monotonic 3-state, zero-cycle `TaggedPtr`, `FlatPin`, finalized `make_pinned<T>`), pure-MIT core WAV/SoundFont base, and separately packaged `packages/{symusic-fluidsynth,prestosynth,symusic-abc}/`. |
| [cpp-engineering.md](cpp-engineering.md) | Unified 3-repo engineering meta-standards (`symusic` · `minimidi` · `pyvec`), automated CLI/CI enforcement (`tools/check.py` + `prek` + CI), repo directory layouts, standardized CMake options & `CMakePresets.json`, C99 ABI rules, and `tessera-order` docs ownership matrix. |
| [cpp-roadmap.md](cpp-roadmap.md) | PR `#129–#134` stack summary, implemented vs remaining 0.7 scope, and 4-wave zero-conflict rollout plan. |
| [js-cli.md](js-cli.md) | Python skill CLI in 0.7. TypeScript/Wasm for Node.js, Bun and browsers, and the MIDI and soundtrack CLI in 0.8+. |

## Compatibility Promise

0.7 is the last large breaking release before 1.0. What it promises depends on the surface:

| Surface | Promise |
|---|---|
| Core Python API (`symusic`) | Code that runs on core `symusic 0.7` without a `FutureWarning` keeps working through every 1.x release. The four [deprecated forms](migration.md) warn in 0.7 and are removed in 0.8. |
| Core C++ source API (`include/symusic/`) | Code that compiles against the 0.7 public headers keeps compiling through 1.x; `detail/` headers and namespaces are excluded. There is no C++ ABI promise: rebuild against each release. |
| C99 Interchange ABI (`c_score_abi.h`) | Ships and freezes cross-language `SymusicCScore` v1 plus ~20 lines of pure C99 `static inline` domain helpers (`qpm_to_mspq`, `key_tonic`, field predicates) in **0.7** via `include/symusic/c_score_abi.h` and `symusic.get_include()` (carried by C++ direct calls, Python `PyCapsule("symusic_c_score")` / `Score.from_c_score()`, and in 0.8+ Go `cgo`, Rust `symusic-abi` and runtime-local Wasm descriptors for Node.js, Bun and browsers). The C99 engine library (`bindings/c/`, reusing `SymusicCScore` and optionally exposing a `SymusicCApiV1` function table) ships alongside Go (`cgo`) in 0.8+ ([C ABI contract](cpp-engineering.md)). |
| Companion `packages/*` (`symusic-fluidsynth`, `prestosynth`, `symusic-abc`) | **Explicitly excluded from the 0.7 core stability promise.** Companion synthesizer and ABC packages under `packages/` carry independent licenses and pre-1.0 versions; their backend-specific APIs (e.g., `FluidSynth`, `PrestoSynth`, ABC options) may still make breaking changes independently of core `symusic`. |
| Pickles | Load only in the symusic version that wrote them. Use MIDI (`to_midi` / `write_midi`) for cross-version interchange, noting its [export boundaries](semantics.md#midi-export) (`Tick` quantization, no negative times or silent notes, no shared object aliases). |
| Behaviour | The rules in [semantics.md](semantics.md) are part of the API. Changing a result that contradicts them is a bug fix, not a break. |
