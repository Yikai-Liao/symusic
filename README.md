# symusic

[![PyPI](https://img.shields.io/pypi/v/symusic)](https://pypi.org/project/symusic/)
[![Downloads](https://static.pepy.tech/badge/symusic)](https://pepy.tech/project/symusic)
[![CI](https://github.com/Yikai-Liao/symusic/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Yikai-Liao/symusic/actions/workflows/ci.yml)
[![Docs](https://readthedocs.org/projects/symusic/badge/?version=stable)](https://symusic.readthedocs.io/en/stable/)
[![codecov](https://codecov.io/gh/Yikai-Liao/symusic/branch/main/graph/badge.svg)](https://codecov.io/gh/Yikai-Liao/symusic)

**Sy**music (**Sy**mbolic **Music**) is a fast, pure-MIT toolkit for note-level symbolic music. It reads and writes Standard MIDI Files, converts between ticks, quarter notes and seconds, transforms scores, exports NumPy arrays, piano rolls and WAV audio, and integrates optional FluidSynth rendering and ABC notation companions. The core is stdlib-only C++20 with a nanobind Python binding, parsing MIDI hundreds of times faster than pure-Python libraries.

## Install

```sh
pip install symusic                 # pure MIT core (MIDI, NumPy, piano rolls, WAV, CLI)
pip install "symusic[fluidsynth]"   # optional FluidSynth 2.6+ synthesis (LGPL-2.1-or-later)
pip install "symusic[abc]"          # optional ABC notation via abcmidi (GPL-2.0-or-later)
```

Wheels cover CPython 3.10 and newer on Linux, macOS 13+ and Windows, and PyPy 3.11 on Linux x86_64 and macOS; from CPython 3.12 on, one stable-ABI (`abi3`) wheel serves every later version. Free-threaded builds are not supported. Building from source needs a C++20 compiler and CMake 3.21+; see [CONTRIBUTING.md](https://github.com/Yikai-Liao/symusic/blob/main/CONTRIBUTING.md#set-up).

## Example

```python
import pickle
from symusic import Score, Second

score = Score.read_midi("song.mid")  # time in Tick by default
print(score)  # tracks and event counts

shifted = score.copy()
shifted.shift_pitch(2)  # mutates in place and returns None
score.shift_time(480)

seconds = score.to(Second)  # Tick, Quarter or Second marker classes
track = next(t for t in seconds.tracks if t.notes)
notes = track.notes.to_numpy()  # dict of NumPy arrays
roll = score.resample(6, min_duration=1).pianoroll(modes=["onset", "frame"])

score.write_midi("out.mid")
restored = pickle.loads(pickle.dumps(score))  # fast same-version binary snapshot
```

## Features

- **I/O:** streaming MIDI read/write (paths, bytes and binary streams), same-version `SYMZ v2` pickle, frozen `v1` C99 score ABI (`PyCapsule("symusic_c_score")`), and optional ABC notation (`symusic[abc]`).
- **Time units:** every score, track and event uses `Tick`, `Quarter` or `Second`, converted in `float64` through the tempo map.
- **Transformations:** in-place mutators (`sort`, `shift_time`, `shift_pitch`, `shift_velocity`) with atomic rollback, and returning transforms (`filtered`, `clip` with `head`/`tail` modes, `adjust_time`, `to`, `resample`).
- **Analysis:** beat and downbeat grids (`beats`, `downbeats`), structure-of-arrays NumPy export/import (`to_numpy`, `EventList.from_numpy`), and `Tick` piano rolls.
- **Audio & synthesis:** zero-dependency `write_wav`/`to_wav` and `download_soundfont()` in core `symusic`, plus full SoundFont 2/3 rendering with `FluidSynth` (`symusic[fluidsynth]`).
- **Typing:** single generic classes (`Score[Second]`, `EventList[Note[Tick]]`) with generated PEP 561 stubs verified by `mypy --strict` and `pyright --strict`.

## Documentation

The [guide](https://symusic.readthedocs.io/en/stable/) covers time units, the data model, file formats, NumPy arrays and piano rolls, dataset pipelines, building scores and synthesis; the same plain-Markdown pages live in [`skills/symusic`](https://github.com/Yikai-Liao/symusic/tree/main/skills/symusic). Shared behavioral rules across bindings are specified in [`conformance/semantics.md`](https://github.com/Yikai-Liao/symusic/blob/main/conformance/semantics.md). The [architecture](https://github.com/Yikai-Liao/symusic/blob/main/docs/design/architecture.md) explains how the code is organized.

## Agent skill & CLI

The guide pages are bundled as an [agent skill](https://github.com/Yikai-Liao/symusic/tree/main/skills/symusic) for coding agents and exposed through the `symusic` CLI:

```sh
symusic version --json                 # version, active optional backends, C ABI include path
symusic skill show                     # print bundled SKILL.md
symusic skill install --target agents  # copy skill into ./.agents/skills/symusic
```

You can also install directly from GitHub with `npx skills add Yikai-Liao/symusic`, or via `python -m symusic.skill install DIR`.

## Performance

![MIDI parsing benchmark](https://github.com/user-attachments/assets/5f663e4e-9562-436e-8f97-5b62e96d0314)

Parse time on GitHub Actions M1 runners. `mido` parses to event level in pure Python; `pretty_midi` and `miditoolkit` build note-level objects on top of `mido`; `midifile` is C++. Python libraries were timed with `timeit`, C++ libraries with `nanobench` and Julia libraries with `BenchmarkTools`. The scripts are in [symusic-benchmark](https://github.com/Yikai-Liao/symusic-benchmark).

## Contributing

Bug reports, fixes and features are welcome. [CONTRIBUTING.md](https://github.com/Yikai-Liao/symusic/blob/main/CONTRIBUTING.md) covers setup, building, testing and pull requests; planned work and known issues are in [ROADMAP.md](https://github.com/Yikai-Liao/symusic/blob/main/ROADMAP.md). Coding agents start from [AGENTS.md](https://github.com/Yikai-Liao/symusic/blob/main/AGENTS.md).

## Citation

symusic was presented as an [ISMIR 2024 late-breaking demo](https://ismir2024program.ismir.net/lbd_426.html#lbd) ([video](https://www.youtube.com/watch?v=ZGcyyUJ3P6Q), [Bilibili](https://www.bilibili.com/video/BV1mJUaYcEj1)).

```bibtex
@inproceedings{symusic2024,
    title={symusic: A swift and unified toolkit for symbolic music processing},
    author={Yikai Liao, Zhongqi Luo, et al.},
    booktitle={Extended Abstracts for the Late-Breaking Demo Session of the 25th International Society for Music Information Retrieval Conference},
    year={2024},
    url={https://ismir2024program.ismir.net/lbd_426.html#lbd},
}
```

## Acknowledgements

- [minimidi](https://github.com/lzqlzzq/minimidi): fast, lightweight streaming MIDI parsing and writing.
- [nanobind](https://github.com/wjakob/nanobind): C++/Python binding and stub generation.
- [FluidSynth](https://www.fluidsynth.org/): SoundFont 2/3 synthesis in the optional `symusic-fluidsynth` companion.
- [zpp_bits](https://github.com/eyalz800/zpp_bits): fast binary serialization for Python pickling.
- [abcmidi](https://github.com/sshlien/abcmidi): ABC conversion in the optional `symusic-abc` companion.

## License

Core `symusic` is licensed under [MIT](https://github.com/Yikai-Liao/symusic/blob/main/LICENSE). Optional companion packages (`packages/symusic-fluidsynth/`, `packages/symusic-abc/`) carry their own licenses (`LGPL-2.1-or-later` and `GPL-2.0-or-later`).
