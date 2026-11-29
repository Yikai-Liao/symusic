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
  <span><strong>100% Pure-MIT Static Core &amp; <code>packages/</code> Split:</strong> Every core <code>symusic</code> distribution has zero GPL, zero LGPL, zero <code>dlopen</code>, and zero <code>Threads</code>; FluidSynth (<code>packages/symusic-fluidsynth/</code> LGPL) and ABC (<code>packages/symusic-abc/</code> GPL) are packaged separately via <code>c_score_abi.h</code> or MIDI bytes, installed on demand via <code>pip install "symusic[fluidsynth|abc]"</code>, and excluded from core 0.7 API stability (legacy 0.6 <code>prestosynth</code> is removed from <code>symusic</code>).</span>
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
| **Core Python API** | `0.7 → 1.x` | Core `symusic` code without `FutureWarning` keeps working; 5 deprecated 0.6 rows warn in 0.7 and are cleaned up in 0.8 before 1.0 (misspelled `ent_time()` is removed directly in 0.7) |
| **Core C++20 source** | `0.7 → 1.x` | Covers `include/symusic/` (excluding `detail/`); static-only `symusic::symusic` (zero DLL export macros); no binary C++ ABI promise |
| **C99 Interchange ABI** | **Frozen `v1` in 0.7** | Simple copying snapshot `c_score_abi.h` (`SYMUSIC_C_ABI_VERSION == 1`, real typed `const SymusicCNote*` pointers, borrowed vs owned states, `release()`, `Score.from_c_score()`); `v1` layout never changes across 0.7.x / 1.x (future breaking changes ship as `v2` via `max_version`) |
| **Companion `packages/*`** | **Pre-1.0** | Both `symusic-fluidsynth` (LGPL) and `symusic-abc` (GPL, zero-`/tmp` `memfs` subprocess + 2-function bridge) pin bounded `>=0.7,<0.8` ranges; `[all]` is an opt-in mixed-license bundle |
| **JS / Wasm & full CLI (`0.8+`)** | **Open 0.8 design** | NOT frozen by 0.7; 0.7 freezes `semantics.md`, C ABI `v1`, and the 0.7 skill/version CLI |
| **Shared rules** | Part of API | Rounding, sort keys, `beats`/`downbeats`, `clip`, MIDI round-trip & width limits, CC64-aware render horizon, and WAV/render rules apply across all bindings |
| **Pickles (`SYMZ v2`)** | Same-version only | Private `zpp_bits` inside `bindings/python/` with full validation (removed from C++ core; intentionally drops alias identity); use MIDI for cross-version/cross-tool interchange |

<DetailBox title="4-Wave Rollout Plan, Pre-Tag 0.7.0 Freeze Gate & Docs Ownership Matrix">

| Wave | Scope |
|---|---|
| **Wave 1** | Merge PR stack `#129–#134` (`core-safety`, `abc-python`, `core-refactor`, `fluidsynth`, `bindings`, `0.7 API`) while validating unreleased `pyvec v0.2` & `minimidi v0.10` (single header: `MidiFileReader`/`MidiFileWriter` + arena `MidiFile`) against live consumers before tagging `v0.2.0` / `v0.10.0`. |
| **Wave 2** | Tag `pyvec v0.2.0` & `minimidi v0.10.0`; package FluidSynth (`>=0.7,<0.8`, `try/except ImportError` stub) & ABC (`>=0.7,<0.8`, zero-`/tmp` `memfs` subprocess + host-file isolation + `output_closed` gate + Windows `_O_BINARY`) into `packages/{symusic-fluidsynth,symusic-abc}/` (`ImportError` if absent; drop 0.6 `prestosynth`); implement 0.7 pure-MIT static core Python & C++20 API (`EventList[Note[Tick]]`, closed `TType` & `TimeEvent`, checked native `i64`/`f64` inputs, `overflow="raise" \| "clamp"` / `ByteOverflow`, frozen `v1` copying `c_score_abi.h` + `c_score.h`, header-only `EventColumns<E>`, private `zpp_bits` `SYMZ v2` pickle, `py.typed`, `AudioBuffer`/`RenderOptions`/`Synthesizer` `Protocol`, CC64-aware render horizon, 7 header defect fixes, 5 deprecated 0.6 rows using `typing_extensions.deprecated` in stubs while dropping `ent_time()` outright). |
| **Wave 3** | Move MIDI wire parsing, `{fmt}`, and out-of-line `*_impl.h` definitions into `src/` (keeping complete stdlib-only class declarations in `include/symusic/`, `minimidi` & `fmt` `PRIVATE`, delete `vendor/`, move `zpp_bits` privately into `bindings/python/`), minimal 7-option static-only core CMake + `CMakePresets.json`, CMake `3.21+` 4-tier deps & GCC/Clang/MSVC static CI consumer tests. |
| **Wave 4** | Reorganize into `bindings/python/` and `packages/` with zero behavior change; bundle 0.7 `click` skill CLI (`symusic skill show\|path\|install [--target ...] [--global] [--force]`, `version [--json]` with frozen `schemaVersion: 1`), drop `pySmartDL` and fast-refresh progress bars; wire `clice`/`ruff`/`mypy`/`pyright` + CMake stdlib-only header compile tests into `prek` & CI, and add `assets/soundfonts.json`, `conformance/semantics.md`, and `docs/README.md`. |
| **Pre-Tag 0.7.0 Freeze Gate** | Runs **after Wave 4**: close RFC `#136`; pass `mypy` & `pyright` (`ty` advisory) on installed base & extras wheels; pass standalone stdlib-only header compile & GCC/Clang/MSVC static `find_package` tests; pass full C++ Catch2 / Python pytest semantics & frozen `v1` C ABI tests (overflow, alignment, UTF-8, `to_c_score(s).get()`, `symusic_c_score_move`, exact `struct_size`, `PyCapsule` shell/arena release); verify automated 0.6→0.7 public diff migration coverage. |
| **0.8+ Open Design** | C99 engine (`bindings/c/`) & Go (`bindings/go`) consuming 0.7's frozen `v1` `c_score_abi.h`, cross-language `conformance/` fixture runner, TypeScript/Wasm package for Node.js, Bun and browsers (NOT frozen in 0.7), full MIDI/render CLI across PyPI & npm (`@symusic/all`), Python `symusic.midi` wrapper, MusicXML (`symusic::musicxml`), optional FluidSynth Wasm renderer, and free-threaded Python `3.13t`/`3.14t`. |

| Concern (`tessera-order` single-owner rule) | Single Owning Document |
|---|---|
| Public API & cross-binding invariants | `conformance/semantics.md` |
| Module boundaries & storage design | `docs/design/architecture.md` |
| Benchmarks & failed-experiment evidence | `docs/design/evidence.md` |
| Build, CI, sanitizers & consumer tests | `docs/development/ci.md` & `RELEASING.md` |
| Planned debt & follow-up items | `ROADMAP.md` |
| Agent routing & review guardrails | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
