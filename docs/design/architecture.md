# Architecture

symusic is a pure-MIT C++20 library for note-level symbolic music with a nanobind Python binding and independently packaged optional companions. This page describes how the code is layered, how data is owned and which behavior must survive refactors. Shared behavioral rules across bindings live in [conformance/semantics.md](../../conformance/semantics.md), and user-facing explanations live in the [guide](../guide/quickstart.md).

## Layers

| Layer | Location | Owns |
|---|---|---|
| Core C++20 library | `include/symusic/`, `src/` | Pure-MIT, stdlib-only public headers over `std::vector`; single-authority `event_fields`; shared range algorithms (`src/*_impl.h`); streaming MIDI I/O (`minimidi v0.10`, `PRIVATE`); private `{fmt}` repr; WAV encoder (`audio.h`); frozen `v1` C99 score ABI (`c_score_abi.h`, `c_score.h`) |
| Python binding | `bindings/python/src/`, `bindings/python/CMakeLists.txt` | The private `symusic._core` extension over `pyvec v0.2`: single bound class per concept (`std::variant`), docstrings, NumPy SoA bridges, `SYMZ v2` pickle (`zpp_bits`, private), `PyCapsule("symusic_c_score")` |
| Python package | `bindings/python/python/symusic/`, `assets/soundfonts.json` | Top-level `symusic` surface, PEP 562 lazy `FluidSynth` re-export, lazy `symusic-abc` dispatch, 5 deprecated 0.6 shims, stdlib `download_soundfont()`, `symusic.skill`, and `click`-based `symusic` CLI (`_cli.py`) |
| Type stubs | `bindings/python/core_stubgen.pattern`, `bindings/python/python/symusic/__init__.pyi` | Generated `symusic/_core.pyi` (via `nanobind_add_stub(... PATTERN_FILE ...)`) and hand-authored top-level `__init__.pyi` with PEP 561 `py.typed` |
| Optional companions | `packages/symusic-fluidsynth/`, `packages/symusic-abc/` | Independently packaged non-MIT companions (`LGPL-2.1-or-later` FluidSynth 2.6+ over `c_score_abi.h`; `GPL-2.0-or-later` zero-`/tmp` `abcmidi` subprocesses), excluded from base wheel and sdist |

Dependencies point downward only: the Python package calls `symusic._core`, `bindings/python/` links `symusic::symusic` privately and instantiates shared `src/*_impl.h` algorithms over `pyvec::PyVec`, and the C++ core has zero knowledge of Python or `pyvec`.

## Data model

Every musical type is a template over the closed `TType` concept (`Tick`, `Quarter`, `Second` in `include/symusic/time_unit.h`):

| Unit | `T::unit` | Meaning |
|---|---|---|
| `Tick` | `i32` | Raw MIDI ticks; resolution is `Score::tpq()` (default `960`) |
| `Quarter` | `f32` | Quarter notes |
| `Second` | `f32` | Wall-clock seconds, derived from the tempo map |

The closed `TimeEvent` concept covers eight concrete event structs (`include/symusic/event.h`): `Note` (default `velocity = 64`), `Pedal` (derived on demand via `track.pedals()`), `ControlChange`, `PitchBend`, `TimeSignature`, `KeySignature` (`fifths`, `bool minor`, `tonic()`), `Tempo` (`from_qpm`/`from_mspq`, `mspq`), and `TextEvent`. `Track<T>` holds plain `std::vector` lists for notes, controls, pitch bends and lyrics; `Score<T>` holds private `tpq_`, tracks, tempos, time signatures, key signatures and markers.

In Python (`bindings/python/src/py_model.h`), `symusic::py::Track<T>` and `symusic::py::Score<T>` store event lists in `pyvec::PyVec` (submodule `3rdparty/pyvec`). `PyVec` keeps a flat contiguous buffer until an element handle escapes to Python, promotes on demand so Python references remain valid through appends, sorts and removals, and flattens back on bulk operations (`try_flatten()`) once external handles are released.

## Score and file formats

`Score` is a performance model. It records what sounds and when: notes with onset, duration, pitch and velocity, controls (including CC64 sustain), pitch bends, tempos, and the time and key signatures and text that MIDI carries. It does not record notation-only concepts such as measures, voices, ties, enharmonic spelling or note types. MIDI is the format the model is shaped after and the file format with a lossless performance round trip.

Notation formats such as ABC (and future MusicXML) connect in three layers: parsing into the format's model, rendering notation into performance events, and writing events into a `Score` without adding notation-only fields to `Score`.

## Data flow

| Path | Implementation |
|---|---|
| MIDI read | Streaming `minimidi::MidiFileReader`/`MidiTrackReader` (`3rdparty/minimidi`, `PRIVATE`); `src/io/midi_notes.h` + `src/io/score_builder.h` build `Score<Tick>`, converting to `Quarter`/`Second` after parsing |
| MIDI write | Converts to `Tick` if needed, then scoped `minimidi::MidiFileWriter`/`MidiTrackWriter` (`src/io/midi.cpp`, `src/io/midi_notes.h`) |
| ABC read/write | Lazy dispatch from `bindings/python/python/symusic/` to optional `symusic-abc` (`packages/symusic-abc/`, `pip install "symusic[abc]"`, zero-`/tmp` pipes over `abcmidi`) |
| Pickle (`SYMZ v2`) | Private `zpp_bits` codec inside `bindings/python/src/` with schema version `2` header and full `__setstate__` validation (same-version compatibility only) |
| Time units | Shared `src/conversion_impl.h` (`f64` tempo-map integration, independent endpoint mapping, half-away-from-zero `Tick` rounding, single-step `resample`) |
| NumPy / SoA | Descriptor-driven `EventColumns<E>` (`include/symusic/soa.h`) and checked `to_numpy()`/`EventList.from_numpy()` in `bindings/python/src/` |
| Piano roll | Shared `src/pianoroll_impl.h` (`vec<u8>` owned via `take()`, `last_note_end + 1` horizon, all-notes validation) |
| Audio & WAV | Zero-dependency `AudioBuffer`, `RenderOptions`, `to_wav()`/`write_wav()` in `include/symusic/audio.h` & `src/audio.cpp` |
| C99 ABI & Synthesis | Frozen `v1` `include/symusic/c_score_abi.h` + RAII `OwnedCScore` (`include/symusic/c_score.h`, `src/c_score.cpp`) + `PyCapsule("symusic_c_score")`; optional `FluidSynth` in `packages/symusic-fluidsynth/` consumes the C ABI directly |

## Python typing

`bindings/python/` binds a single final class per concept (`Score`, `Track`, `EventList`, `TrackList`, and the 8 events) backed by `std::variant` over the three units, parameterized statically by non-instantiable marker classes `Tick`, `Quarter` and `Second`. At install time `nanobind_add_stub` applies `bindings/python/core_stubgen.pattern` to produce `symusic/_core.pyi`, paired with `symusic/__init__.pyi` and `py.typed`. Cross builds consume a pre-generated `_core.pyi` through `SYMUSIC_PYTHON_STUB`. `tests/typecheck/` validates the installed stubs under both `mypy --strict` and `pyright --strict`.

## Contracts

Refactors preserve every rule in [conformance/semantics.md](../../conformance/semantics.md), plus:

- **Stdlib-only public C++20 headers.** Every header under `include/symusic/` compiles with `-std=c++20 -pedantic-errors -Wall -Wextra -Werror` and zero `-I3rdparty` include paths; `c_score_abi.h` compiles as strict ISO C99.
- **Unit symmetry & strict CQS.** `Tick`, `Quarter` and `Second` share identical semantics; domain mutators (`sort`, `shift_*`) mutate in place and return `None`/`void`, while transforms (`filtered`, `clip`, `adjust_time`, `to`, `resample`) return a new object.
- **Reference stability & aliasing.** Python references to events, tracks and lists stay valid across container edits and follow the closed aliasing contract in [conformance/semantics.md](../../conformance/semantics.md#copies-and-references).
- **Explicit errors.** Invalid input raises explicit typed errors (`TypeError`, `ValueError`, `ParseError`, `OverflowError`, `OSError` by `errno`, `ImportError` for missing optional companions) rather than clamping or wrapping silently.
- **Stable ABI.** On GIL-enabled CPython 3.12+ the extension uses the limited C API (`STABLE_ABI`), verified by `abi3audit`.
- **Thin Python layer.** Hot paths stay in C++; the Python package owns dispatch, SoundFont catalog caching, skill helpers and the CLI shell.

## Adding a feature

1. Implement the algorithm in the C++ core (`include/symusic/` + shared `src/*_impl.h`) for all three time units, following [conformance/semantics.md](../../conformance/semantics.md).
2. Bind it in `bindings/python/src/` with a docstring at the binding site and update `bindings/python/core_stubgen.pattern` / `bindings/python/python/symusic/__init__.pyi` if unit-dependent typing changes.
3. Reinstall (`pip install .`) to regenerate `symusic/_core.pyi`, and add C++ Catch2 and Python pytest/typecheck tests.
4. Update the owning guide page in `skills/symusic/references/` with a runnable plain-Markdown example.

## Build ownership

The root `CMakeLists.txt` (CMake 3.21+, `VERSION 0.7.0`) defines static `symusic::symusic` with `PRIVATE` `fmt::fmt-header-only` and `minimidi::minimidi`. `cmake/BuildOptions.cmake` owns the 6 `SYMUSIC_*` switches; `cmake/Dependencies.cmake` implements 4-tier dependency resolution honoring `FETCHCONTENT_FULLY_DISCONNECTED`; `cmake/InstallCore.cmake` installs public headers and `symusicConfig.cmake`. `bindings/python/`, `tests/cpp/` and `examples/cpp/` each own their own targets.
