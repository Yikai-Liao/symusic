# Quickstart

## Install

```bash
pip install symusic
```

The base `symusic` wheel is pure MIT and includes MIDI I/O, NumPy arrays, piano rolls, WAV output and the `symusic` CLI. Install optional companion packages for audio rendering or ABC notation:

```bash
pip install "symusic[fluidsynth]"   # FluidSynth synthesis (LGPL-2.1-or-later)
pip install "symusic[abc]"          # ABC notation via abcmidi (GPL-2.0-or-later)
```

Wheels are published for:

- CPython 3.10 and later on Linux (manylinux and musllinux: x86_64, aarch64 and riscv64), macOS 13 or later (x86_64 and arm64) and Windows (x64, x86 and ARM64). CPython 3.10 and 3.11 get one wheel each; from 3.12 on, one stable-ABI (`abi3`) wheel serves every later version.
- PyPy 3.11 on manylinux x86_64 and macOS.

Free-threaded CPython builds (`3.13t`, `3.14t`, `3.15t`) are not supported. Elsewhere pip builds from the source distribution, which needs a C++20 compiler; pip fetches CMake and Ninja if they are missing.

## Command line

The installed package ships a plain-text CLI for checking the installation and distributing this bundled skill directory (also available via `python -m symusic.skill`):

```bash
symusic version --json                 # version and optional backends
symusic skill show                     # print SKILL.md to stdout
symusic skill path                     # print installed skills/symusic/ directory path
symusic skill install --target agents  # copy skill into ./.agents/skills/symusic
```

`symusic skill install` supports `--target agents|claude|codex|cursor|project` (default `agents`), `--global` (installs under `~`, invalid with `project`), and `--force` (overwrite an existing destination). Exit codes are `0` (success), `1` (internal error), `2` (usage or destination conflict without `--force`), and `4` (I/O or missing bundled skill).

## Tour

Load a MIDI file in ticks by default, or in `Quarter` or `Second` with `ttype`. [files.md](files.md) covers formats and [time_units.md](time_units.md) covers units:

```python
from symusic import Quarter, Score, Second

score = Score.read_midi("song.mid")
in_quarters = Score.read_midi("song.mid", ttype=Quarter)
in_seconds = score.to(Second)
```

A score holds global tempos, signatures and markers and a list of tracks; each track holds its notes, controls, pitch bends and lyrics (and derives sustain pedals via `pedals()`). [data_model.md](data_model.md) describes every type:

```python
print(score)
track = next(t for t in score.tracks if t.notes)
print(track.name, track.program, track.is_drum, len(track.notes))
note = track.notes[0]
print(note.time, note.duration, note.pitch, note.velocity)
```

Editing methods (`sort`, `shift_time`, `shift_pitch`, `shift_velocity`) mutate in place and return `None`. Copy a score first to keep the original unchanged:

```python
higher = score.copy()
higher.shift_pitch(2)
score.shift_time(480)
```

Event lists convert to NumPy arrays, and tick scores to piano rolls; see [arrays.md](arrays.md):

```python
arrays = track.notes.to_numpy()  # time, duration, pitch, velocity
roll = score.resample(6, min_duration=1).pianoroll(modes=["frame"])
```

Write MIDI or pickle the score for same-version caching or multiprocessing:

```python
import pickle

score.write_midi("out.mid")
restored = pickle.loads(pickle.dumps(score))
```

Read and write ABC notation after installing `symusic[abc]`:

<!-- docs-test: skip, requires optional symusic[abc] extra -->
```python
from symusic import Score

tune = Score.read_abc("tune.abc")
tune.write_abc("out.abc")
```

Render audio with FluidSynth after installing `symusic[fluidsynth]`, then write a WAV file; see [synthesis.md](synthesis.md):

<!-- docs-test: skip, requires optional symusic[fluidsynth] extra and SoundFont download -->
```python
from symusic import FluidSynth, Score, download_soundfont, write_wav

rate = 48000
score = Score.read_midi("song.mid")
synth = FluidSynth(download_soundfont(), sample_rate=rate)
audio = synth.render(score)  # float32 (sample_frames, 2)
write_wav("out.wav", audio, rate)
```

[datasets.md](datasets.md) puts these together into a dataset pipeline, and [building_scores.md](building_scores.md) creates scores from model output.
