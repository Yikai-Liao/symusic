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
  <span><strong>Pure-MIT Static Core &amp; <code>packages/</code> Split:</strong> Every core <code>symusic</code> distribution has zero GPL, zero LGPL, zero <code>dlopen</code>, and zero <code>Threads</code>; FluidSynth (<code>packages/symusic-fluidsynth/</code> LGPL) and ABC (<code>packages/symusic-abc/</code> GPL) are packaged separately via <code>c_score_abi.h</code> or MIDI bytes, installed on demand via <code>pip install "symusic[fluidsynth|abc]"</code>, and excluded from core 0.7 API stability (legacy 0.6 <code>prestosynth</code> is removed from <code>symusic</code>).</span>
</div>

## Modules

<ModuleIndex />

## Invariants & Compatibility

<div class="rev-strip">
  <span><strong>32-bit storage unchanged:</strong> <code>Note&lt;Tick&gt;</code> stays 12 bytes; only API inputs widen to <code>int64_t</code> / <code>double</code> and tempo math runs in <code>double</code>.</span>
  <span><strong>Model scope unchanged:</strong> MIDI 1.0 performance events only; notation (measures, voices, ties) belongs to an upper layer.</span>
</div>

| Surface | Promise (Takes Effect Once 0.7.0 Freezes) | Notes |
|---|---|---|
| **Core Python API** | `0.7 → 1.x` | Core `symusic` code without `FutureWarning` keeps working; 5 deprecated 0.6 rows warn in 0.7 and are removed in 0.8 before 1.0 (misspelled `ent_time()` is removed directly in 0.7) |
| **Core C++20 source** | `0.7 → 1.x` | Covers `include/symusic/` (excluding `detail/`); static-only `symusic::symusic` (zero DLL export macros); no binary C++ ABI promise |
| **C99 Interchange ABI** | **Frozen `v1` in 0.7** | Simple copying snapshot `c_score_abi.h` (`SYMUSIC_C_ABI_VERSION == 1`, real typed `const SymusicCNote*` pointers, borrowed vs owned states, `release()`, `Score.from_c_score()`); `v1` layout never changes across 0.7.x / 1.x (`__symusic_c_score__()` always returns `v1`; an incompatible layout would ship under a new capsule name) |
| **Companion `packages/*`** | **Pre-1.0** | Both `symusic-fluidsynth` (LGPL) and `symusic-abc` (GPL, zero-`/tmp` `memfs` subprocess + 2-function bridge) version independently from `0.1.0` (core extras pin `>=0.1,<0.2`; each requires `symusic>=0.7,<0.8`); `[all]` is an opt-in mixed-license bundle |
| **JS / Wasm & full CLI (`0.8+`)** | **Open 0.8 design** | A JavaScript binding follows `semantics.md` and C ABI `v1`, which 0.7 freezes. The 0.7 skill/version CLI is frozen |
| **Shared rules** | Part of API | Rounding, sort keys, `beats`/`downbeats`, `clip`, MIDI round-trip & width limits, and WAV/render rules apply across all bindings |
| **Pickles (`SYMZ v2`)** | Same-version only | Private `zpp_bits` inside `bindings/python/` (removed from C++ core; intentionally drops alias identity). The pickle header carries schema version `2`, and `__setstate__` rejects any other schema version with `ValueError`; use MIDI for cross-version/cross-tool interchange |

<DetailBox title="Docs Ownership Matrix">

| Concern (`tessera-order` single-owner rule) | Single Owning Document |
|---|---|
| Public API & cross-binding invariants | `conformance/semantics.md` |
| Module boundaries & storage design | `docs/design/architecture.md` |
| Benchmarks & failed-experiment evidence | `docs/design/evidence.md` |
| Build, CI, sanitizers & consumer tests | `docs/development/ci.md` & `RELEASING.md` |
| Planned debt & follow-up items | `ROADMAP.md` |
| Agent routing & review guardrails | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
