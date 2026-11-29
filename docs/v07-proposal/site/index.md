---
title: Overview
---

<TrackBanner
  version="0.7 → 1.0"
  versionTone="green"
  title="symusic 0.7 Design Proposal"
  summary="The last breaking release before 1.0: stdlib-only C++20 headers, standalone anchorvec for Python, zero-alloc streaming Standard MIDI File (SMF) parsing in minimidi, and clean boundaries for 0.8+ bindings and Command-Line Interface (CLI)."
/>

<SystemSvg />

<div class="rev-strip">
  <span><strong>Dependency &amp; license boundaries:</strong> FluidSynth 2.6+ (Lesser General Public License, LGPL) loads dynamically at runtime; <code>abcmidi</code> (GNU General Public License v2, GPLv2) runs as an external subprocess; Go connects to the C99 Application Binary Interface (ABI) via <code>cgo</code> (Go's C foreign-function interface); stdlib-only public headers prevent One Definition Rule (ODR) clashes.</span>
</div>

## Modules

<ModuleIndex />

## Invariants & Compatibility

<div class="rev-strip">
  <span><strong>32-bit storage unchanged:</strong> <code>Note&lt;Tick&gt;</code> stays 12 bytes; only API inputs widen to <code>int64_t</code> / <code>double</code> and tempo math runs in <code>double</code>.</span>
  <span><strong>Model scope unchanged:</strong> MIDI 1.0 performance events only; notation (measures, voices, ties) belongs to an upper layer.</span>
</div>

| Surface | Promise | Notes |
|---|---|---|
| **Python API** | `0.7 → 1.x` | Code without `FutureWarning` keeps working; 4 deprecated 0.6 groups (5 rows) warn in 0.7 and leave in 0.8 |
| **C++20 source** | `0.7 → 1.x` | Covers `include/symusic/` (excluding `detail/`); no binary C++ ABI promise |
| **C99 Interchange ABI** | `0.7 → 1.x` | Zero-dep `c_score_abi.h` (`SymusicCScore` v1 + `PyCapsule("symusic_c_score")`) for third-party C/C++/Rust/CUDA extensions |
| **Shared rules** | Part of API | Rounding, sort keys, `clip`, MIDI round-trip, and render rules apply across all bindings |
| **Interchange** | MIDI across versions | Python `pickle` private binary snapshots (`SYMZ v3` codec replacing `zpp_bits`) are same-version only |

<DetailBox title="4-Wave Rollout Plan (Pull Requests #129–#134) & Docs Ownership Matrix">

| Wave | Scope |
|---|---|
| **Wave 1** | Merge PR stack `#129–#134` (`core-safety`, `abc-python`, `core-refactor`, `fluidsynth`, `bindings`, `0.7 API`) while validating unreleased `anchorvec` & `minimidi` (Tier-1 + Tier-2) against live consumers before tagging `v0.1.0` / `v0.10.0`. |
| **Wave 2** | Tag `anchorvec v0.1.0` & `minimidi v0.10.0`; ship finalized 0.7 Python & C++20 API (`EventList[Note[Tick]]`, single-param `Score<T>` / `Track<T>`, `from_*`/`read_*` split, cross-language `c_score_abi.h` + inline helpers & `PyCapsule`, `SYMZ v3`, `RenderOptions`, 7 header defect fixes, 4 deprecation shims). |
| **Wave 3** | Move MIDI wire parsing, `{fmt}`, and `*_impl.h` into `src/` (`minimidi` & `fmt` `PRIVATE`, stdlib-only `include/symusic/`, delete `vendor/` & `zpp_bits`), split `SYMUSIC_ENABLE_SYNTH` / `SYMUSIC_BUILD_FLUIDSYNTH`, CMake `3.21+` 4-tier deps & 4 Continuous Integration (CI) consumer tests. |
| **Wave 4** | Reorganize into `bindings/python/` and `extras/` with zero behavior change; add `assets/soundfonts.json`, `conformance/semantics.md` (with shared test fixtures), and `docs/README.md`. |
| **0.8+ Deferred** | Node/Bun/WebAssembly (WASM) JS package & CLI, C99 algorithm library (`bindings/c/` + optional `SymusicCApiV1` table) & Go (`bindings/go`), Python `symusic.midi` wrapper, MusicXML (`symusic::musicxml`), browser `fluidsynth.wasm`, and free-threaded Python `3.13t`/`3.14t`. |

| Concern (`tessera-order` single-owner rule) | Single Owning Document |
|---|---|
| Public API & cross-binding invariants | `conformance/semantics.md` |
| Module boundaries & storage design | `docs/design/architecture.md` |
| Benchmarks & failed-experiment evidence | `docs/design/evidence.md` |
| Build, CI, sanitizers & consumer tests | `docs/development/ci.md` & `RELEASING.md` |
| Planned debt & follow-up items | `ROADMAP.md` |
| Agent routing & review guardrails | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
