---
title: CLI (0.7 / 0.8+)
---

<TrackBanner
  track="CLI"
  version="0.7 Skill CLI · 0.8+ Full MIDI / Render"
  versionTone="green"
  title="symusic Command-Line Interface (CLI)"
  summary="0.7 ships a minimal pure-MIT click CLI (zero rich, lazy import) for AI-Native Agent Skill distribution (symusic skill show|path|install, version); 0.8+ extends the same CLI across PyPI (uv tool install 'symusic[all]') and npm (@symusic/all) under one shared contract."
/>

<CliWorkbench />

<DetailBox title="0.7 Skill Distribution, Dual Thin Host Shells (PyPI & npm), Stream Rules & Acceptance">

- **0.7 Minimal AI-Native CLI (`click`, BSD-3 ~300 KB, zero `rich`)**: Bundled right inside the 0.7 pure-MIT Python wheel (`[project.scripts] symusic = "symusic._cli:main"`, lazily imported so `import symusic` has zero startup overhead, plain-text/`--json` friendly for agents). Ships `symusic skill show` (prints version-matched `SKILL.md` to `stdout`), `symusic skill path`, `symusic skill install [--target agents|claude|codex|cursor|project] [--global]`, and `symusic version [--json]` (reporting installed backends and `symusic.get_include()`), ensuring coding agents always get exact 0.7 API rules offline.
- **0.8+ Dual thin host shells + native package managers (no standalone C++ CLI binary, no `-cli` suffix, no custom binary CDN)**: Both PyPI (`symusic._cli:main`, ~200–300 lines extending the `click` app + stdlib `urllib`) and npm (`bindings/js/src/cli.ts`, ~200–300 lines of built-in `node:util.parseArgs` + `fetch`, including `symusic skill` parity) are **zero-logic dispatch shells** over each ecosystem's native `symusic` binding, locked together by one black-box `conformance/cli/` suite (identical subcommands, flags, exit codes `0–5`, `--json` `schemaVersion`). Default `symusic` stays **100% pure MIT (~1–2 MB)** while 100% respecting user PyPI/npm mirrors and proxies (`symusic` on npm declares `@symusic/fluidsynth` and `@symusic/abc` with `peerDependenciesMeta.*.optional = true` for strict `pnpm`/Yarn compatibility): install once via `uv tool install "symusic[all]"` or `npm i -g @symusic/all` (`pnpm add -g @symusic/all` / `bun add -g @symusic/all` — a 1 KB meta-package pulling `symusic` + backends and forwarding `bin.symusic`; in projects use `npm i @symusic/all` instead of listing both `symusic` and `@symusic/all`) to run plain `symusic ...` / project-local `npx`/`bunx symusic ...` with zero flags; cold one-shot MIT commands run via `uvx`/`npx symusic skill|info|clip|validate`, and cold optional-backend runs use `uvx --from "symusic[all]" symusic ...` / `npx @symusic/all ...` (with system `PATH` fallback for `libfluidsynth`/`abc2midi` and a copyable one-line hint on exit code `5`). All musical algorithms and structured `info`/`validate` diagnostics live in the library layer.
- **Streams, agent-safe logs & writes**: `stdout` carries only results, diagnostics go to `stderr`; **zero fast-refresh progress bars, spinners, or ANSI `\r` redraws** (`pySmartDL` is removed in 0.7; `download_soundfont` / CLI emit at most concise single-line milestone logs to `stderr` so AI agent context windows stay clean); `-` requires explicit `--input-format` / `--output-format`; writing commands require `-o`, refuse overwriting without `--force`, and write to a temp file in the target dir before atomic rename.
- **Video frame alignment**: Exact integer `round(f * q * sample_rate / p)` for rational frames per second (fps) `p/q` (900 National Television System Committee (NTSC) `30000/1001` frames @ 48 kHz = exact `1,441,440` sample frames).
- **Acceptance**: 30 s @ 48 kHz `Second` soundtrack (multiple cuts, tempo change, held note across cut, trailing silence) producing exact `1,440,000` frames, abortable via `AbortSignal` / `stop_token`, identical across Python (`uvx`), Node, Bun, and WebAssembly (WASM).

</DetailBox>
