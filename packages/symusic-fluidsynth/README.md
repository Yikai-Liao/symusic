# symusic-fluidsynth

Standalone **LGPL-2.1-or-later** FluidSynth 2.6+ offline SoundFont (SF2/SF3) synthesizer companion for `symusic` (`>=0.7,<0.8`), communicating across the frozen `v1` pure-C99 `include/symusic/c_score_abi.h` snapshot boundary.

## Features

- **Pure-MIT core isolation:** Keeps core `symusic` free of LGPL code, `dlopen`, and threading dependencies.
- **Frozen `v1` C ABI consumer:** Consumes `const SymusicCScore*` directly (C++20 and pure C99 APIs) and `PyCapsule("symusic_c_score")` / `__symusic_c_score__()` in Python with zero C++ ABI coupling.
- **Dynamic FluidSynth 2.6+ loading:** Resolves `library_path` (absolute) → co-located bundled library (`dladdr` / `GetModuleHandleExW`) → system FluidSynth 2.6+ (`libfluidsynth.so.3` / `libfluidsynth.3.dylib` / `libfluidsynth-3.dll`), never searching the current working directory.
- **Deterministic offline scheduling:**
  - Isolated synthesizer channel per track (up to 256 note-bearing tracks).
  - Direct `f64` tempo-map conversion for `Tick` and `Quarter` scores (no `f32` intermediate narrowing).
  - Same-time event order matching `symusic` MIDI export: `Bank Select (CC0/CC32)` → `Program Change` → remaining `ControlChange` (including `CC64` sustain) → `PitchBend` → `NoteOff` → `NoteOn`.
  - Mid-track Bank Select (`CC0`) → `Program Change` re-emission, General MIDI fallback `(bank, program) → (0, program) → (0, 0)` for melodic tracks, and locked percussion bank `128` `(128, program) → (128, 0)` (silent if absent) for drum tracks.
  - Block-aligned (`B = 64` frames) scheduling with `sample_frames` exact-length truncation or `tail_seconds` decay after the last scheduled event (unclosed `CC64 >= 64` presses decay naturally through `tail_seconds`).
  - GIL released during synthesis in Python; every `render()` call starts from fresh synthesizer state so concurrent renders are safe.

## Python Usage

```python
from symusic import Score, download_soundfont, write_wav
from symusic_fluidsynth import FluidSynth  # or: from symusic import FluidSynth

score = Score.read_midi("piece.mid")
synth = FluidSynth(
    download_soundfont(),
    sample_rate=48000,
    gain=0.2,
    polyphony=256,
    interpolation="highest",
    cpu_cores=1,
    reverb=False,
    chorus=False,
)
audio = synth.render(score, channels=2, tail_seconds=1.0)  # float32 (sample_frames, 2)
write_wav("out.wav", audio, synth.sample_rate)
```

## CMake Options

| Option | Default | Description |
|---|---|---|
| `SYMUSIC_FLUIDSYNTH_BUILD_PYTHON` | `OFF` (`ON` via `pyproject.toml`) | Build the `symusic_fluidsynth._core` nanobind extension |
| `SYMUSIC_FLUIDSYNTH_BUILD_TESTS` | `OFF` | Build Catch2 C++20 and pure-C99 test suites |
| `SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED` | `OFF` | Build bundled FluidSynth + Vorbis-only libsndfile (requires CMake 3.25+, `enable-threads ON`) |
| `SYMUSIC_FLUIDSYNTH_INSTALL` | `${PROJECT_IS_TOP_LEVEL}` | Install C++20/C99 library, headers, and `symusic_fluidsynthConfig.cmake` |
| `SYMUSIC_C_ABI_INCLUDE_DIR` | auto-detected | Directory containing `symusic/c_score_abi.h` |

## License

`symusic-fluidsynth` is licensed under the **GNU Lesser General Public License v2.1 or later (LGPL-2.1-or-later)**. See [LICENSE](LICENSE).
