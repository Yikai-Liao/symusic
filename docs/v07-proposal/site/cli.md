---
title: CLI (0.8+)
---

<TrackBanner
  track="CLI"
  version="0.8+ · uvx / npx / bunx symusic"
  versionTone="amber"
  title="symusic Command-Line Interface (CLI)"
  summary="Ships on both PyPI (uv tool install 'symusic[all]' or pure-MIT uvx symusic) and npm (npx / bunx symusic over JavaScript / Node-API (N-API), no Python required) under one shared CLI contract, 100% managed by native PyPI/npm package managers."
/>

<CliWorkbench />

<DetailBox title="Why Thin Host Shells (PyPI & npm), Stream Rules, Video Frame Math & Acceptance">

- **Dual thin host shells + native package managers (no standalone C++ CLI binary, no `-cli` suffix, no custom binary CDN)**: Both PyPI (`symusic._cli:main`, ~200–300 lines of stdlib `argparse` + `urllib`) and npm (`bindings/js/src/cli.ts`, ~200–300 lines of built-in `node:util.parseArgs` + `fetch`) are **zero-logic dispatch shells** over each ecosystem's native `symusic` binding, locked together by one black-box `conformance/cli/` suite (identical subcommands, flags, exit codes `0–5`, `--json` `schemaVersion`). Default `symusic` stays **100% pure MIT (~1–2 MB)** while 100% respecting user PyPI/npm mirrors and proxies (`symusic` on npm declares `@symusic/fluidsynth` and `@symusic/abc` with `peerDependenciesMeta.*.optional = true` for strict `pnpm`/Yarn compatibility): install once via `uv tool install "symusic[all]"` or `npm i -g @symusic/all` (`pnpm add -g @symusic/all` / `bun add -g @symusic/all` — a 1 KB meta-package pulling `symusic` + backends and forwarding `bin.symusic`; in projects use `npm i @symusic/all` instead of listing both `symusic` and `@symusic/all`) to run plain `symusic ...` / project-local `npx`/`bunx symusic ...` with zero flags; cold one-shot MIT commands run via `uvx`/`npx symusic info/clip/validate`, and cold optional-backend runs use `uvx --from "symusic[all]" symusic ...` / `npx @symusic/all ...` (with system `PATH` fallback for `libfluidsynth`/`abc2midi` and a copyable one-line hint on exit code `5`). All musical algorithms and structured `info`/`validate` diagnostics live in the library layer.
- **Streams & writes**: `stdout` carries only results, diagnostics go to `stderr`; `-` requires explicit `--input-format` / `--output-format`; writing commands require `-o`, refuse overwriting without `--force`, and write to a temp file in the target dir before atomic rename.
- **Video frame alignment**: Exact integer `round(f * q * sample_rate / p)` for rational frames per second (fps) `p/q` (900 National Television System Committee (NTSC) `30000/1001` frames @ 48 kHz = exact `1,441,440` sample frames).
- **Acceptance**: 30 s @ 48 kHz `Second` soundtrack (multiple cuts, tempo change, held note across cut, trailing silence) producing exact `1,440,000` frames, abortable via `AbortSignal` / `stop_token`, identical across Python (`uvx`), Node, Bun, and WebAssembly (WASM).

</DetailBox>
