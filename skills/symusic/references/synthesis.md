# Synthesis and WAV

Core `symusic` provides zero-dependency WAV encoding (`write_wav`, `to_wav`), cached SoundFont preset downloads (`download_soundfont`), and the `Synthesizer` typing protocol. Full SoundFont rendering lives in the optional `symusic[fluidsynth]` package (`symusic-fluidsynth`, LGPL-2.1-or-later, powered by FluidSynth 2.6+):

```bash
pip install "symusic[fluidsynth]"
```

<!-- docs-test: skip, requires optional symusic[fluidsynth] extra and SoundFont download -->
```python
from symusic import FluidSynth, Score, download_soundfont, write_wav

rate = 48000
score = Score.read_midi("song.mid")
synth = FluidSynth(download_soundfont(), sample_rate=rate)
audio = synth.render(score)  # float32 (sample_frames, 2)
print(audio.dtype, audio.shape)
write_wav("song.wav", audio, rate)

# Exact 30-second soundtrack regardless of score length
soundtrack = synth.render(score, sample_frames=30 * rate)
```

## SoundFonts

`download_soundfont(name="musescore_general_sf3", *, cache_dir=None, force=False)` downloads a cataloged SoundFont preset once into the user cache directory using stdlib HTTPS, verifies its SHA-384 digest atomically, and returns a `pathlib.Path`:

- `"musescore_general_sf3"` (default, ~38 MB, compressed SF3)
- `"musescore_general_sf2"` (uncompressed SF2)

Pass `cache_dir` to store presets in a project or container directory so offline machines need no network access at render time, or pass any local `.sf2`/`.sf3` path directly to `FluidSynth(soundfont=path, ...)`. `FluidSynth` accepts `soundfont` positionally and all other options (`sample_rate`, `gain`, `polyphony`, `interpolation`, `cpu_cores`, `reverb`, `chorus`, `library_path`) by keyword only. Reuse one `FluidSynth` instance across scores.

## What is rendered

- `render(score, *, channels=2, sample_frames=None, tail_seconds=1.0)` accepts a `Score` in `Tick`, `Quarter` or `Second` and converts `Tick`/`Quarter` times directly to sample frames in `float64` through the tempo map. Any negative event time raises `ValueError`.
- `FluidSynth` renders notes, pitch bends and control changes — including `CC64` sustain pedals, `CC0` Bank Select, volume (`CC7`), pan (`CC10`) and other MIDI controllers. Silent notes (`velocity == 0` or `duration == 0`) are skipped.
- Each track renders on its own synthesizer channel so tracks never share controller state; a score with more than 256 note-bearing tracks raises `ValueError`.
- Melodic tracks start at bank `0`, update bank from `CC0`, and fall back from `(bank, program)` to `(0, program)` then `(0, 0)`. Drum tracks stay locked on bank `128`, falling back to `(128, 0)` (staying silent if absent).
- With `sample_frames=N`, the output has exactly `N` frames (`tail_seconds` is ignored). Without `sample_frames`, synthesis extends `tail_seconds` (default `1.0`) past the last scheduled event (including sustain release).
- `render()` snapshots the score and releases the GIL while synthesizing, so concurrent renders on one `FluidSynth` instance are safe while nothing mutates `score`. Rendering a `clip()` omits pre-window notes, controller state and reverb tails; slice a full render when audio must match.

## Output and WAV

`render()` returns a C-contiguous `float32` NumPy array of shape `(sample_frames, channels)` — `(sample_frames, 2)` for stereo (`channels=2`) and `(sample_frames, 1)` for mono (`channels=1`). Samples are not normalized and can exceed `[-1, 1]` when many notes sound together; adjust `gain` or scale before 16-bit output.

`write_wav(path, audio, sample_rate, *, encoding="pcm16")` and `to_wav(audio, sample_rate, *, encoding="pcm16")` live in pure-MIT core `symusic` with no extra dependencies. `audio` must be 2-D `(sample_frames, channels)` with 1 or 2 channels and finite samples; `encoding="pcm16"` clamps to `[-1, 1]` and rounds half away from zero to 16-bit PCM, and `encoding="float32"` writes IEEE 32-bit float samples:

```python
import numpy as np
from symusic import to_wav, write_wav

rate = 48000
t = np.arange(rate // 4, dtype=np.float32) / rate
mono = (0.25 * np.sin(2 * np.pi * 440.0 * t))[:, None]
wav_bytes = to_wav(mono, rate, encoding="pcm16")
assert wav_bytes[:4] == b"RIFF"
write_wav("tone.wav", mono, rate, encoding="float32")
```

For FLAC, OGG, Opus or MP3 output, pass the same `(sample_frames, channels)` `float32` array to `soundfile.write` (not a dependency of symusic).
