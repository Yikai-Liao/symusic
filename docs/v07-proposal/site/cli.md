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

<DetailBox title="Dual Distribution (PyPI & npm), Stream Rules, Video Frame Math & Acceptance">

- **PyPI (`uvx`) & npm (`npx` / `bunx`) parity**: Both channels share identical subcommands, flags, exit codes (`0–5`), `--json` `schemaVersion`, and conformance tests. Both default distributions stay **100% pure MIT** (synth backends and ABC live in separately packaged `packages/{symusic-fluidsynth,prestosynth,symusic-abc}/`; pass `uvx --with symusic-fluidsynth symusic render ...` or `uvx --with symusic-abc symusic ...`, while JS/Node can use unmodified `abcmidi` compiled to 188 KB WASI `.wasm` with zero extra runtime).
- **Streams & writes**: `stdout` carries only results, diagnostics go to `stderr`; `-` requires explicit `--input-format` / `--output-format`; writing commands require `-o`, refuse overwriting without `--force`, and write to a temp file in the target dir before atomic rename.
- **Video frame alignment**: Exact integer `round(f * q * sample_rate / p)` for rational frames per second (fps) `p/q` (900 National Television System Committee (NTSC) `30000/1001` frames @ 48 kHz = exact `1,441,440` sample frames).
- **Acceptance**: 30 s @ 48 kHz `Second` soundtrack (multiple cuts, tempo change, held note across cut, trailing silence) producing exact `1,440,000` frames, abortable via `AbortSignal` / `stop_token`, identical across Python (`uvx`), Node, Bun, and WebAssembly (WASM).

</DetailBox>
