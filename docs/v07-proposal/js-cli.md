# JS Packages and CLI (0.8+ Direction)

> [!NOTE]
> This page is the direction for work after 0.7. Nothing here is implemented, and nothing here is covered by the [compatibility promise](./README.md#compatibility-promise); names may change when the packages are built. The rules that 0.7 must already get right for it are listed under [what the core provides](#what-the-core-provides).

The target user writes code that produces a video, for example with Remotion, often with an AI agent writing that code, and needs a soundtrack that matches the cuts. They build scores programmatically in TypeScript (with ordinary loops, helpers and constants) or load MIDI, choose SoundFont presets and render exactly as many audio frames as the video is long, on a build machine with no audio device and no Python. The npm package `symusic` (targeting **Node.js, Bun, and WebAssembly**) and the `symusic` command line serve that path first; MIDI editing comes with them because it uses the same objects.

## First Example

```ts
import { readFile, writeFile } from "node:fs/promises";
import { Score, init } from "symusic";
import { downloadSoundfont } from "symusic/node";

const rate = 48000;

// Pure TS Score / Track / Note objects: synchronous, GC-managed, native JS reference semantics
const score = new Score({
  ttype: "second",
  tempos: [{ time: 0, qpm: 120 }],
  tracks: [{
    name: "Piano",
    program: 0,
    notes: [
      { time: 0, duration: 0.4, pitch: 60, velocity: 80 },
      { time: 1.5, duration: 0.3, pitch: 67, velocity: 90 },
    ],
  }],
});
score.tracks[0].notes[1].pitch += 1; // native in-place edit; no Score.free() needed

// Only native engines (MIDI/ABC I/O & FluidSynth synthesis) cross into N-API / WASM
const sm = await init();

// Reading & writing MIDI files: host reads/writes bytes (fs in Node/Bun, fetch in browser)
const loaded = sm.fromMidi(await readFile("piece.mid"), { strict: false });
loaded.tracks[0].notes[0].pitch += 2;
await writeFile("out.mid", sm.toMidi(loaded));

using synth = new sm.Synthesizer(await readFile(await downloadSoundfont()), { sampleRate: rate });
const audio = await synth.render(score, { sampleFrames: 30 * rate }); // exactly 30 s
await writeFile("music.wav", audio.toWav());
```

## What the Core Provides

The packages add no musical behaviour of their own: every rule that pure-TS Score/Track operations reproduce is specified once in [semantics.md](./semantics.md) and verified in CI by the shared `conformance/` test suite. 0.7 already fixes what the native N-API / WASM boundary needs:

- `Second` scores render directly, and every rule a binding reproduces is in [semantics.md](./semantics.md), backed by the shared conformance cases.
- [Rendering](./semantics.md#rendering) states the natural length, the exact length given by `sample_frames`, the block-boundary timing bound, the drum bank lock and GM preset fallback, cooperative `stop_token` cancellation, the error on negative times and the independence of renders.
- [Audio buffers](./semantics.md#audio-buffers-and-wav) state the sample layout and the WAV encodings, which need no dependency.
- `events_from_columns` and `EventColumns` validate and transfer bulk columns across the N-API / WASM boundary in one C++ core authority for MIDI/ABC I/O and synthesis.
- The `Synthesizer` copies and owns the SoundFont bytes it is given and separates its FluidSynth function table from `dlopen` ([SoundFont and Synthesizer](./cpp-boundaries.md)), so a host without a file system can pass bytes and WASM builds need neither `Threads` nor `dlopen`.
- Node and Bun link the C++ `ValueStorage` core directly via ABI-stable **Node-API (N-API v8+)** for MIDI/ABC wire codecs and FluidSynth synthesis, avoiding an extra C-FFI hop.

## Packages and Loading

- One package, `symusic`, ships ESM and TypeScript declarations. Prebuilt native N-API addons per `(os, arch, libc)` (including `linux-x64-musl` and `linux-arm64-musl` for Alpine/Docker video workers) and the base MIT WASM build are its `optionalDependencies` / internal dependencies, not packages users choose. Both **Node.js and Bun** load the same N-API `.node` addon natively. There is no CommonJS entry, so one process never holds two incompatible copies of the classes.
- `Score`, `Track`, and event classes (`Note`, `ControlChange`, `PitchBend`, `Tempo`, `TimeSignature`, `KeySignature`, `TextEvent`, `Pedal`) are **synchronous pure TypeScript classes** usable without calling `init()`.
- `await init({ backend })` loads the native/WASM engine backend for MIDI/ABC codecs and FluidSynth synthesis and returns a runtime (`sm.fromMidi`, `sm.toMidi`, `sm.Synthesizer`, etc.). `backend` is `"auto"` (the default), `"native"` or `"wasm"`. `"auto"` picks the native N-API build when one exists for the platform and WASM otherwise; a native build that exists for the platform but fails to load raises instead of falling back silently. `libfluidsynth` is loaded lazily when `new sm.Synthesizer(...)` is called, so MIDI I/O never fails `init()` on a machine without FluidSynth.
- Two runtimes may coexist in one process, which lets conformance tests run every case on both `"native"` and `"wasm"`. Because `Score` is a pure JS object, the same `Score` can be passed to either backend directly.
- `sm.backend`, `sm.version` and `sm.capabilities` report what was loaded. The backend never changes the result of an operation; `capabilities` says which operations it offers.
- The engine takes and returns bytes (`Uint8Array`), never paths, URLs or `fetch`. Server/CLI code reads files with `node:fs/promises`. `symusic/node` uses only `node:fs/promises`, `node:path`, `node:os`, standard `fetch` and WebCrypto (`crypto.subtle`) to provide `downloadSoundfont()`, which caches and SHA-384-verifies presets from [`assets/soundfonts.json`](./cpp-boundaries.md) identically in **Node and Bun**; in a browser, the caller fetches the bytes directly.

## Object Model

Node, Bun and WASM share one idiomatic JavaScript object model. Because JS `Array.prototype.push` is strictly **pass-by-reference** for objects, JS lacks deterministic destructors (`FinalizationRegistry` runs unpredictably), and even targeting WebAssembly 3.0 GC a C++20 core still runs in linear memory without finalizers ([`pyvec`](./cpp-boundaries.md)), JS keeps `Score`, `Track`, and events as **native TypeScript classes and JS arrays**—matching Go's split where data lives natively in the host language and native C++/WASM engines sit strictly at the MIDI/ABC/FluidSynth boundary:

- **`Score`, `Track`, and events are ordinary GC-managed JS objects.** No `using score`, no `score.free()`, and no `DISPOSED` errors on scores, tracks, or note lists. `score.tracks[1].notes[2].pitch += 1` mutates in place natively; `const n = new Note(...); track.notes.push(n); n.pitch = 64;` preserves object identity; `notes.sort()` keeps existing `Note` references bound to the same note; `notes.filter(pred)` returns a new array sharing the selected `Note` references (matching Python `filtered()`). Constructors and property setters enforce every domain invariant from [semantics.md](./semantics.md) (`0..127`, integer `Tick`, no NaN/Inf).
- **Only `Synthesizer` holds a native/WASM engine handle.** Release it with `using` (`Symbol.dispose`) or `dispose()` (`sm.dispose()` releases any remaining runtimes/synthesizers). A `FinalizationRegistry` frees forgotten synthesizers as a backstop, not as the contract (WASM linear memory does not shrink page-by-page; Wasm 3.0 multi-memory can isolate transient allocations such as SoundFont buffers when needed). Calling `render()` on a disposed `Synthesizer` raises with code `DISPOSED`.
- **Straightforward `Score`/`Track` operations run directly in TypeScript** (`start`, `end`, `isEmpty`, `noteCount`, `trackCount`, `pedals`, `sort`, `shiftTime`, `shiftPitch`, `shiftVelocity`, `clip`, `adjustTime`, `to`, `resample`, `beats`, `downbeats`, `pianoroll`) with zero FFI overhead, verified byte-for-byte / rule-for-rule against the shared `conformance/` test suite in CI.
- **Native N-API / WASM boundary handles heavy codecs & synthesis.** `fromMidi` / `toMidi` (`minimidi` + `ScoreBuilder`) and `Synthesizer.render()` (`FluidSynth`) pack/unpack event lists as bulk `EventColumns` `TypedArray`s in a single boundary crossing (core `symusic` ships zero GPL `abcmidi` binaries).
- **Bulk column helpers match Python's `to_numpy` / `from_numpy`.** `notes.toColumns()` exports typed arrays (`Int32Array` for `Tick` times, `Float32Array` for `Quarter`/`Second` times, `Int8Array` for `pitch`/`velocity`/`fifths`), and `EventList.fromColumns(kind, columns, { ttype })` builds validated event lists from typed arrays for numeric/WebGL/ML pipelines.
- **Audio and pianorolls are ordinary JS memory.** `AudioBuffer` (`sampleRate`, `channels`, `sampleFrames`, interleaved `Float32Array`) and `pianoroll()` (`modes`, `pitchRange`, `shape`, row-major `Uint8Array`) own JS typed arrays directly and need no `dispose()`.

Domain mutators (`shiftTime`, `shiftPitch`, `shiftVelocity`) return `undefined` and transforms (`clip`, `adjustTime`, `to`, `resample`) return fresh objects; list container methods follow standard JS `Array` conventions (`push` returns the new length, `pop` returns the removed item, `splice` returns removed items, `sort` sorts in place and returns the array). Copies, value equality and alias preservation follow [copies and references](./semantics.md#copies-and-references).

## Names and Numbers

Names follow JS conventions; the meaning stays the Python one.

| Python | JS |
|---|---|
| `Score.from_midi(data)`, `score.to_midi()` | `sm.fromMidi(bytes)`, `sm.toMidi(score)` |
| `Score.read_midi(path)` | `sm.fromMidi(await readFile(path))`; the core takes no paths |
| `shift_time`, `shift_pitch`, `adjust_time` | `shiftTime`, `shiftPitch`, `adjustTime` |
| `is_empty()`, `note_count()` | `isEmpty()`, `noteCount()` |
| `filtered(pred)` | `filter(pred)`, returning a JS `Array` sharing the selected event/track objects |
| `copy()` (deep) | `clone()` |
| `to_numpy()`, `EventList.from_numpy(...)` | `notes.toColumns()`, `EventList.fromColumns(...)` |
| `pianoroll(...)` | `pianoroll(...)` returning `{ modes, pitchRange, shape, data: Uint8Array }` |
| `ttype=Second` | `ttype: "second"`, typed as `"tick" \| "quarter" \| "second"` |
| Keyword arguments | One options object in `lowerCamelCase`: `clip(start, end, { tail: "cut" })`, `render(score, { sampleFrames })` |
| `download_soundfont()` | `downloadSoundfont()` in `symusic/node` |

`ttype` keeps its name as the domain term across bindings. A string union fits TypeScript narrowing and rejects unknown strings at run time.

Numbers follow [numeric input](./semantics.md#numeric-input). A `Tick` time is a JS `number` that must be an integer within `i32`; a fraction, `NaN` or out-of-range value raises `TypeError` or `RangeError` without bitwise coercion. A `boolean` is not a number. A JS `number` is `f64`, so storing a `Quarter` or `Second` time rounds to `f32` (`Math.fround`), as in Python.

## Errors

Errors are built-in JS classes (or `DOMException` for `AbortError`) with a stable `code`; tests compare codes, never messages.

| Semantics | JS class | `code` |
|---|---|---|
| Wrong type | `TypeError` | `TYPE` |
| Value out of range (`ValueError`) | `RangeError` | `RANGE` |
| Value beyond the stored type (`OverflowError`) | `RangeError` | `OVERFLOW` |
| Malformed MIDI | `SyntaxError` | `PARSE` |
| File or network failure (`symusic/node` & CLI) | `Error`, with the system error as `cause` | `IO` |
| Missing capability (no synthesis in this backend, no ABC tool) | `Error` | `UNSUPPORTED` |
| Disposed `Synthesizer` handle | `Error` | `DISPOSED` |
| Cancelled render (`AbortSignal`) | `DOMException` (`name: "AbortError"`) | `ABORT_ERR` |

## Rendering

`await synth.render(score, options)` takes `channels`, `sampleFrames` and `tailSeconds` with the meaning of [rendering](./semantics.md#rendering), plus `signal` (`AbortSignal`).

- **Native backend (Node & Bun):** Snapshots `score` synchronously on the JS thread and runs C++ `Synthesizer::render` directly on a background OS thread via N-API `napi_create_async_work` — keeping the JS event loop responsive with zero JS Worker startup or SoundFont duplication.
- **WASM backend:** Runs single-threaded WASM inside a persistent Worker owned by `Synthesizer` (requiring no `SharedArrayBuffer` or `COOP`/`COEP` headers) so repeated renders reuse the compiled module and SoundFont bytes. Browser synthesis supplies FluidSynth exports from a separate optional LGPL `fluidsynth.wasm` module into `Synthesizer::Backend`, keeping the base WASM package pure MIT and small.
- **Cancellation:** Triggering `signal` sets the C++ `RenderOptions::stop_token`, stopping at the next 64-frame block boundary and rejecting with `AbortError` while leaving `score` and `synth` intact. *(Note for single-threaded WASM Workers: mid-render abort requires either yielding back to the Worker event loop periodically between render chunks so incoming cancel messages can be processed, or polling an optional `SharedArrayBuffer` atomic flag when `COOP`/`COEP` is available; a single uninterrupted synchronous WASM render call only observes cancellation upon returning.)*
- `audio.toWav({ encoding })` returns WAV bytes as a `Uint8Array`.
- Node, Bun and WASM share the exact scheduling and GM preset fallback rules; PCM is compared within a tolerance across platforms and FluidSynth builds.
- Render once in a build step or worker and hand the audio file to the video tool; cache keys combine score MIDI/content digest, SoundFont SHA-384, render settings and symusic version.

## Video Time

A soundtrack for video keeps a `Second` score as its time truth. Its `Quarter` reading follows from the tempo map ([converting between units](./semantics.md#converting-between-units)): changing the tempo in a `Second` score keeps every cut in place and changes how it reads in quarters.

The core has no video-frame unit. A package helper converts video frames to audio sample frames for rational frame rate `p/q` (`30/1`, NTSC `30000/1001`) in exact integer arithmetic, rounded half away from zero:

```text
sample_frame(f) = round(f × q × sample_rate / p)
```

At `30000/1001` fps and 48 kHz, 900 video frames give `1,441,440` sample frames without per-frame float drift. Point and batch `convertTime` / `convertTimes` wrap the core's `convert_time` / `convert_times` without copying the score.

## Command Line

The `symusic` CLI rolls out in two stages as **thin host-language dispatch shells** over each ecosystem's native `symusic` binding — **not** as a standalone native C++ executable — under one shared specification (identical subcommands, flags, exit codes, `--json` `schemaVersion`, stream rules, and atomic writes, verified by one shared black-box `conformance/cli/` suite):

- **0.7 Minimal AI-Native CLI (PyPI, `click`):** Ships directly in 0.7 as `[project.scripts] symusic = "symusic._cli:main"` using **`click`** (BSD-3, ~300 KB, zero `rich` / ANSI color bloat — clean plain-text and `--json` for AI agents; lazily imported only inside `_cli` so `import symusic` has zero startup overhead). Inspired by `agent-browser`, 0.7 bundles the version-matched `skills/symusic/` inside the wheel so any coding agent can fetch exact 0.7 API guidance offline without hallucinating 0.6 patterns:
  - `symusic skill show` — print the bundled 0.7 `SKILL.md` to `stdout`
  - `symusic skill path` — print the installed `skills/symusic/` directory path
  - `symusic skill install [--target agents|claude|codex|cursor|project] [--global]` — install the version-matched skill into `.agents/skills/symusic/` or the chosen agent directory
  - `symusic version [--json]` — print version, available optional backends (`fluidsynth`, `prestosynth`, `abc`), and `c_score_abi.h` include path (`symusic.get_include()`)
- **0.8+ Full MIDI & Soundtrack CLI — PyPI (`symusic`)**: Extends the exact same `click` app (`symusic._cli:main`, ~200–300 lines of thin dispatch + stdlib `urllib.request`) over the pure-MIT wheel. Recommended global CLI setup: `uv tool install "symusic[all]"` (after which plain `symusic ...` and `uvx symusic ...` reuse that environment with zero flags, 100% honoring user PyPI mirrors/proxies). Inside a project declaring `symusic[fluidsynth]`/`symusic[abc]`/`symusic[all]`, `uv run symusic ...` runs with zero flags; cold one-shot invocations run MIT commands (`skill`, `version`, `info`, `clip`, `validate`) via `uvx symusic ...` or full commands via `uvx --from "symusic[all]" symusic render ...`.
- **0.8+ Full MIDI & Soundtrack CLI — npm (`symusic` + optional `@symusic/all`)**: `bin.symusic` (`bindings/js/src/cli.ts`), a ~200–300 line zero-dependency shell using Node/Bun built-ins (`node:util.parseArgs`, global `fetch()`, `node:wasi`) over the pure-MIT JS/N-API package (including `symusic skill` parity) — needing no Python for Node, Bun, and Remotion workflows. `symusic` declares `@symusic/fluidsynth` and `@symusic/abc` as optional peer dependencies (`peerDependenciesMeta.*.optional = true`, so `npm i symusic` stays 100% pure MIT without installing them while remaining strict-`pnpm` compatible). A 1 KB convenience meta-package **`@symusic/all`** (depending on `symusic`, `@symusic/fluidsynth`, `@symusic/abc` and forwarding `bin.symusic`) mirrors Python's `symusic[all]`: **`npm i -g @symusic/all`** / **`pnpm add -g @symusic/all`** / **`bun add -g @symusic/all`** links `symusic` onto global `PATH` in one self-contained graph, **`npm i @symusic/all`** installs everything cleanly in a project (don't list both `symusic` and `@symusic/all` directly in the same `package.json`), and cold one-shot runs work via **`npx @symusic/all render ...`** (100% honoring `.npmrc` mirrors/proxies). Cold pure-MIT commands run directly via `npx symusic skill|info|clip|validate ...`.
- **Why thin host shells + native package managers (no standalone C++ CLI binary, no `-cli` suffix, no custom binary CDN):** Keeping optional/copyleft backends strictly inside PyPI/npm packages respects user mirrors, corporate registries, proxies, and lockfiles while keeping default `symusic` 100% pure MIT (~1–2 MB) and avoiding a `-cli` package suffix or a second `symusic-core` library name. Host shells discover installed packages natively (plus auto-detect system `PATH` tools like `brew`/`apt` `libfluidsynth` or `abc2midi`), reuse host HTTPS/TLS for `soundfont download` (keeping C++ Core `libcurl`-free), avoid duplicating compiled binaries inside wheels/npm packages, and keep all musical algorithms and structured `info`/`validate` diagnostics in the library layer locked together by `conformance/cli/`.

0.7 ships the AI-Native skill commands (`symusic skill show|path|install`, `symusic version --json`); 0.8 adds the full MIDI and soundtrack workflow:

```sh
# 0.7 (AI-Native skill distribution, ships in pure-MIT wheel via click)
symusic skill show
symusic skill install --target agents
symusic version --json

# 0.8+ (Full MIDI & soundtrack workflow across PyPI & npm)
symusic info input.mid --json
symusic validate input.mid
symusic render input.mid --soundfont gm.sf3 --sample-rate 48000 --sample-frames 1440000 -o music.wav
symusic clip input.mid --start 0 --end 30 --unit second -o cut.mid
symusic soundfont download musescore_general_sf3
symusic soundfont presets gm.sf3 --json
```

`resample` and `transpose` follow as single-operation commands. Because GPL-2.0-or-later ABC (`packages/symusic-abc/`) and LGPL FluidSynth (`packages/symusic-fluidsynth/`) are packaged separately, default `symusic` installs across both PyPI and npm stay **100% pure MIT**; when a required optional backend is missing (neither installed as a package nor found on system `PATH`), the CLI exits with code `5` (`UNSUPPORTED`) and prints a copy-pasteable one-line install/run command for the current ecosystem (`uv tool install "symusic[all]"` / `uvx --from "symusic[all]" symusic ...` on Python; `npm i -g @symusic/all` / `npx @symusic/all ...` on npm).

| Contract | Rule |
|---|---|
| Streams | `-` means stdin or stdout, and then `--input-format` or `--output-format` is required. stdout carries only the result; warnings and diagnostics go to stderr. |
| Agent-safe output | **Zero fast-refresh progress bars, spinners, or ANSI `\r` redraws** (drops `pySmartDL` in 0.7; no `tqdm`/`rich` bars). Long operations such as `soundfont download` emit at most concise single-line milestone logs to `stderr` (never flooding an AI agent's context window). |
| Formats | A file's format comes from its extension, and an explicit flag wins. A stream's format is never guessed. |
| Overwriting | An existing output file is an error unless `--force` is given. Output goes to a temporary file in the target directory, renamed on success. |
| In place | Every writing command requires `-o`. A later `--in-place` gets its own definition. |
| Time | Options that take times take `--unit` (`tick`, `quarter`, `second`), defaulting to the input score's `ttype` (`tick` for MIDI). Tick values use the input score's `tpq`; a quarter is a quarter note, not a beat of the time signature. |
| Strictness | `strict` keeps the library's meaning and default; `--no-strict` clamps channel data bytes above 127. `validate` reports and never repairs. |
| Validation | `validate` checks that the input decodes into a valid `Score` and satisfies render preconditions (`<= 256` note-bearing tracks, no negative event times, valid WAV/frame bounds, plus preset fallback diagnostics when `--soundfont` is passed), alongside raw-SMF wire reporting backed by `minimidi::MidiFile`. |
| SoundFonts | `render` never downloads. It takes `--soundfont`; `soundfont download` is the explicit step. |
| Length | `--sample-frames` gives the exact length; without it, the natural length and `--tail-seconds` apply. |
| JSON output | `--json` output on `info`, `validate` and `soundfont presets` has `schemaVersion` and fixed fields; new fields may be added. With `--json`, errors on stderr are JSON objects with `code` and `message`. |

| Exit code | Meaning |
|---|---|
| 0 | Success |
| 1 | Unclassified failure, a bug to report |
| 2 | Usage: unknown option, missing `-o`, output exists without `--force` |
| 3 | Invalid input data: parse errors, out-of-range fields |
| 4 | I/O: missing input, permissions, disk full |
| 5 | Missing capability or resource: no SoundFont, no synthesis in this backend, no ABC tool |

## Acceptance for the First Release

One soundtrack case, run on Node and Bun without an audio device and without Python, and on WASM where synthesis is enabled:

- 30 s at 48 kHz built in `Second` coordinates, with several cuts, one tempo change, a note held across a cut and silence at the end.
- The output has exactly `1,440,000` sample frames, and every onset is within the block bound of [rendering](./semantics.md#rendering).
- `Second` and `Quarter` checks of the cuts use the same tempo map.
- Rendering twice gives the same output, and aborting an in-flight render via `AbortSignal` rejects with `AbortError` at the next block boundary without leaking state.
- Node, Bun and WASM give the same objects, MIDI round-trip, and render results for the same input and edits.

## Open Questions

- **Whether a standalone Score JSON format is worth shipping.** In code-generated video workflows, AI agents already write executable TypeScript or Python against `Score` using loops, variables and helper functions, whereas whether models can reliably author and maintain flat JSON arrays of raw note events is unproven. Score JSON is therefore **not** committed for 0.8. If empirical testing later justifies a text score interchange format, it must be cross-language (`snake_case` derived from C++ `detail::event_fields` as a single validation authority, carrying top-level `tpq` and canonical integer `mspq` for lossless MIDI round-tripping) rather than a JS-only schema.
- **Stems, streaming PCM, real-time playback and framework-specific video adapters** come later and must not change `Score` or the rendering rules. Stems are not promised to sum bit-exactly to the full mix, since polyphony limits and effects are shared.
