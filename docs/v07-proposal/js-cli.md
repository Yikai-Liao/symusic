# JavaScript Packages and CLI

> [!NOTE]
> **0.7 vs 0.8+ Scope:** Only the minimal Python skill CLI (`symusic skill show|path|install`, `symusic version [--json]`) ships and freezes in 0.7. The TypeScript/Wasm JavaScript package and the full MIDI/soundtrack CLI are **open 0.8+ design directions** and are **NOT frozen** by 0.7—0.7 freezes only [semantics.md](./semantics.md), frozen `v1` `include/symusic/c_score_abi.h`, and the 0.7 CLI contract below.

The target user writes code that produces a video, for example with Remotion, often with an AI agent writing that code, and needs a soundtrack that matches the cuts. They build scores programmatically in TypeScript (with ordinary loops, helpers and constants) or load MIDI, choose SoundFont presets and render exactly as many audio frames as the video is long, on a build machine with no audio device and no Python. The npm package `symusic` (for Node.js, Bun and browsers) and the `symusic` command line serve that path first; MIDI editing comes with them because it uses the same objects.

## First Example

Install `symusic` and the optional `@symusic/fluidsynth` package for this Node.js or Bun example.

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

// Load the MIDI Wasm module. Score construction and editing run in TypeScript.
const sm = await init();

// Reading & writing MIDI files: host reads/writes bytes (fs in Node/Bun, fetch in browser)
const loaded = sm.fromMidi(await readFile("piece.mid"), { overflow: "clamp" });
loaded.tracks[0].notes[0].pitch += 2;
await writeFile("out.mid", sm.toMidi(loaded));

using synth = new sm.Synthesizer(await readFile(await downloadSoundfont()), { sampleRate: rate });
const audio = await synth.render(score, { sampleFrames: 30 * rate }); // exactly 30 s
await writeFile("music.wav", audio.toWav());
```

## What the Core Provides

The TypeScript binding follows the musical rules in [semantics.md](./semantics.md). Node.js, Bun and browser tests use the same `conformance/` cases as the C++ core.

- `Second` scores render directly, and every rule a binding reproduces is in [semantics.md](./semantics.md), backed by the shared conformance cases.
- [Rendering](./semantics.md#rendering) states the CC64-aware natural length, the exact length given by `sample_frames`, the block-boundary timing bound, the drum bank lock and GM preset fallback, the MIDI same-time event order, the error on negative times and the independence of renders.
- [Audio buffers](./semantics.md#audio-buffers-and-wav) state the sample layout and the WAV encodings, which need no dependency.
- `events_from_columns` and `EventColumns` implement bulk column conversion in the C++ core. The JS binding can also write event records directly into the consuming Wasm module's memory.
- The `Synthesizer` copies and owns the SoundFont bytes it is given and separates its FluidSynth function table from `dlopen` ([SoundFont and Synthesizer](./cpp-boundaries.md)), so a host without a file system can pass bytes and WASM builds need neither `Threads` nor `dlopen`.
- The npm package compiles the C++ MIDI codec to WebAssembly. Node.js, Bun and browsers use the same Wasm binary.

## Packages and Loading

- `symusic` ships ESM, TypeScript declarations and the MIT MIDI Wasm module in one npm package for all supported hosts. The public `Score`, `Track` and event classes work synchronously in JavaScript as soon as the package is imported.
- `await init()` instantiates the bundled MIDI module and returns the runtime. `sm.version` identifies the package and `sm.capabilities` reports the operations available in that runtime. Each instance owns its Wasm memory.
- `@symusic/abc` supplies the ABC converters compiled to WASI and the host imports they need to work on bytes in Node.js, Bun and browsers. `@symusic/fluidsynth` supplies the optional FluidSynth Wasm renderer. MIDI I/O works with the base package alone. Requesting an operation whose companion is missing raises `UNSUPPORTED`.
- The engine takes and returns bytes (`Uint8Array`), never paths, URLs or `fetch`. Server/CLI code reads files with `node:fs/promises`. `symusic/node` uses only `node:fs/promises`, `node:path`, `node:os`, standard `fetch` and WebCrypto (`crypto.subtle`) to provide `downloadSoundfont()`, which caches and SHA-384-verifies presets from [`assets/soundfonts.json`](./cpp-boundaries.md) identically in **Node and Bun**; in a browser, the caller fetches the bytes directly.

## Object Model

Node.js, Bun and browsers share a TypeScript object model. Scores, tracks and events live in the JS heap. Compiled codecs and the renderer use Wasm linear memory.

- **`Score`, `Track`, and events are ordinary GC-managed JS objects.** No `using score`, no `score.free()`, and no `DISPOSED` errors on scores, tracks, or note lists. `score.tracks[1].notes[2].pitch += 1` mutates in place natively; `const n = new Note(...); track.notes.push(n); n.pitch = 64;` preserves object identity; `notes.sort()` keeps existing `Note` references bound to the same note; `notes.filter(pred)` returns a new array sharing the selected `Note` references (matching Python `filtered()`). Constructors and property setters enforce every domain invariant from [semantics.md](./semantics.md) (`0..127`, integer `Tick`, no NaN/Inf).
- **`Synthesizer` owns its rendering Worker and Wasm resources.** Release it with `using` (`Symbol.dispose`) or `dispose()`. `sm.dispose()` releases the runtime and its remaining synthesizers. Calling `render()` on a disposed synthesizer raises `DISPOSED`.
- **Straightforward `Score`/`Track` operations run directly in TypeScript** (`start`, `end`, `isEmpty`, `noteCount`, `trackCount`, `pedals`, `sort`, `shiftTime`, `shiftPitch`, `shiftVelocity`, `clip`, `adjustTime`, `to`, `resample`, `beats`, `downbeats`, `pianoroll`) with zero FFI overhead, verified byte-for-byte / rule-for-rule against the shared `conformance/` test suite in CI.
- **MIDI I/O and rendering operate on batches of events.** `sm.fromMidi(bytes)` returns ordinary TS objects. `sm.toMidi(score)` and `synth.render(score, options)` take snapshots of those objects. [Score interchange with Wasm](#score-interchange-with-wasm) describes the memory layout.
- **Bulk column helpers match Python's `to_numpy` / `from_numpy`.** `notes.toColumns()` exports typed arrays (`Int32Array` for `Tick` times, `Float32Array` for `Quarter`/`Second` times, `Int8Array` for `pitch`/`velocity`/`fifths`), and `EventList.fromColumns(kind, columns, { ttype })` builds validated event lists from typed arrays for numeric/WebGL/ML pipelines.
- **Audio and pianorolls are ordinary JS memory.** `PcmBuffer` (avoiding collision with the browser Web Audio API global `AudioBuffer`; exposes `sampleRate`, `channels`, `sampleFrames`, interleaved `Float32Array`, `toWav()`) and `pianoroll()` (`modes`, `pitchRange`, `shape`, row-major `Uint8Array`) own JS typed arrays directly and need no `dispose()`.

Domain mutators (`shiftTime`, `shiftPitch`, `shiftVelocity`) return `undefined` and transforms (`clip`, `adjustTime`, `to`, `resample`) return fresh objects; list container methods follow standard JS `Array` conventions (`push` returns the new length, `pop` returns the removed item, `splice` returns removed items, `sort` sorts in place and returns the array). Copies, value equality and alias preservation follow [copies and references](./semantics.md#copies-and-references).

### Score interchange with Wasm

JS callers and plugins exchange `Score` objects or typed event columns. When a Wasm function accepts `const SymusicCScore*`, the binding can pack JS events directly into records in that module's memory (12 bytes per note). A consumer in the same memory can borrow these records for the lifetime of the export. Importing them into a mutable C++ score with `score_from_c_score` makes an independent copy.

A `SymusicCScore*` is an offset into a particular Wasm memory. Use the layout compiled for that target and derive JS views from its `memory.buffer`. Recreate views after ordinary non-shared memory grows. Across independent modules or Workers, transfer event data and build the descriptors in the destination. Calling an owned score's `release` uses the producer's runtime. Modules linked to share memory and a compatible function table can use the C ABI directly. See the [C99 ownership contract](./cpp-engineering.md#lifetime--validation-contract).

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

Numbers follow [numeric input](./semantics.md#numeric-input). A JS `number` represents every `i32` and `u32` exactly. `Tick` times use signed `i32`. Constructors and setters check `Number.isSafeInteger(value)` and the field's range before narrowing to a typed array or a Wasm argument. For `Tick`, `1` and `1.0` are the same valid value, fractions and booleans raise `TYPE`, and an integer outside `i32` raises `OVERFLOW`. Bulk imports validate the values present in each column. Writing `value | 0` or assigning to `Int32Array` before validation can wrap an out-of-range integer. `Quarter` and `Second` round to `f32` with `Math.fround`.

Use `bigint` at a JS boundary that exposes the full range of an `i64` or `u64`, such as a raw SMF event's absolute tick if exposed. Read unsigned Wasm memory fields with unsigned accessors (`DataView.getUint32` or `getBigUint64`, little-endian), and normalize unsigned Wasm export return values explicitly (`>>> 0` for `u32`, `BigInt.asUintN(64, v)` for `u64`, since Wasm returns signed `i32`/`i64` to JS). Convert a `bigint` to `number` only after checking the destination range. Public `Score` tick fields use `number`.

## Errors

Errors are built-in JS classes with a stable `code` property—except cancellation, which uses standard `DOMException` (`err.name === "AbortError"`; never assign a string to `DOMException.code`, which is a read-only numeric WebIDL getter). Tests compare `err.code` (or `err.name === "AbortError"` for cancellation), never messages.

| Semantics | JS class | Match criterion |
|---|---|---|
| Wrong type | `TypeError` | `err.code === "TYPE"` |
| Value out of range (`ValueError`) | `RangeError` | `err.code === "RANGE"` |
| Value beyond the stored type (`OverflowError`) | `RangeError` | `err.code === "OVERFLOW"` |
| Malformed MIDI | `SyntaxError` | `err.code === "PARSE"` |
| File or network failure (`symusic/node` & CLI) | `Error`, with the system error as `cause` | `err.code === "IO"` |
| Missing optional Wasm renderer or ABC converter | `Error` | `err.code === "UNSUPPORTED"` |
| Disposed `Synthesizer` handle | `Error` | `err.code === "DISPOSED"` |
| Cancelled render (`AbortSignal`) | `DOMException` | `err.name === "AbortError"` |

## Rendering

`await synth.render(score, options)` takes `channels`, `sampleFrames` and `tailSeconds` with the meaning of [rendering](./semantics.md#rendering), plus `signal` (`AbortSignal`).

- **Rendering Worker.** On each host, `Synthesizer` owns a persistent Worker that loads the optional FluidSynth Wasm module and reuses its SoundFont. `render()` snapshots the score before returning its promise. It transfers owned event buffers to the Worker, which builds the score descriptors in the renderer's memory. Later edits to the JS objects leave the in-flight render intact.
- **Cancellation.** The Worker renders in chunks and yields to receive abort messages. After observing an abort it stops at the next 64-frame block boundary and rejects with `AbortError`. Hosts with shared memory may poll an atomic flag at block boundaries. The message-based path works with ordinary memory.
- `audio.toWav({ encoding })` returns WAV bytes as a `Uint8Array`.
- Node.js, Bun and browsers use the same scheduling and GM preset fallback rules. The conformance cases compare PCM within the existing tolerance.
- Render once in a build step or worker and hand the audio file to the video tool; cache keys combine score MIDI/content digest, SoundFont SHA-384, render settings and symusic version.

## Video Time

A soundtrack for video keeps a `Second` score as its time truth. Its `Quarter` reading follows from the tempo map ([converting between units](./semantics.md#converting-between-units)): changing the tempo in a `Second` score keeps every cut in place and changes how it reads in quarters.

The core has no video-frame unit. A package helper converts video frames to audio sample frames for rational frame rate `p/q` (`30/1`, NTSC `30000/1001`) in exact integer arithmetic, rounded half away from zero:

```text
sample_frame(f) = round(f × q × sample_rate / p)
```

At `30000/1001` fps and 48 kHz, 900 video frames give `1,441,440` sample frames. For `number` inputs, check `Number.isSafeInteger` on each operand. Convert the operands to `bigint` before multiplying and rounding the rational result. A helper returning `number` checks the rounded result against the safe integer range first. Point and batch `convertTime` / `convertTimes` use the core's `convert_time` / `convert_times` rules.

## Command Line

The `symusic` CLI rolls out in two stages as **thin host-language dispatch shells** over the Python binding or the npm TypeScript/Wasm binding — **not** as a standalone native C++ executable — under one shared specification (identical subcommands, flags, exit codes, `--json` `schemaVersion`, stream rules, and atomic writes, verified by one shared black-box `conformance/cli/` suite):

- **0.7 Minimal AI-Native CLI (PyPI, `click`, frozen in 0.7):** Ships directly in 0.7 as `[project.scripts] symusic = "symusic._cli:main"` using **`click`** (BSD-3, ~300 KB, zero `rich` / ANSI color bloat — clean plain-text and `--json` for AI agents; lazily imported only inside `_cli` so `import symusic` has zero startup overhead). Inspired by `agent-browser`, 0.7 bundles the version-matched `skills/symusic/` inside the wheel so any coding agent can fetch exact 0.7 API guidance offline without hallucinating 0.6 patterns:
  - `symusic skill show` — print the bundled 0.7 `SKILL.md` to `stdout` (exits `4` if missing)
  - `symusic skill path` — print the installed `skills/symusic/` directory path (exits `4` if missing)
  - `symusic skill install [--target agents|claude|codex|cursor|project] [--global] [--force]` — copy the version-matched skill directory into the resolved target path (defaults to `--target agents`; project root is always the current working directory `cwd`, never walking up for `.git`/`pyproject.toml`; existing file, symlink, or directory at destination exits `2` unless `--force` is passed; `--target project --global` is rejected with exit `2`; keeps existing `symusic.skill.path()` / `symusic.skill.install(directory, force=False)` Python API and `python -m symusic.skill` entry point compatible):
    - `agents` (default): `<cwd>/.agents/skills/symusic` · `--global`: `~/.agents/skills/symusic`
    - `claude`: `<cwd>/.claude/skills/symusic` · `--global`: `~/.claude/skills/symusic`
    - `codex`: `<cwd>/.codex/skills/symusic` · `--global`: `~/.codex/skills/symusic`
    - `cursor`: `<cwd>/.cursor/skills/symusic` · `--global`: `~/.cursor/skills/symusic`
    - `project`: `<cwd>/skills/symusic` · `--global`: invalid (exit `2`)
  - `symusic version [--json]` — print version, available optional backends (`fluidsynth`, `abc`), and `c_score_abi.h` include path (`symusic.get_include()`). With `--json`, `stdout` emits one UTF-8 JSON object with frozen v1 fields (new fields may be added compatibly): `{"schemaVersion": 1, "version": "<semver>", "python": "<major.minor.patch>", "cAbiVersion": 1, "backends": {"fluidsynth": <bool>, "abc": <bool>}, "includeDir": "<abs-path>"}`
  - **0.7 CLI exit codes & JSON errors:** `0` success, `1` unclassified internal failure, `2` usage/conflict (unknown option, `--target project --global`, destination exists without `--force`), `4` I/O or missing bundled skill error. With `--json`, errors write `{"schemaVersion": 1, "code": "<USAGE|IO_ERROR|INTERNAL>", "message": "<text>"}` to `stderr`.
- **0.8+ Full MIDI & Soundtrack CLI — PyPI (`symusic`)**: Extends the exact same `click` app (`symusic._cli:main`, ~200–300 lines of thin dispatch + stdlib `urllib.request`) over the pure-MIT wheel. Recommended global CLI setup: `uv tool install "symusic[all]"` (explicit opt-in mixed-license bundle including LGPL FluidSynth and GPL ABC; after installation plain `symusic ...` and `uvx symusic ...` reuse that environment with zero flags, 100% honoring user PyPI mirrors/proxies). Inside a project declaring `symusic[fluidsynth]`/`symusic[abc]`/`symusic[all]`, `uv run symusic ...` runs with zero flags; cold one-shot invocations run MIT commands (`skill`, `version`, `info`, `clip`, `validate`) via `uvx symusic ...` or full commands via `uvx --from "symusic[all]" symusic render ...`.
- **0.8+ MIDI and soundtrack CLI on npm.** `symusic` exposes `bin.symusic` pointing to the compiled JS entry **`bindings/js/dist/cli.js`** (built from `bindings/js/src/cli.ts`, since Node.js forbids executing `.ts` files inside `node_modules/`). The CLI uses the package's TypeScript and Wasm APIs for `skill`, MIDI operations and rendering. `symusic` declares `@symusic/fluidsynth` and `@symusic/abc` in `peerDependencies` and marks both optional in `peerDependenciesMeta`. Each companion supplies its own Wasm binaries. A project importing `symusic` declares it and the companions it uses as direct dependencies. The `@symusic/all` meta-package (opt-in mixed-license convenience bundle: MIT + LGPL + GPL) depends on all three packages and forwards `bin.symusic` for CLI users. Install it with `npm i -g @symusic/all`, `pnpm add -g @symusic/all` or `bun add -g @symusic/all`, or run `npx @symusic/all render ...` once. The base CLI runs as `npx symusic info ...`.
- The host package managers distribute the engines and honor registry and proxy settings. The npm CLI resolves its Wasm assets from the installed packages. Native Python companions retain their own system-library and executable lookup rules. Both CLIs use host HTTPS for explicit SoundFont downloads and share the library's structured diagnostics.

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

`resample` and `transpose` follow as single-operation commands. A missing optional capability exits with code `5` (`UNSUPPORTED`) and prints an install/run command for the current ecosystem, for example `uvx --from "symusic[all]" symusic ...` or `npx @symusic/all ...`.

| Contract | Rule |
|---|---|
| Streams | `-` means stdin or stdout, and then `--input-format` or `--output-format` is required. stdout carries only the result; warnings and diagnostics go to stderr. |
| Agent-safe output | **Zero fast-refresh progress bars, spinners, or ANSI `\r` redraws** (drops `pySmartDL` in 0.7; no `tqdm`/`rich` bars). Long operations such as `soundfont download` emit at most concise single-line milestone logs to `stderr` (never flooding an AI agent's context window). |
| Formats | A file's format comes from its extension, and an explicit flag wins. A stream's format is never guessed. |
| Overwriting | An existing output file is an error unless `--force` is given. Output goes to a temporary file in the target directory, renamed on success. |
| In place | Every writing command requires `-o`. A later `--in-place` gets its own definition. |
| Time | Options that take times take `--unit` (`tick`, `quarter`, `second`), defaulting to the input score's `ttype` (`tick` for MIDI). Tick values use the input score's `tpq`; a quarter is a quarter note, not a beat of the time signature. |
| Byte overflow | `--overflow raise\|clamp` keeps the library's meaning and default (`raise`); `--overflow clamp` clamps channel data bytes above 127. `validate` reports and never repairs. |
| Validation | `validate` checks that the input decodes into a valid `Score` and satisfies render preconditions (`<= 256` note-bearing tracks, no negative event times, valid WAV/frame bounds, plus preset fallback diagnostics when `--soundfont` is passed), alongside raw-SMF wire reporting backed by `minimidi::MidiFile`. |
| SoundFonts | `render` never downloads. It takes `--soundfont`; `soundfont download` is the explicit step. |
| Length | `--sample-frames` gives the exact length; without it, the natural length and `--tail-seconds` apply. |
| JSON output | `--json` output on `version` (0.7) and `info`, `validate`, `soundfont presets` (0.8+) carries `schemaVersion` (`1`) and fixed fields; new fields may be added. With `--json`, errors on stderr are JSON objects with `schemaVersion`, `code` and `message`. |

| Exit code | Meaning |
|---|---|
| 0 | Success |
| 1 | Unclassified failure, a bug to report |
| 2 | Usage: unknown option, missing `-o`, output exists without `--force` |
| 3 | Invalid input data: parse errors, out-of-range fields |
| 4 | I/O: missing input, permissions, disk full |
| 5 | Missing capability or resource: no SoundFont, no synthesis in this backend, no ABC tool |

## Acceptance for the First JavaScript Release

Run the same package and soundtrack case on Node.js, Bun and a browser. Use the base package for a MIDI round trip and the optional FluidSynth package for rendering. Node.js and Bun must run these cases using only the installed npm packages, without Python, an audio device, or a system FluidSynth or ABC installation.

- 30 s at 48 kHz built in `Second` coordinates, with several cuts, one tempo change, a note held across a cut and silence at the end.
- The output has exactly `1,440,000` sample frames, and every onset is within the block bound of [rendering](./semantics.md#rendering).
- `Second` and `Quarter` checks of the cuts use the same tempo map.
- Rendering twice gives the same output, and aborting an in-flight render via `AbortSignal` rejects with `AbortError` at the next block boundary without leaking state.
- All three hosts reconstruct the same TS score and MIDI events. Compare rendered PCM within the specified tolerance.
- Round-trip both signed `i32` limits and an unsigned `0xffffffff` through the Wasm boundary. Reject fractional ticks and integers one step outside either `i32` limit before packing. Round-trip `INT64_MIN` and `UINT64_MAX` through a Wasm test export using `bigint`. At `30000/1001` fps and 48 kHz, video frame `1,000,000,000,004` must map to sample frame `1,601,600,000,006,406`. The result fits a JS safe integer even though the intermediate product exceeds `Number.MAX_SAFE_INTEGER`.

## Open Questions (0.8+ Design — Not Frozen in 0.7)

- **Concrete JS/TS facade details to close before 0.8.0:**
  - **Container runtime model (`EventList` vs plain `Array` + standalone `toColumns(notes)`):** Whether `track.notes` is a custom `EventList` class (preserving `.toColumns()` through `.filter()`) or a plain `Array` paired with free `toColumns()` / `fromColumns()` helpers.
  - **Explicit optional Wasm plugin registration & loader injection:** Passing `@symusic/fluidsynth` / `@symusic/abc` modules and pre-fetched `WebAssembly.Module` / `URL` / `ArrayBuffer` loaders explicitly into `init({ wasm, fluidsynth, abc })` (with ABI version handshake) so Vite/esbuild/Webpack bundlers, strict CSP environments, and offline apps never break on dynamic optional-peer imports.
  - **Concurrent `render()`, `dispose()`, and `AbortSignal` lifecycle:** Exact rejection error (`DISPOSED` vs `AbortError`) and Worker termination behavior when `synth.dispose()` or `sm.dispose()` runs while a `render()` promise is in flight.
- **Whether a standalone Score JSON format is worth shipping.** In code-generated video workflows, AI agents already write executable TypeScript or Python against `Score` using loops, variables and helper functions, whereas whether models can reliably author and maintain flat JSON arrays of raw note events is unproven. Score JSON is therefore **not** committed for 0.8. If empirical testing later justifies a text score interchange format, it must be cross-language (`snake_case` derived from C++ `detail::event_fields` as a single validation authority, carrying top-level `tpq` and canonical integer `mspq` for lossless MIDI round-tripping) rather than a JS-only schema.
- **Stems, streaming PCM, real-time playback and framework-specific video adapters** come later and must not change `Score` or the rendering rules. Stems are not promised to sum bit-exactly to the full mix, since polyphony limits and effects are shared.
