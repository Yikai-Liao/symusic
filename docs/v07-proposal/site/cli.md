---
title: CLI (0.8+)
---

<TrackBanner
  track="CLI"
  version="0.8+ · npx / bunx symusic"
  versionTone="amber"
  title="symusic Command-Line Interface (CLI)"
  summary="Ships in npm symusic over the JavaScript / Node-API (N-API) runtime (no Python required) for code-generated video soundtracks and offline MIDI workflows."
/>

<CliWorkbench />

<DetailBox title="Stream Rules, Video Frame Math & First-Release Acceptance">

- **Streams & writes**: `stdout` carries only results, diagnostics go to `stderr`; `-` requires explicit `--input-format` / `--output-format`; writing commands require `-o`, refuse overwriting without `--force`, and write to a temp file in the target dir before atomic rename.
- **Video frame alignment**: Exact integer `round(f * q * sample_rate / p)` for rational frames per second (fps) `p/q` (900 National Television System Committee (NTSC) `30000/1001` frames @ 48 kHz = exact `1,441,440` sample frames).
- **Acceptance**: 30 s @ 48 kHz `Second` soundtrack (multiple cuts, tempo change, held note across cut, trailing silence) producing exact `1,440,000` frames, abortable via `AbortSignal`, identical on Node, Bun, and WebAssembly (WASM).

</DetailBox>
