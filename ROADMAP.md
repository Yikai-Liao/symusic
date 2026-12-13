# Roadmap

Planned work and accepted debt after 0.7. Remove an item when the change that resolves it merges.

## Cleanup and stability

- **Remove the 5 deprecated 0.6 shims.** 0.7 keeps `Score(path[, ttype])`, `Score.from_file(path[, ttype])`, `score.dump_midi`/`dump_abc`, read-only `score.ticks_per_quarter`, and `Note.start`/`Pedal.start` with `FutureWarning` and PEP 702 `@deprecated`. Remove all five in 0.8 before 1.0 freezes.
- **Playable `excerpt()` helper.** `clip()` filters controls by timestamp so a sustain pedal or controller state active before `start` is not carried into the window. Add an `excerpt()` helper that carries active CC/pitch-bend/program state into `0` and shifts the window to `0`.

## Toolchain and static analysis

- **Free-threaded Python.** Importing the extension on `3.13t`/`3.14t`/`3.15t` re-enables the GIL with a `RuntimeWarning`. Supporting free-threaded builds requires per-container locking and auditing shared `PyVec` state.
- **nanobind `<cstdio>` workaround.** `bindings/python/CMakeLists.txt` force-includes `<cstdio>` because nanobind v3.1.0 omits it under libc++ limited-API builds. Remove once nanobind tags a release containing upstream commit `942e75d`.
- **Cross-compiled release wheels.** Integrate verified `xclang` targets into `release.yml`, retain native builders for interpreter/platform combinations the experiment does not cover, and extend that coverage before retiring native builders.
- **Sphinx 9.** `docs/requirements.txt` pins `sphinx==7.4.7` and `docutils<0.21`; check `myst-parser` and `furo` compatibility, raise the pins and keep `-W` passing.
- **clice lint as a gate.** Run `clice lint` in CI after `cmake --preset dev` generates `compile_commands.json` and tighten `.clang-tidy` checks one at a time.
- **`ty` type checker.** Track `ty` alongside `mypy --strict` and `pyright --strict` in `tests/typecheck/` and promote it from advisory to required once stub diagnostics reach zero.
- **Python tests under ASan.** Run pytest against an ASan-instrumented extension built with `SYMUSIC_PYTHON_STUB` pointing at a normal stub build and `LD_PRELOAD` + `ASAN_OPTIONS=detect_leaks=0`.

## Planned features

- **SIMD columnar & XML backend (`flexser`).** Link `flexser` (`PRIVATE`, zero exposure in `include/symusic/*.h`) to accelerate AoS-to-SoA column transpose, Shift-DFA UTF-8 validation in Arrow string columns, zero-copy Arrow batch views, and high-throughput XML 1.0 + XPath parsing inside `symusic::musicxml`.
- **Corpus-level Arrow / Parquet helpers.** Build on 0.7's zero-dependency Apache Arrow C Data / Stream protocol (`Score`, `EventList`, `Score.notes_arrow`) with multi-score dataset helpers for partitioned Parquet, DuckDB and Polars workflows without adding `pyarrow` as a required dependency.
- **JavaScript / TypeScript Wasm package & full CLI.** Ship the `symusic` npm package (pure-TS object model + MIT MIDI Wasm core, optional `@symusic/fluidsynth` and `@symusic/abc` Wasm companions) and extend the `symusic` CLI (`info`, `validate`, `render`, `clip`, `soundfont`) under one black-box `conformance/cli/` suite.
- **MusicXML.** Add `symusic::musicxml` (separate header, namespace and CMake target) importing MusicXML / `.mxl` into `Score<Tick>` through `ScoreBuilder`, followed by export once import is stable.
- **MIDI message layer (`symusic.midi`).** Expose a read-only wire-level `MidiFile` / `MidiTrack` view over `minimidi v0.10` (`from_bytes`, `to_bytes`, `from_score`, `to_score`, `to_numpy`) for inspecting SysEx, unknown Meta events and raw track/channel layout.
