# Architecture

symusic is a C++20 library for note-level symbolic music with a nanobind Python binding. This page describes how the code is layered, how data is owned and which behavior must survive refactors. User-facing explanations live in the [guide](../guide/quickstart.md).

## Layers

| Layer | Location | Owns |
|---|---|---|
| Core library | `include/symusic/`, `src/` | Data model, transformations, time conversion, MIDI I/O, the SYMS binary format, piano rolls, WAV encoding, the C score ABI |
| Binding | `bindings/python/src/` | The `symusic._core` extension: one Python class per type that holds any time unit, docstrings, NumPy and pickle bridges |
| Python package | `bindings/python/python/symusic/` | Re-exports, the `Synthesizer` protocol, `get_include()`, SoundFont downloads (`_soundfont.py`), the `symusic` command (`_cli.py`), the bundled skill (`skill.py`), and the delegation to the optional `symusic-abc` and `symusic-fluidsynth` packages |
| Type stubs | `bindings/python/CMakeLists.txt`, `bindings/python/core_stubgen.pattern`, `symusic/__init__.pyi` | `symusic/_core.pyi`, generated at install time; `__init__.pyi` is written by hand |

Dependencies point downward only: the Python package calls the binding, the binding calls the core, and the core knows nothing about Python. Algorithms belong in the core so that C++ users and every time unit share them. They are templates over ranges in `src/*_impl.h`: the core instantiates them on `std::vector`, the binding on its `pyvec` lists, so both run the same code. The binding adapts types and arguments, and the Python layer only re-exports and delegates.

## Data model

Every musical type is a template over a time unit `T` (the `TType` concept in `include/symusic/time_unit.h`):

| Unit | `T::unit` | Meaning |
|---|---|---|
| `Tick` | `i32` | Raw MIDI ticks; resolution is `Score::ticks_per_quarter` |
| `Quarter` | `f32` | Quarter notes |
| `Second` | `f32` | Wall-clock seconds, derived from the tempo map |

Events derive from `TimeStamp<T>` (`include/symusic/event.h`): `Note`, `ControlChange`, `PitchBend`, `TimeSignature`, `KeySignature`, `Tempo` and `TextEvent`, plus `Pedal`, which `Track::pedals()` derives from sustain controls and no container stores. A `Track<T>` holds a name, program, drum flag, notes, controls, pitch bends and lyrics; a `Score<T>` holds the ticks per quarter, tracks, time signatures, key signatures, tempos and markers.

Each container exists in two representations:

- **Core** (`symusic::Track`, `symusic::Score`): plain values with `std::vector` fields. Parsers, the C ABI and C++ users work on these.
- **Binding** (`symusic::py::Track`, `symusic::py::Score` in `bindings/python/src/py_model.h`): every list is a `shared_ptr` to a `pyvec` list. This is what Python sees. MIDI reading builds a core value and converts it once; writing converts back.

`pyvec` (submodule `3rdparty/pyvec`) keeps a list in one contiguous buffer until Python takes a reference to an element, and from then on keeps that element at a fixed address. A Python reference to an event therefore stays valid after the list is appended to, sorted or has the element removed. The binding caches the Python wrapper per element (`wrapper_cache.h`), so reading the same element twice returns the same object. Which operations share elements and which copy them is specified under [copies and references](semantics.md#copies-and-references).

## Score and file formats

`Score` is a performance model. It records what sounds and when: notes with onset, duration, pitch and velocity, controls, pitch bends, tempos, and the time and key signatures and text that MIDI carries. It does not record how the music is written: measures, voices, ties, enharmonic spelling and note types. MIDI stores the same kind of information, so MIDI is the format the model is shaped after and the only file format with a lossless round trip.

A notation format relates to `Score` in two directions of different difficulty:

- **Import renders** the notation into a performance: tied notes merge, repeats unroll, dynamics become velocities. The notation itself is discarded.
- **Export transcribes** a performance into notation, which needs quantization and inference of voices, ties and note types, so its result is an approximation.

ABC already works this way: `abc2midi` renders ABC to MIDI, which enters through the MIDI reader, and `midi2abc` transcribes. A new format is connected in three layers:

1. Parsing the file into the format's own model belongs to the format library.
2. Rendering that model into performance events needs the musical knowledge of the notation. It belongs to the format library, or to a symusic module for that format when the library only parses, as for MusicXML, whose candidate parsers (mx, or pugixml under a symusic reader) stop at the notation.
3. Writing the events into a `Score` is symusic's adapter. It maps fields and contains no musical interpretation.

`Score` does not gain fields that only a notation format needs. If symusic ever needs notation, that is a separate model that renders to `Score`.

## Data flow

| Path | Implementation |
|---|---|
| MIDI read | `minimidi` parses bytes; `src/io/midi.cpp` builds a `Score<Tick>`. Other units convert after parsing |
| MIDI write | Converts to ticks, then `minimidi` encodes (`src/io/midi.cpp`) |
| ABC read/write | The ABC methods of `Score` call `symusic._abc`, which delegates to the optional `symusic-abc` package; without it they raise `ImportError` with the install command. Diagnostics from a conversion that still produced a score become `ABCConversionWarning`. The core has no ABC parser |
| SYMS | `Score<T>::to_bytes` and `from_bytes` in `src/io/syms.cpp`; the layout and its validation are in [SYMS binary format](syms.md) |
| Pickle | Scores, tracks, track lists and event lists pickle as SYMS bytes (`bindings/python/src/syms_io.h`). A single event pickles as its class, time unit and field values, which `symusic._pickle._restore_event` passes back to its constructor |
| Time units | `convert_time` in `include/symusic/conversion.h`, and `Score.to` and `Score.resample` in Python; the tempo map drives seconds |
| NumPy | Structure-of-arrays types in `include/symusic/soa.h`; `to_numpy`/`from_numpy` in the list bindings (`register_lists.cpp`) |
| Piano roll | `src/pianoroll.cpp`, exposed as `Track.pianoroll` and `Score.pianoroll` |
| Synthesis | The core has no synthesizer. `symusic.FluidSynth` resolves to the optional `symusic-fluidsynth` package, and any object matching the `Synthesizer` protocol renders a score to a float32 array. `to_wav`/`write_wav` encode such arrays (`src/audio.cpp`); `download_soundfont` fetches SoundFonts |
| C score ABI | `include/symusic/c_score_abi.h` (C99) and `src/c_score.cpp`. `Score.from_c_score` reads any object with `__symusic_c_score__()`; `symusic.get_include()` returns the header directory |

## Python typing

The extension registers one class per type (`Score`, `Track`, `Note`, `EventList`, ...). Each instance holds one time unit (`bindings/python/src/unit_value.h`), and type checkers see the class as a generic over the marker classes `Tick`, `Quarter` and `Second`, so `Score[Tick]` and `Score[Second]` are distinct types. At install time nanobind's stub generator writes `_core.pyi`, using `core_stubgen.pattern` for the signatures it cannot derive; `symusic/__init__.pyi` is maintained by hand. Cross builds consume the generated `_core.pyi` from a native build of the same revision through `SYMUSIC_PYTHON_STUB`, because the host cannot import the target extension. The experimental wheel workflow regenerates it on the target and compares declaration syntax trees, ignoring demangler whitespace around C++ template delimiters. `tests/typecheck/` checks the result with mypy.

## Contracts

Refactors keep these behaviors unless a change is explicitly about them. The detailed rules that every binding reproduces are in [shared semantics](semantics.md), whose source is `conformance/semantics.md`.

- **Unit symmetry.** Every type and operation exists for `Tick`, `Quarter` and `Second` with the same semantics.
- **One form per operation.** A modifying method (`sort`, `shift_time`) changes the object and returns nothing; a producing method (`clip`, `adjust_time`, `to`, `resample`) returns a new object and leaves its source unchanged ([design rules](../development/conventions.md#design-rules)).
- **Reference stability.** Python references to events, tracks and lists stay valid as described under [data model](#data-model).
- **Round trips.** MIDI read/write and pickle preserve the shared data model. The round trip starts from a `Score`: reading a MIDI file and writing it again does not reproduce the file, because `Score` drops SysEx, unknown meta events, the file's track layout and the channel of each message ([MIDI message layer](../ROADMAP.md#features)). Pickle serves transfer between processes, such as `multiprocessing`, and is not a storage format: a container pickle loads only in a symusic build with the same `SYMS_VERSION`, and any other version raises `ValueError`.
- **Explicit errors.** Invalid input raises (`TypeError` for the wrong kind of object, `ValueError` for invalid values such as NaN, `OverflowError` for a tick result outside `int32`) rather than coercing silently. Tick arithmetic and float-to-tick conversion go through the checked helpers in `src/utils.h`; the [code conventions](../development/conventions.md#errors) map C++ exceptions to Python ones. Malformed MIDI raises `symusic.ParseError`, a `ValueError` subclass, instead of crashing; `tests/testcases/MIDIs_corrupted/` holds regressions.
- **Stable ABI.** On GIL-enabled CPython 3.12 and later the extension uses only the limited C API (nanobind `STABLE_ABI`), so one `abi3` wheel per platform serves later GIL-enabled CPython 3 versions. Free-threaded builds require a different ABI and are not supported yet. Do not call CPython APIs outside the limited API in the binding; `abi3audit` in the wheel build rejects them.
- **Thin Python layer.** Hot paths stay in C++; the Python package does not reimplement core logic.

Known violations of memory safety at extreme values are tracked in the [roadmap](../ROADMAP.md#memory-safety).

## Adding a feature

1. Implement it in the core for all time units, in the form the [code conventions](../development/conventions.md#design-rules) give for a modifying or producing operation.
2. Bind it in the matching `bindings/python/src/register_<area>.cpp`, with a docstring at the binding site. A name the package re-exports also goes into `symusic/__init__.py` and `__init__.pyi`.
3. Reinstall (`pip install .`) to regenerate the stubs, and add C++ and Python tests at the new boundary.
4. Update the guide page in `skills/symusic/references/` that owns the area, with a runnable example when the feature is public.

## Build ownership

The root `CMakeLists.txt` declares the core target and its public include/link requirements. `cmake/BuildOptions.cmake` owns project switches and compiler settings; `cmake/Dependencies.cmake` adds pinned submodules without their status chatter. `bindings/python/`, `tests/cpp/`, `examples/cpp/` and `bench/` each own their targets and installation or execution rules. `CMakePresets.json` holds the developer configurations. Release LTO applies to the C++ core; bindings and nanobind remain native objects. Compiler-cache setup belongs to the wheel workflow, not the library's build contract.
