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
| **`f32` storage vs `f64` math** | `Second` step is `3.8 µs` at 60 s and `244 µs` at 3600 s (`0.18` / `11.7` frames @ 48 kHz). Tempo-map arithmetic runs in `f64`. Rendering maps a `Tick` time to a sample frame in `f64` directly, without passing through an `f32` second. MIDI reader accumulates in `u64`. |
| **`to()` / `resample()`** | Maps onset and end independently, then applies `min_duration`; `Tick` rounds half away from zero; `resample(tpq)` (`tpq` = ticks per quarter) rounds once. Time `0` maps to `0` in every unit, and other times integrate the tempo map outward from zero. Default `120 QPM` (quarters per minute) before first tempo; editing `Second` tempos keeps second coordinates fixed. |
| **`adjust_time(orig, target)`** | Equal-length `>= 2` strictly increasing finite anchors; keeps notes only when both onset and end lie in range; carries active tempo and signatures to `target[0]`. |
| **Stable sort keys** | `Note = (time, duration, pitch, velocity)` · **`ControlChange = time`** (preserves same-tick Control Change 64 (CC64) / Bank Select / Registered Parameter Number (RPN) order) · `Track = (is_drum, program, name, note_count)` with Unicode scalar (code point) string comparison across C++, Python, and JS. |
| **`beats()` / `downbeats()`** | Half-open `[start, end())` computed in `f64` quarters (returns 1-D `np.ndarray` in Python, `vec<unit>` in C++); float units (`Quarter`/`Second`) use `1e-4` quarter tolerance (exact `0` for `Tick`) for active meter, equal-time TS ties, change snapping, and upper bound; equal-time grouping compares each `TimeSignature` with the first event of its group, so the tolerance does not chain; defaults to `4/4` before first `TimeSignature` (last wins on equal time); compound meter when `num % 3 == 0 && num != 3` (step `12 / den`, `num / 3` beats/bar) else simple (`4 / den`, `num` beats/bar); meter changes snap next beat to `t_ts` and reset bar phase. |
| **Bounds & emptiness** | `start()` / `end()` ignore empty tracks and return `0` when empty; `Track::end` and `ops::end` use `std::numeric_limits<f32>::lowest()` for negative floating-point timestamps; `Score.is_empty()` ignores eventless tracks; `Note.is_silent()` is `duration == 0 \|\| velocity == 0`. |

</template>

<template #midi>

<MidiSynthSvg />

| Area | 0.7 Contract |
|---|---|
| **MIDI export (`to_midi`)** | Checks `tpq 1..32767`, `mspq` (microseconds per quarter) `<= 16,777,215`, non-negative times (`ValueError`), and `Note.end()` `i32`, delta / Meta-SysEx VLQ `>= 2^28`, `ntrks > 65535` (`uint16`), and `MTrk > UINT32_MAX` (`OverflowError`); skips `is_silent()` notes, lyrics and markers with empty text, and tracks without exportable events. An exportable event is a non-silent note, control, pitch bend or non-empty lyric. An empty score writes Track 0 + `EndOfTrack`. Drums on channel `9`; melodic tracks rotate `0..8, 10..15` (wrapping without throwing); deterministic same-tick order (Meta: `TimeSig → KeySig → Tempo → Marker`; Tracks: `Name (t=0) → Lyric → BankSelect → PC → CC → PitchBend → NoteOff → NoteOn`). |
| **MIDI import & round-trip** | First-In First-Out (FIFO) pairing per `(channel, pitch)` across Program Change; splits by `(channel, program)` (Bank Select never splits). A group with controls or pitch bends but no notes still becomes a track. The tracks split from one MIDI track appear in ascending `(channel, program)` order and all take its Track Name (`FF 03`); MIDI tracks keep file order. Standard MIDI 1.0 same-tick `CC0`/`CC32` immediately before `Program Change` attaches to the target `(channel, program)` group; lyrics collect per MIDI track, whether or not an `FF 20` MIDI Channel Prefix precedes them, and never interact with channel control state. At track finish they attach to the MIDI track’s first note-bearing `(channel, program)` group, the one whose first note comes earliest (or, if none, its first `Program Change` group, else `(0, 0)`). Lyrics and markers whose text is empty after decoding are skipped on import. After a `CC64 >= 64` press, every `CC64` on that channel goes to the group that received the press, across Program Changes, until a `CC64 < 64` release, which also goes there. Other controls and pitch bends follow the channel’s current group; Set Tempo, Time Signature, Key Signature and Marker (`FF 06`) events from any MIDI track go to the score’s lists, stably sorted by time. Other Meta and all SysEx events are dropped. Valid UTF-8, including a leading `U+FEFF`, is preserved; invalid UTF-8 decodes via **WHATWG maximal-subpart** `U+FFFD`. The first byte after a delta decides framing: a byte above 127 is a status byte, and any other byte starts a running-status message. The `overflow` option applies to the remaining channel data bytes; invalid Meta events (`SetTempo(0)`, `TimeSig(0)`/`dd>=8`, invalid `KeySig`), **SMF Format 2, and SMPTE raise `ParseError`** regardless of `overflow`. The sorted round trip gives the source score without its silent notes and its empty-text lyrics and markers, provided every track holds at least one exportable event, no same-pitch nested overlaps exist, and same-tick Bank Selects precede non-Bank-Select CCs. |
| **Universal `Synthesizer` / `RenderOptions` contract** | Applies to all backends: accepts any `Score` unit (`f64` tempo-map conversion), outputs `f32` `(sample_frames, channels)` (stereo default; mono averages L/R), skips `is_silent()` notes, rejects negative times (`ValueError`). With `sample_frames = N`, the output has exactly `N` frames: events at or after `N` do not sound, notes still sounding at `N` stop at `N` without a fade, `tail_seconds` is ignored, and an empty score gives `N` frames of silence. Without `sample_frames`, the backend chooses the length and renders `tail_seconds` after the last event it schedules. Every render starts from fresh synthesizer state, so concurrent renders on one synthesizer are safe while nothing mutates `score`; `clip` render need not match slicing a full render; output is not bit-exact across platforms. |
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
| **Copies, aliasing & `SYMZ v2`** | Counting/render/MIDI/C ABI operate per slot (MIDI & C ABI drop aliases); `shift_*` runs once per unique handle; `sort()` sorts each unique container once; `filtered()`/`filter()` shares selected handles; `copy.deepcopy()`/`score.copy()` detaches from source while preserving internal aliases; `clip`/`adjust_time`/`to`/`resample` return fresh independent elements; `SYMZ v2` pickle (private `zpp_bits` in `bindings/python/`) promises same-version compatibility only; its header carries schema version `2` and `__setstate__` rejects any other schema version with `ValueError`. |

</template>
</TabGroup>
