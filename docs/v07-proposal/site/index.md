---
title: Overview
---

<TrackBanner
  version="0.7 → 1.0"
  versionTone="green"
  title="symusic 0.7 Design Proposal"
  summary="The last breaking release before 1.0: stdlib-only C++20 headers, rewritten pyvec v0.2 isolated to Python, zero-alloc streaming Standard MIDI File (SMF) parsing in minimidi, unified engineering/CMake/CI governance, and clean boundaries for 0.8+ bindings and Command-Line Interface (CLI)."
/>

<div class="rev-strip">
  <span><strong>Direct reference browser:</strong> <a href="/headers.html">Headers, Layouts, CMake &amp; Meta-Standards →</a> (<a href="/headers.html#meta-standards">Meta-Standards &amp; CLI/CI</a> · <a href="/headers.html#cmake-options">CMake Options</a> · <a href="/headers.html#layout-symusic">Repo Layouts</a> · <a href="/headers.html#symusic-score">C++ Headers</a> · <a href="/headers.html#symusic-c-abi">C99 ABI</a>)</span>
</div>

<SystemSvg />

<div class="rev-strip">
  <span><strong>100% Pure-MIT Core &amp; <code>packages/</code> Split:</strong> Every core <code>symusic</code> distribution has zero GPL, zero LGPL, zero <code>dlopen</code>, and zero <code>Threads</code>; synthesizer backends (<code>packages/symusic-fluidsynth/</code> LGPL, <code>packages/prestosynth/</code> MIT) and ABC (<code>packages/symusic-abc/</code> GPL) are packaged separately via <code>c_score_abi.h</code>, installed on demand via <code>pip install "symusic[fluidsynth|prestosynth|abc]"</code>, and excluded from core 0.7 API stability.</span>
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
| **Core Python API** | `0.7 → 1.x` | Core `symusic` code without `FutureWarning` keeps working; 4 deprecated 0.6 groups (5 rows) warn in 0.7 and leave in 0.8 |
| **Core C++20 source** | `0.7 → 1.x` | Covers `include/symusic/` (excluding `detail/`); no binary C++ ABI promise |
| **C99 Interchange ABI** | `0.7 → 1.x` | Zero-dep `c_score_abi.h` (`SymusicCScore` v1 + `Score.from_c_score()` / `PyCapsule("symusic_c_score")`) for first-party `packages/*` & third-party extensions |
| **Companion `packages/*`** | **Pre-1.0 (not covered)** | `symusic-fluidsynth` (LGPL), `prestosynth` (MIT), and `symusic-abc` (GPL) version independently and may still make breaking API changes |
| **Shared rules** | Part of API | Rounding, sort keys, `clip`, MIDI round-trip, and WAV/render rules apply across all bindings |
| **Interchange** | MIDI across versions | Python `pickle` private binary snapshots (`SYMZ v3` codec replacing `zpp_bits`) are same-version only |

<DetailBox title="4-Wave Rollout Plan (Pull Requests #129–#134) & Docs Ownership Matrix">

| Wave | Scope |
|---|---|
| **Wave 1** | Merge PR stack `#129–#134` (`core-safety`, `abc-python`, `core-refactor`, `fluidsynth`, `bindings`, `0.7 API`) while validating unreleased `pyvec v0.2` & `minimidi v0.10` (single header: `MidiFileReader`/`MidiFileWriter` + arena `MidiFile`) against live consumers before tagging `v0.2.0` / `v0.10.0`. |
| **Wave 2** | Tag `pyvec v0.2.0` & `minimidi v0.10.0`; package synth backends & ABC into independently versioned `packages/{symusic-fluidsynth,prestosynth,symusic-abc}/` (`from symusic import FluidSynth, PrestoSynth`, lazy `Score.*_abc` over `c_score_abi.h`); ship finalized 0.7 pure-MIT core Python & C++20 API (`EventList[Note[Tick]]`, single-param `Score<T>` / `Track<T>`, `from_*`/`read_*`, `c_score_abi.h` + `Score.from_c_score`, `SYMZ v3`, `AudioBuffer`/`RenderOptions`/`Synthesizer` `Protocol`, 7 header defect fixes, 4 deprecation shims). |
| **Wave 3** | Move MIDI wire parsing, `{fmt}`, and `*_impl.h` into `src/` (`minimidi` & `fmt` `PRIVATE`, stdlib-only `include/symusic/`, delete `vendor/` & `zpp_bits`), minimal 7-option core CMake (`SYMUSIC_BUILD_*`, `SYMUSIC_INSTALL`, `SYMUSIC_PYTHON_STUB`) + `CMakePresets.json`, CMake `3.21+` 4-tier deps & 4 Continuous Integration (CI) consumer tests. |
| **Wave 4** | Reorganize into `bindings/python/` and `packages/` with zero behavior change; land `tools/check.py` + `prek` + CI governance gates, `assets/soundfonts.json`, `conformance/semantics.md` (with shared test fixtures), and `docs/README.md`. |
| **0.8+ Deferred** | TypeScript/Wasm package for Node.js, Bun and browsers, with a CLI for Node.js and Bun, C99 algorithm library (`bindings/c/` + optional `SymusicCApiV1` table) & Go (`bindings/go`), Python `symusic.midi` wrapper, MusicXML (`symusic::musicxml`), the optional FluidSynth Wasm renderer, and free-threaded Python `3.13t`/`3.14t`. |

| Concern (`tessera-order` single-owner rule) | Single Owning Document |
|---|---|
| Public API & cross-binding invariants | `conformance/semantics.md` |
| Module boundaries & storage design | `docs/design/architecture.md` |
| Benchmarks & failed-experiment evidence | `docs/design/evidence.md` |
| Build, CI, sanitizers & consumer tests | `docs/development/ci.md` & `RELEASING.md` |
| Planned debt & follow-up items | `ROADMAP.md` |
| Agent routing & review guardrails | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
