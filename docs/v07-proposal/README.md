# symusic 0.7 Design Proposal

> [!NOTE]
> **Temporary pre-release design proposal.** This directory is the canonical Markdown specification for the ecosystem milestone that `symusic 0.7` starts: the breaking Python API, a stabilized stdlib-only public C++ core, stable `minimidi` and `anchorvec` releases, and the groundwork for Node/Bun, WASM and Go (`cgo`) bindings. Contributors and coding agents read it directly during implementation; the preview site below renders these files, and where the two differ, the Markdown wins. Once 0.7 ships, stable contracts will move into `docs/design/` and `conformance/` and this directory will be cleaned up.

- **Bilingual Interactive Preview Site (EN / 中文):** https://symusic-v07-lyk.edge.randallflare.com/ (self-contained VitePress + Bun source in [`site/`](site/))
- **Public RFC & Discussion:** [Issue #136](https://github.com/Yikai-Liao/symusic/issues/136)
- **Active Implementation PR Stack:** [PRs #129–#134](https://github.com/Yikai-Liao/symusic/pulls)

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
| [migration.md](migration.md) | Full 73-entry 0.6 → 0.7 migration table (57 Python + 16 C++ Core), highlighting silent traps. |
| [rfc-136.md](rfc-136.md) | Five open downstream feedback questions tracked in Issue #136. |
| [cpp-core.md](cpp-core.md) | Layered multi-binding architecture, stdlib-only Native C++ 0.7 API synopsis, 7 verified `07/pr6-api` defects, and the decision to stay on C++20. |
| [cpp-boundaries.md](cpp-boundaries.md) | Module boundaries across `minimidi` (Tier-1 SMF streaming + Tier-2 lossless `MidiFile` DOM), NoteOn/NoteOff pairing, `anchorvec` (renamed from `pyvec`: monotonic 3-state, zero-cycle `TaggedPtr`, `make_pinned`), `symusic::abc`, and `assets/soundfonts.json` / `Synthesizer`. |
| [cpp-engineering.md](cpp-engineering.md) | Unified 7-rule C++ style contract (`symusic` · `minimidi` · `anchorvec`), multi-binding & `anchorvec` C++/Rust repository layouts, 4-tier `PRIVATE` CMake consumption, C99 ABI rules, and `tessera-order` docs ownership matrix. |
| [cpp-roadmap.md](cpp-roadmap.md) | PR `#129–#134` stack summary, implemented vs remaining 0.7 scope, and 4-wave zero-conflict rollout plan. |
| [js-cli.md](js-cli.md) | 0.8+ direction for the Node, Bun and WASM packages and the command-line tool, aimed at soundtracks for code-generated video. |

## Compatibility Promise

0.7 is the last large breaking release before 1.0. What it promises depends on the surface:

| Surface | Promise |
|---|---|
| Python API | Code that runs on 0.7 without a `FutureWarning` keeps working through every 1.x release. The four [deprecated forms](migration.md) warn in 0.7 and are removed in 0.8. |
| C++ source API | Code that compiles against the 0.7 public headers keeps compiling through 1.x; `detail/` headers and namespaces are excluded. There is no C++ ABI promise: rebuild against each release. |
| C99 Interchange ABI (`c_score_abi.h`) | Ships and freezes cross-language `SymusicCScore` v1 plus ~20 lines of pure C99 `static inline` domain helpers (`qpm_to_mspq`, `key_tonic`, field predicates) in **0.7** via `include/symusic/c_score_abi.h` and `symusic.get_include()` (carried by C++ direct calls, Python `PyCapsule("symusic_c_score")`, and in 0.8+ Go `cgo`, Node/Bun `napi_external`, Rust `symusic-abi`, and browser `TypedArray` column mirrors). The C99 function library (`bindings/c/`, reusing `SymusicCScore` and optionally exposing a `SymusicCApiV1` function table to Python/Node plugins) ships alongside Go (`cgo`) in 0.8+ ([C ABI contract](cpp-engineering.md)). |
| Pickles | Load only in the symusic version that wrote them. Use MIDI (`to_midi` / `write_midi`) for cross-version interchange, noting its [export boundaries](semantics.md#midi-export) (`Tick` quantization, no negative times or silent notes, no shared object aliases). |
| Behaviour | The rules in [semantics.md](semantics.md) are part of the API. Changing a result that contradicts them is a bug fix, not a break. |
