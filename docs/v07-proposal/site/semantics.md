---
title: Shared Rules
---

<TrackBanner
  track="Shared Rules"
  version="All Bindings"
  versionTone="blue"
  title="Shared Cross-Binding Rules"
  summary="Time conversion, clip, numeric domains, pianoroll, MIDI round-trip, and FluidSynth render rules reproduced identically across C++, Python, JavaScript / WebAssembly (WASM), and C99 / Go."
/>

<TabGroup
  :tabs="[
    { id: 'time',    label: 'Time, Conversion & Clip' },
    { id: 'midi',    label: 'MIDI, Preset Fallback & Render' },
    { id: 'domains', label: 'Numeric, Pianoroll & Copies' }
  ]"
>

<template #time>

<ClipTimeline />

| Area | 0.7 Contract |
|---|---|
| **`clip(start, end, head, tail)`** | Half-open `[start, end)` (`head="drop"`, `tail="keep"` default); boundary notes dropped; `start == end` empty; `start > end` raises `ValueError`. Keeps all tracks; carries active Tempo / TimeSignature / KeySignature at `t0` (last on ties) across `[t0, t1)`; filters controls by `[start, end)`. |
| **`f32` storage vs `f64` math** | `Second` step is `3.8 µs` at 60 s and `244 µs` at 3600 s (`0.18` / `11.7` frames @ 48 kHz). Tempo maps and `render()` compute in `f64`; MIDI reader accumulates in `u64`. |
| **`to()` / `resample()`** | Maps onset and end independently, then applies `min_duration`; `Tick` rounds half away from zero; `resample(tpq)` (`tpq` = ticks per quarter) rounds once. Default `120 QPM` (quarters per minute) before first tempo; editing `Second` tempos keeps second coordinates fixed. |
| **`adjust_time(orig, target)`** | Equal-length `>= 2` strictly increasing finite anchors; keeps notes only when both onset and end lie in range; carries active tempo and signatures to `target[0]`. |
| **Stable sort keys** | `Note = (time, duration, pitch, velocity)` · **`ControlChange = time`** (preserves same-tick Control Change 64 (CC64) / Bank Select / Registered Parameter Number (RPN) order) · `Track = (is_drum, program, name, note_count)`. |
| **Bounds & emptiness** | `start()` / `end()` ignore empty tracks and return `0` when empty; `Score.is_empty()` ignores eventless tracks; `Note.is_silent()` is `duration == 0 \|\| velocity == 0`. |

</template>

<template #midi>

<MidiSynthSvg />

| Area | 0.7 Contract |
|---|---|
| **MIDI export (`to_midi`)** | Checks `tpq 1..32767`, `mspq` (microseconds per quarter) `<= 16,777,215`, non-negative times; skips `is_silent()` notes and empty tracks. Drums on channel `9`; melodic tracks rotate `0..8, 10..15` (wrapping without throwing); stably sorts a copy. |
| **MIDI import & round-trip** | First-In First-Out (FIFO) pairing per `(channel, pitch)` across Program Change; splits by `(channel, program)` keeping control-only tracks (Bank Select never splits). Leading controls/Bank Selects arriving on a channel before its first note (or an explicit `FF 20` channel-prefixed lyric) buffer and attach to that channel's initial `Program Change` (so `Track(program=40, controls=[CC0=8 at 0])` round-trips cleanly), channel-less `FF 05` lyrics follow track-level assignment without flushing other channels' pending controls, and cross-Program-Change `CC64` sustain-pedal release stays preserved; Society of Motion Picture and Television Engineers (SMPTE) raises `ParseError`. Exact sorted round-trip holds iff tracks are non-empty and no same-pitch nested overlaps exist. |
| **Universal `Synthesizer` / `RenderOptions` contract** | Applies to all backends: accepts any `Score` unit (`f64` tempo-map conversion), outputs `f32` `(sample_frames, channels)` (stereo default; mono averages L/R), skips `is_silent()` notes, rejects negative times (`ValueError`). Default `ceil((end_sec + tail_seconds) * sample_rate)` frames; `sample_frames = N` outputs exact `N` frames (ignoring `tail_seconds`). Fresh state per call, supports `stop_token` / `AbortSignal`; `clip` render need not match slicing a full render; cross-platform Pulse-Code Modulation (PCM) compared within tolerance. |
| **Backend-specific render rules (`packages/*`)** | **`FluidSynth` (`packages/symusic-fluidsynth/`, LGPL):** isolated channel per track (`<= 256` note-bearing tracks), schedules notes + controls (`CC64`, Bank Select before `Program Change`) + pitch bends, melodic bank `CC0` with GM fallback `(bank, program) → (0, program) → (0, 0)` and drum bank `128` locked to `(128, program) → (128, 0)`, default block `B = 64` frames (`1.33 ms @ 48 kHz`, `on = B * ceil(frame / B)`, `off = max(B * ceil(end / B), on + B)`), unclosed `CC64` decays through `tail_seconds`. **`PrestoSynth` (`packages/prestosynth/`, MIT):** fast notes + bank/program renderer only (no arbitrary CCs, `CC64`, or pitch bends). |
| **WAV encoding** | Validates 1 or 2 channels, `sample_rate > 0`, finite samples; `pcm16` (16-bit PCM, default) clamps `[-1, 1]` × `32767` rounded to nearest; `float32` raw little-endian; `> 4 GiB` raises `OverflowError`. |

</template>

<template #domains>

| Area | 0.7 Cross-Binding Contract |
|---|---|
| **Numeric input (`Tick`)** | C++ accepts `i64` input and Python accepts `__index__` integers and rejects floats and booleans. JS accepts integer-valued `number` inputs (`1` and `1.0` are identical). All three require the stored value to fit `i32`. JS rejects fractional inputs with `TYPE` and out-of-range integers with `OVERFLOW` before narrowing. |
| **Numeric input (`Quarter` / `Second`)** | Accepts finite `f64` and rounds to stored `f32` (`Math.fround` in JS); rejects `NaN` / `±Inf` with `ValueError` and finite overflow outside `f32` with `OverflowError`. |
| **Shifting (`shift_*`)** | `shift_time` moves every reachable event once; `shift_pitch` / `shift_velocity` move every reachable `Note` (drums included) once. Atomic rollback on any range/overflow failure. |
| **Pianoroll (`Tick`-only)** | Axes `(mode, pitch, time)` for `Track` and `(mode, track, pitch, time)` for `Score`; half-open `pitch_range = [low, high)`; time length `end() + 1`. Skips `velocity == 0` notes; marks `onset` and `offset` for zero-duration notes; overlap resolves in list order (`encode_velocity` writes velocity else `1`); volume overflow throws `OverflowError`. |
| **Copies & references** | Deep copies (`copy()` in Python, `clone()` in JS, copy ctor in C++, value copy in Go) share nothing; returning transforms (`clip`, `adjust_time`, `to`, `resample`) always build fresh objects. Reference-semantic bindings (Python via `pyvec v0.2`, JS via native object refs) keep element identity through `sort`/`insert`/`del`; value-semantic bindings (C++, Go, C Application Binary Interface (ABI)) copy by value. |

</template>
</TabGroup>
