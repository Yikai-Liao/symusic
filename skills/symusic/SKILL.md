---
name: symusic
description: Read, write, edit and analyze symbolic music with the symusic Python library (MIDI, optional ABC, NumPy arrays, piano rolls, WAV output, optional FluidSynth rendering). Use when code imports symusic, or when a task loads or writes MIDI or ABC files, builds a dataset or model pipeline over symbolic music, or renders MIDI to audio.
---

# symusic

symusic is a pure-MIT C++20 library with a Python binding for symbolic music. A `Score` holds global tempo, signature and marker events and a `TrackList` of `Track` objects with notes, control changes, pitch bends and lyrics; sustain pedals are derived on demand from CC64 controls. Every object uses one of three time-unit marker classes: `Tick`, `Quarter` or `Second`. Optional extras add FluidSynth audio rendering (`symusic[fluidsynth]`, LGPL-2.1-or-later) and ABC notation (`symusic[abc]`, GPL-2.0-or-later).

## Pages

Read the page for the task; each one is short and its examples run.

| Question | Page |
|---|---|
| How do I install it, run the CLI, and what does a typical session look like? | [quickstart.md](references/quickstart.md) |
| Which time unit should I use, and how do conversions round? | [time_units.md](references/time_units.md) |
| What attributes and methods do scores, tracks and events have? When is something copied or shared? | [data_model.md](references/data_model.md) |
| What survives reading and writing MIDI, ABC, pickle or the C ABI? | [files.md](references/files.md) |
| How do I get NumPy arrays, beats or piano rolls? | [arrays.md](references/arrays.md) |
| How do I process many files: parallel loading, cleaning, segmenting, augmenting? | [datasets.md](references/datasets.md) |
| How do I create a score from generated events or model output? | [building_scores.md](references/building_scores.md) |
| How do I render audio with FluidSynth and write WAV files? | [synthesis.md](references/synthesis.md) |
| What does this error mean, and which 0.6 forms are deprecated? | [troubleshooting.md](references/troubleshooting.md) |

Exact signatures and docstrings live in the installed package's PEP 561 type stubs (`symusic/__init__.pyi` and `symusic/_core.pyi`); `symusic version --json` reports the installed version, active optional backends and C ABI include directory, and `symusic skill path` prints this skill directory. At run time, `help(symusic.Score.clip)` shows the signature on the docstring's first line; `inspect.signature` raises `ValueError` on compiled nanobind methods.

## Rules that prevent most mistakes

- Import everything from top-level `symusic` (`symusic._core` and `symusic._soundfont` are private). Pass `Tick`, `Quarter` or `Second` marker classes to `ttype=` (never unit strings), and check units with `x.ttype is Tick` (never `isinstance(x.ttype, Tick)`, which is always `False`).
- Load and write files with per-format methods: `Score.read_midi` / `score.write_midi` (or `from_midi` / `to_midi` for bytes) and `Score.read_abc` / `score.write_abc` (`symusic[abc]`). Construct empty scores with keyword arguments: `Score(tpq=960, ttype=Tick)`.
- Keep one time unit per score. Events, tracks and scores of different units cannot be mixed; create everything with the same `ttype` or convert with `score.to(unit)`.
- Pass `min_duration=1` when converting to `Tick` or resampling, so short notes do not round to duration 0.
- Mutators and transforms never take `inplace=`: `sort()`, `shift_time()`, `shift_pitch()` and `shift_velocity()` mutate in place and return `None`; `filtered()`, `clip()`, `adjust_time()`, `to()` and `resample()` leave the source unchanged and return a new object.
- `score.copy()`, `track.copy()` and `note.copy()` are deep (`copy.deepcopy`); `notes.copy()`, `notes[:]` and `copy.copy(...)` are shallow. `EventList` and `TrackList` never equal a plain `list`: test `not notes` and `list(notes) == expected`.
- Write the sustain pedal as control change 64 in `track.controls`; `track.pedals()` derives closed pairs on demand.
- Do not transpose drum tracks; their pitch selects the instrument.
- Use `to_numpy()` and `EventList.from_numpy(...)` for bulk work instead of looping over events in Python.
- Upgrading from 0.6? See the 5 deprecated 0.6 forms in [troubleshooting.md](references/troubleshooting.md#deprecated-06-forms-removed-in-08).
