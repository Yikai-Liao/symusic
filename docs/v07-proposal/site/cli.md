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
- **0.8+ host CLIs.** Python extends `symusic._cli:main`. The npm entry point `bindings/js/src/cli.ts` uses the TypeScript/Wasm API on Node.js and Bun. Both delegate musical operations and diagnostics to the library. The shared `conformance/cli/` suite checks commands, flags, exit codes `0–5` and the JSON `schemaVersion`.
- **Installation.** The MIT `symusic` npm package bundles MIDI. `@symusic/abc` and `@symusic/fluidsynth` are optional peers that ship their own Wasm binaries. Projects importing `symusic` declare it and the companions they use as direct dependencies. CLI users can install `npm i -g @symusic/all` or run `npx @symusic/all render ...` once. The base CLI runs as `npx symusic info ...`. Python supports `uv tool install "symusic[all]"` or `uvx --from "symusic[all]" symusic ...` and keeps the loader rules of its native companions. Both CLIs use the configured package registry. A missing capability exits with code `5` and prints an install command.
- **Streams, agent-safe logs & writes**: `stdout` carries only results, diagnostics go to `stderr`; **zero fast-refresh progress bars, spinners, or ANSI `\r` redraws** (`pySmartDL` is removed in 0.7; `download_soundfont` / CLI emit at most concise single-line milestone logs to `stderr` so AI agent context windows stay clean); `-` requires explicit `--input-format` / `--output-format`; writing commands require `-o`, refuse overwriting without `--force`, and write to a temp file in the target dir before atomic rename.
- **Video frame alignment.** At `30000/1001` fps and 48 kHz, 900 video frames give exactly `1,441,440` sample frames. The TS helper converts integer operands to `bigint` before computing `round(f × q × sample_rate / p)`. It checks the rounded value before returning a `number`.
- **Acceptance.** The 30 s soundtrack case at 48 kHz includes cuts, a tempo change, a held note and trailing silence. Python and the Wasm renderer on Node.js, Bun and browsers must produce exactly `1,440,000` frames, match the PCM tolerance and support cancellation (`stop_token` / `AbortSignal`).

</DetailBox>
