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
| **Unified Meta-Standards** (naming, architecture, file layout, comments/docs, commits/PRs, CLI/CI enforcement) | [cpp-engineering.md §1](cpp-engineering.md#1-unified-engineering-meta-standards--cli--ci-enforcement) | `/headers.html#meta-standards` |
| **Standardized CMake Options & Presets** (`SYMUSIC_*`, `MINIMIDI_*`, `PYVEC_*`) | [cpp-engineering.md §3](cpp-engineering.md#3-standardized-cmake-options-presets--universal-consumption) | `/headers.html#cmake-options` |
| **Repo Directory Layouts** (`symusic` 0.6→0.7, `minimidi`, `pyvec`) | [cpp-engineering.md §2](cpp-engineering.md#2-repository-directory-layouts-06--07) | `/headers.html#layout-symusic` |
| **`include/symusic/` C++20 Headers** (`mtype.h`, `event.h`, `track.h`, `score.h`, `ops.h`, `soa.h`, `pianoroll.h`, `audio.h`, `c_score.h`) | [cpp-core.md](cpp-core.md#proposed-c-07-api-synopsis) | `/headers.html#symusic-score` |
| **`include/symusic/c_score_abi.h`** (frozen `v1` copying C99 AoS ABI) & **`bindings/c/include/symusic_c.h`** (0.8+) | [cpp-engineering.md §4](cpp-engineering.md#4-two-c99-headers-interchange-data-c_score_abih-frozen-v1-in-07-vs-engine-library-symusic_ch-08) | `/headers.html#symusic-c-abi` |
| **`pyvec/include/pyvec/pyvec.hpp`** (`PyVec<T>`, `make_pinned<T>`) | [cpp-boundaries.md §3](cpp-boundaries.md#3-pyvec-v02--zero-cycle-binding-vector-for-python) | `/headers.html#pyvec-hpp` |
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
| [migration.md](migration.md) | 92 documented 0.6 → 0.7 changes (66 Python + 26 C++ Core), highlighting silent traps and verified against an automated public API diff before tagging 0.7.0. |
| [rfc-136.md](rfc-136.md) | Five open downstream feedback questions tracked in Issue #136. |
| [cpp-core.md](cpp-core.md) | Layered multi-binding architecture, stdlib-only Native C++ 0.7 API synopsis, 7 verified `07/pr6-api` defects, and the decision to stay on C++20. |
| [cpp-boundaries.md](cpp-boundaries.md) | Module boundaries across `minimidi v0.10` (single zero-dep header: `MidiFileReader`/`MidiFileWriter` + 24B arena `MidiFile`/`MidiTrack` over unified `Event`), NoteOn/NoteOff pairing, `pyvec v0.2` (monotonic 3-state, zero-cycle `TaggedPtr`, `make_pinned<T>`), pure-MIT core WAV/SoundFont base, and separately packaged `packages/{symusic-fluidsynth,symusic-abc}/`. |
| [cpp-engineering.md](cpp-engineering.md) | Unified 3-repo engineering meta-standards (`symusic` · `minimidi` · `pyvec`), automated CLI/CI enforcement (`clice`, `ruff`, `mypy`, `pyright`, CMake compile tests), repo directory layouts, standardized CMake options & `CMakePresets.json`, frozen `v1` copying C99 ABI rules, and `tessera-order` docs ownership matrix. |
| [cpp-roadmap.md](cpp-roadmap.md) | PR `#129–#134` stack summary, implemented vs remaining 0.7 scope, 4-wave rollout plan, and post-Wave-4 freeze gate. |
| [js-cli.md](js-cli.md) | Python skill CLI in 0.7. Open 0.8+ design direction for TypeScript/Wasm (Node.js, Bun, browsers) and the MIDI/soundtrack CLI. |

## Compatibility Promise

> [!IMPORTANT]
> **Draft status — takes effect only once 0.7.0 freezes:** This directory is a pre-release design proposal while [RFC #136](rfc-136.md) remains open. The promises below take effect only after RFC #136 closes and the [Pre-Tag 0.7.0 Release & Freeze Gate](cpp-roadmap.md#4-pre-tag-070-release--freeze-gate) passes.

0.7 is the last large breaking release before 1.0 (the five deprecated 0.6 shim rows warn in 0.7 and are cleaned up in 0.8 so 1.0 ships spotless). What 0.7 promises once frozen depends on the surface:

| Surface | Promise |
|---|---|
| Core Python API (`symusic`) | Code that runs on core `symusic 0.7` without a `FutureWarning` keeps working through every 1.x release. The five [deprecated 0.6 rows](migration.md) warn in 0.7 and are removed in 0.8 before 1.0 (misspelled `note.ent_time()` is removed directly in 0.7 with no shim). Core entry points (`Synthesizer` `Protocol`, `Score.*_abc` signatures, and `ImportError` on missing optional packages) stay stable in 0.7 → 1.x. |
| Core C++ source API (`include/symusic/`) | Code that compiles against the 0.7 public headers keeps compiling through 1.x; `detail/` headers and namespaces are excluded. There is no C++ ABI promise: rebuild against each release. |
| C99 Interchange ABI (`c_score_abi.h`) | **Permanently frozen as ABI `v1` in 0.7** (`SYMUSIC_C_ABI_VERSION == 1`, `struct_size == sizeof(SymusicCScore)`, real typed `const SymusicCNote*` pointers in one arena freed by `release(self)`, zero-union `SymusicCTimeBits` + bit-cast helpers, borrowed vs owned states, zeroing `symusic_c_score_move`) plus pure C99 `static inline` domain helpers via `include/symusic/c_score_abi.h` and `symusic.get_include()` (with minimal C++20 RAII wrappers in `include/symusic/c_score.h` and Python `PyCapsule("symusic_c_score")` / `Score.from_c_score()`). The `v1` layout never changes across 0.7.x or 1.x; any future breaking extension ships as `v2` negotiated via `max_version` while retaining `v1` adapters ([C ABI contract](cpp-engineering.md)). |
| Companion `packages/*` (`symusic-fluidsynth`, `symusic-abc`) | **Backend-specific options remain pre-1.0 outside core `symusic`'s 0.7 stability promise.** Both companions pin bounded ranges (`>=0.7,<0.8` both ways) in 0.7: `symusic-fluidsynth` checks `SYMUSIC_C_ABI_VERSION == 1` over the frozen C ABI `v1`, and `symusic-abc` implements the minimal Python bridge contract (`symusic_abc.abc_to_midi` / `midi_to_abc`) over zero-`/tmp` `memfs` subprocesses. Named extras select one license explicitly (`fluidsynth` LGPL, `abc` GPL); `symusic[all]` is an opt-in mixed-license convenience bundle. Legacy 0.6 `prestosynth` is removed from `symusic` in 0.7. |
| JavaScript / Wasm & full CLI (`0.8+`) | **Explicitly open 0.8 design** — NOT frozen by 0.7; 0.7 freezes only [semantics.md](semantics.md). |
| Pickles (`SYMZ v2`) | Same-version compatibility only (for multiprocessing and local caches), keeping PR #129/#134's versioned `zpp_bits` codec private inside `bindings/python/` (removed from C++ core) with full `__setstate__` validation rejecting mismatched versions. Use MIDI (`to_midi` / `write_midi`) for cross-version or cross-tool interchange, noting its [export boundaries](semantics.md#midi-export). |
| Behaviour | The rules in [semantics.md](semantics.md) are part of the API. Changing a result that contradicts them is a bug fix, not a break. |
