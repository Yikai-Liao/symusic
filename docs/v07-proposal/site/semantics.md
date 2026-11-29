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
| **Stable sort keys** | `Note = (time, duration, pitch, velocity)` · **`ControlChange = time`** (preserves same-tick Control Change 64 (CC64) / Bank Select / Registered Parameter Number (RPN) order) · `Track = (is_drum, program, name, note_count)` with Unicode scalar (code point) string comparison across C++, Python, and JS. |
| **`beats()` / `downbeats()`** | Half-open `[start, end())` computed in `f64` quarters (returns 1-D `np.ndarray` in Python, `vec<unit>` in C++); float units (`Quarter`/`Second`) use `1e-4` quarter tolerance (exact `0` for `Tick`) for active meter, equal-time TS ties, change snapping, and upper bound; defaults to `4/4` before first `TimeSignature` (last wins on equal time); compound meter when `num % 3 == 0 && num != 3` (step `12 / den`, `num / 3` beats/bar) else simple (`4 / den`, `num` beats/bar); meter changes snap next beat to `t_ts` and reset bar phase. |
| **Bounds & emptiness** | `start()` / `end()` ignore empty tracks and return `0` when empty; `Score.is_empty()` ignores eventless tracks; `Note.is_silent()` is `duration == 0 \|\| velocity == 0`. |

</template>

<template #midi>

<MidiSynthSvg />

| Area | 0.7 Contract |
|---|---|
| **MIDI export (`to_midi`)** | Checks `tpq 1..32767`, `mspq` (microseconds per quarter) `<= 16,777,215`, non-negative times (`ValueError`), and `Note.end()` `i32`, delta / Meta-SysEx VLQ `>= 2^28`, `ntrks > 65535` (`uint16`), and `MTrk > UINT32_MAX` (`OverflowError`); skips `is_silent()` notes and empty tracks (empty score writes Track 0 + `EndOfTrack`). Drums on channel `9`; melodic tracks rotate `0..8, 10..15` (wrapping without throwing); deterministic same-tick order (Meta: `TimeSig → KeySig → Tempo → Marker`; Tracks: `Name (t=0) → Lyric → BankSelect → PC → CC → PitchBend → NoteOff → NoteOn`). |
| **MIDI import & round-trip** | First-In First-Out (FIFO) pairing per `(channel, pitch)` across Program Change; splits by `(channel, program)` keeping control-only tracks (Bank Select never splits). Standard MIDI 1.0 same-tick `CC0`/`CC32` immediately before `Program Change` attaches to the target `(channel, program)` group (all other controls go to the active program); channel-less `FF 05` lyrics collect per track and attach at track finish to the sole/first note group (else first PC group, else `(0, 0)`); cross-PC `CC64` release stays preserved; invalid UTF-8 decodes via **WHATWG maximal-subpart** `U+FFFD`; invalid Meta events (`SetTempo(0)`, `TimeSig(0)`/`dd>=8`, invalid `KeySig`), **SMF Format 2, and SMPTE raise `ParseError`** regardless of `overflow`. Exact sorted round-trip holds iff tracks are non-empty, no same-pitch nested overlaps exist, and same-tick Bank Selects precede non-Bank-Select CCs. |
| **Universal `Synthesizer` / `RenderOptions` contract** | Applies to all backends: accepts any `Score` unit (`f64` tempo-map conversion), outputs `f32` `(sample_frames, channels)` (stereo default; mono averages L/R), skips `is_silent()` notes, rejects negative times (`ValueError`). Default `ceil((audible_end_sec + tail_seconds) * sample_rate)` frames based on the **latest effective NoteOff** across non-silent notes—extending held notes to their subsequent `CC64 < 64` release on that track while capping unclosed pedals at `note.end()` + finite `tail_seconds` (ignoring empty pedals and late markers/lyrics); `sample_frames = N` outputs exact `N` frames (ignoring `tail_seconds`). Fresh state per call; `clip` render need not match slicing a full render; cross-platform Pulse-Code Modulation (PCM) compared within tolerance. |
| **Backend-specific render rules (`packages/*`)** | **`FluidSynth` (`packages/symusic-fluidsynth/`, LGPL):** isolated channel per track (`<= 256` note-bearing tracks), schedules notes + controls (`CC64`, Bank Select before `Program Change`) + pitch bends reusing MIDI export's instrument-track same-time order (`BankSelect → PC → CC → PitchBend → NoteOff → NoteOn`), melodic bank `CC0` with GM fallback `(bank, program) → (0, program) → (0, 0)` and drum bank `128` locked to `(128, program) → (128, 0)`, default block `B = 64` frames (`1.33 ms @ 48 kHz`, `on = B * ceil(frame / B)`, `off = max(B * ceil(end / B), on + B)`), unclosed `CC64` decays through `tail_seconds`. |
| **WAV encoding** | Validates 1 or 2 channels, `sample_rate > 0`, finite samples; `pcm16` (16-bit PCM, default) clamps to `[-1, 1]`, scales in **`f64`** (`double(clamp) * 32767.0`), and **rounds half away from zero** to `i16`; `float32` raw little-endian; `> 4 GiB` raises `OverflowError`. |

</template>

<template #domains>

| Area | 0.7 Cross-Binding Contract |
|---|---|
| **Numeric input (`Tick` & musical integers)** | C++ takes native `i64` (range-checked before narrowing; callers enable `-Wconversion` for implicit conversion warnings); Python accepts `__index__` integers and rejects floats and `bool` across **all** integer fields (`Tick` and musical integers); JS accepts integer-valued `number` inputs. `Tick` values outside `i32` raise `OverflowError`; musical integers outside domain raise `ValueError`. |
| **Numeric input (`Quarter` / `Second`)** | Accepts finite `f64` (Python rejects `bool`) and rounds to stored `f32` (`Math.fround` in JS); rejects `NaN` / `±Inf` with `ValueError` and finite overflow outside `f32` with `OverflowError`. |
| **Shifting (`shift_*`)** | `shift_time` moves every unique reachable event handle once; `shift_pitch` / `shift_velocity` move every unique reachable `Note` (drums included) once. Atomic rollback on any range/overflow failure. |
| **Pianoroll (`Tick`-only)** | Axes `(mode, pitch, time)` for `Track` and `(mode, track, pitch, time)` for `Score`; half-open `pitch_range = [low, high)`. Validates negative time/duration across **all** notes first (`ValueError`); time length is **`last_note_end + 1`** over `velocity > 0` notes in `pitch_range` (ignoring late non-note events; `1` zero cell if none). Skips `velocity == 0` notes; marks `onset` and `offset` for zero-duration notes; overlap resolves in list order (`encode_velocity` writes velocity else `1`); volume overflow throws `OverflowError`. |
| **Copies, aliasing & `SYMZ v2`** | Counting/render/MIDI/C ABI operate per slot (MIDI & C ABI drop aliases); `shift_*` runs once per unique handle; `sort()` sorts each unique container once; `filtered()`/`filter()` shares selected handles; `copy.deepcopy()`/`score.copy()` detaches from source while preserving internal aliases; `clip`/`adjust_time`/`to`/`resample` return fresh independent elements; `SYMZ v2` pickle (private `zpp_bits` in `bindings/python/`) promises same-version compatibility only (with full `__setstate__` validation). |

</template>
</TabGroup>
