---
title: CLI (0.8+)
---

<TrackBanner
  track="CLI"
  version="0.8+ · uvx / npx / bunx symusic"
  versionTone="amber"
  title="symusic Command-Line Interface (CLI)"
  summary="Ships on both PyPI (uvx symusic via [project.scripts] over the pure-MIT Python wheel; opt into FluidSynth/ABC via uvx --with symusic-fluidsynth / symusic-abc) and npm (npx / bunx symusic over JavaScript / Node-API (N-API), no Python required) under one shared CLI contract."
/>

<CliWorkbench />

<DetailBox title="Why Thin Host Shells (PyPI & npm), Stream Rules, Video Frame Math & Acceptance">

- **Dual thin host shells (not a standalone C++ CLI binary)**: Both PyPI (`symusic._cli:main`, ~200–300 lines of stdlib `argparse` + `urllib`) and npm (`bindings/js/src/cli.ts`, ~200–300 lines of built-in `node:util.parseArgs` + `fetch`) are **zero-logic dispatch shells** over each ecosystem's native `symusic` binding, locked together by one black-box `conformance/cli/` suite (identical subcommands, flags, exit codes `0–5`, `--json` `schemaVersion`). Because optional/copyleft backends (`packages/{symusic-fluidsynth,prestosynth,symusic-abc}/`) are managed by `pip`/`uv` and `npm`/`pnpm`, host shells discover installed extras natively (`pip install "symusic[abc]"`, `uvx --with symusic-fluidsynth`, `npm i @symusic/fluidsynth`, and 188 KB WASI `.wasm` ABC on Node/Bun), reuse host HTTPS/TLS for `soundfont download` (keeping C++ Core `libcurl`-free), and avoid duplicating native binaries inside wheels and npm packages. All musical algorithms and structured `info`/`validate` diagnostics live in the library layer.
- **Streams & writes**: `stdout` carries only results, diagnostics go to `stderr`; `-` requires explicit `--input-format` / `--output-format`; writing commands require `-o`, refuse overwriting without `--force`, and write to a temp file in the target dir before atomic rename.
- **Video frame alignment**: Exact integer `round(f * q * sample_rate / p)` for rational frames per second (fps) `p/q` (900 National Television System Committee (NTSC) `30000/1001` frames @ 48 kHz = exact `1,441,440` sample frames).
- **Acceptance**: 30 s @ 48 kHz `Second` soundtrack (multiple cuts, tempo change, held note across cut, trailing silence) producing exact `1,440,000` frames, abortable via `AbortSignal` / `stop_token`, identical across Python (`uvx`), Node, Bun, and WebAssembly (WASM).

</DetailBox>
