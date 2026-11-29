---
title: C++ Core
---

<TrackBanner
  track="symusic::symusic"
  version="0.7 · C++20"
  versionTone="green"
  title="C++ Core"
  summary="100% pure-MIT stdlib-only C++20 public headers (zero GPL/LGPL, zero dlopen/Threads), ValueStorage (std::vector), strict Command-Query Separation (CQS), and companion packages/* over c_score_abi.h."
/>

<div class="rev-strip">
  <span><strong>Direct header &amp; build browser:</strong> <a href="/headers.html#symusic-score">All public headers (<code>include/symusic/*.h</code>)</a> · <a href="/headers.html#layout-symusic">Repo layout (0.6 → 0.7)</a> · <a href="/headers.html#cmake-options">CMake <code>SYMUSIC_*</code> &amp; presets</a> · <a href="/headers.html#meta-standards">Meta-standards &amp; CLI/CI</a></span>
</div>

<TabGroup
  :tabs="[
    { id: 'headers', label: 'Headers & CMake' },
    { id: 'score',   label: 'Score · Track' },
    { id: 'events',  label: 'Events & Validation' },
    { id: 'media',   label: 'Columns · Pianoroll · Synth' }
  ]"
>

<template #headers>

<SideBySide
  oldLabel="0.6 include/symusic/*.h"
  newLabel="0.7 include/symusic/*.h"
  summary="Eliminates transitive third-party includes (fixes host fmt/spdlog One Definition Rule (ODR) clashes, removes zpp_bits & MetaMacro.h)."
>
<template #old>

```cpp
// 0.6 leaked into every consumer translation unit
#include "pyvec.hpp"
#include "minimidi/MiniMidi.hpp"
#include "fmt/core.h"
#include "zpp_bits.h"
#include "prestosynth/synthesizer.h"
#include "MetaMacro.h"
```

</template>
<template #new>

```cpp
// 0.7 includes C++20 standard headers only
#include <cstdint>
#include <filesystem>
#include <iosfwd> // <ostream> stays in .cpp
#include <optional>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <tuple>
#include <vector>
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6 Dual Structs"
  newLabel="0.7 Single Impl + Public using Alias"
  summary="Keeps one internal BasicScore<T, S> (SharedStorage for Python, ValueStorage for C++); public headers expose single-param using Score<T>, removing ScoreNative and to_native()."
>
<template #old>

```cpp
template<TType T>
struct Score {
    i32 ticks_per_quarter;
    shared<vec<shared<Track<T>>>> tracks;
    shared<pyvec<Tempo<T>>> tempos;
};

template<typename T>
struct ScoreNative {
    i32 ticks_per_quarter;
    vec<TrackNative<T>> tracks;
    vec<Tempo<T>> tempos;
};
```

</template>
<template #new>

```cpp
// Single internal implementation (src/score_impl.h, explicitly instantiated)
namespace symusic::detail {
template<TType T, StoragePolicy S>
class BasicScore { /* single class body; see Score · Track tab */ };
}

// Public header (include/symusic/score.h, single template parameter alias)
namespace symusic {
template<TType T = Tick>
using Track = detail::BasicTrack<T, detail::ValueStorage>;

template<TType T = Tick>
using Score = detail::BasicScore<T, detail::ValueStorage>;
}
```

</template>
</SideBySide>

<CmakeFlow />

### Repository Layout & Legacy Cleanup (`symusic`)

```text
include/symusic/            # Pure-MIT public C++20 declarations (stdlib-only) + zero-dep C99 c_score_abi.h (0.7)
src/                        # Pure-MIT C++20 sources + repo-private *_impl.h + private MIDI wire unit (0 GPL/LGPL/dlopen)
bindings/
  python/                   # nanobind + pyvec v0.2 SharedStorage + SYMZ v3 pickle; PEP 562 lazy exports for packages/*
  js/                       # Native TS model + Node/Bun Node-API (N-API) & WebAssembly (WASM) MIDI I/O (0.8+)
  c/                        # Pure-MIT C99 MIDI/WAV engine library (bindings/c/include/symusic_c.h, 0.8+)
  go/                       # Native Go structs + Go-to-C bridge (cgo) over bindings/c (0.8+)
packages/                   # Separately licensed/versioned companion packages (excluded from symusic sdist/CMake & 0.7 promise)
  symusic-fluidsynth/       # LGPL-2.1-or-later FluidSynth 2.6+ backend (pip install "symusic[fluidsynth]", via c_score_abi.h)
  prestosynth/              # MIT fast notes-only PrestoSynth backend (pip install "symusic[prestosynth]", via c_score_abi.h)
  symusic-abc/              # GPL-2.0-or-later ABC backend (pip install "symusic[abc]", subprocess on Python; WASI .wasm on JS)
assets/soundfonts.json      # Declarative SoundFont manifest (IDs, URLs, SHA-384, licenses; shared across synth backends)
conformance/ & testdata/    # Cross-binding semantic contracts & shared MIDI fixtures
bench/ & tools/             # Repeatable microbenchmarks & tools/check.py governance CLI
docs/ & skills/             # Single-owner docs (docs/README.md) & bundled agent skill
CMakePresets.json & cmake/  # Standard presets (dev/debug/asan-ubsan/coverage/release/wasm) + ConfigVersion.cmake
```

<div class="rev-strip">
  <span><strong>Legacy cleanup:</strong> Remove <code>MANIFEST.in</code>, redundant <code>setuptools</code>/<code>scikit-build</code> build deps, <code>include/symusic/vendor/</code>, <code>include/argparse.h</code>, core <code>synth.h</code>, dead <code>unordered_dense.h</code>, and stray <code>pre_commit.sh</code> / <code>build_docs_with_pagefind.sh</code>; package FluidSynth, PrestoSynth, and ABC separately under <code>packages/</code>.</span>
</div>

<DetailBox title="7-Pillar Style Contract, CMake Hygiene & All 7 Verified Header Defects">

| Pillar | Enforceable Contract (`symusic` · `minimidi` · `pyvec` — [full meta-standards & CLI/CI](/headers.html#meta-standards)) |
|---|---|
| **Naming** | `PascalCase` types, `snake_case` functions/members, trailing `_` on private `class` members (`tpq_`), `kPascalCase` constants; no `get_` prefix; uniform `is_empty()` / `is_silent()` / `is_sorted()` (STL `.empty()` on sequence containers only). |
| **Headers** | Public `include/symusic/` uses C++20 stdlib only (`<iosfwd>` in headers, `<ostream>` in `.cpp`); heavy `*_impl.h` live in repo-private `src/` while thin caller-polymorphic templates (`EventColumns::column<I>()`, `for_each`, `events_from_columns`, `shift_time`) remain inline; no `using namespace` in headers; strict include-what-you-use. |
| **Ownership** | Pure `ValueStorage` (`std::vector`) by default; non-owning `std::span` / `std::string_view`, explicit `const std::filesystem::path&`, aggregate `*Options` structs (never bool flag chains). |
| **Errors** | 7-class taxonomy (`invalid_argument`, `ParseError`, `overflow_error`, `out_of_range`, `filesystem_error`, `CancelledError`, `runtime_error`); bans `range_error`, `length_error`, `ios_base::failure`. |
| **Safety** | `[[nodiscard]]`, `const`-correctness, `noexcept` where non-throwing, `std::uninitialized_copy` + `std::launder`, zero union or `reinterpret_cast` type punning, checked wide narrowing. |
| **Integers** | Standalone `minimidi` and `pyvec` use `std::uint*_t` / `std::int*_t`; `symusic` keeps `u8..f64` inside `namespace symusic` and drops `using size_t` pollution. |
| **Tooling & CI** | Identical `.clang-format` / `.clang-tidy`; `-std=c++20 -pedantic-errors -Wall -Wextra -Wpedantic`; `tools/check.py` + `prek` + Continuous Integration (CI) runs AddressSanitizer (ASan) + UndefinedBehaviorSanitizer (UBSan) + 4 consumer tests (`submodule`, `FetchContent`, clean `find_package`, host `fmt`). |

- **C++20 & CMake hygiene**: All three repos stay on C++20 (`std::span` in public headers). Pure-MIT core `symusic`, `minimidi`, and `pyvec` require CMake `3.21+` (`PROJECT_IS_TOP_LEVEL`; only optional `packages/symusic-fluidsynth/` requires `3.25+` for bundled FluidSynth), standardize core options to 7 flags (`SYMUSIC_{BUILD,INSTALL,PYTHON}_*`) + `CMakePresets.json` ([full CMake table](/headers.html#cmake-options)), export `VERSION` + `ConfigVersion.cmake`, drop `LANGUAGES C` from core `project()`, never leak link-time optimization flags onto `INTERFACE`, and move heavy `*_impl.h` / MIDI / `{fmt}` (`FMT_HEADER_ONLY` `PRIVATE` in `src/repr.cpp` so static `libsymusic.a` installs stay 100% self-contained; verified by static + shared `consumer_find_package` calling `score.to_string()`) into `src/` before marking dependencies `PRIVATE`.
- **All 7 verified `07/pr6-api` header audit defects fixed**:
  1. `std::numeric_limits<f32>::min()` → `lowest()` in `Track::end()` / `ops::end()` (fixes all-negative float timestamps).
  2. Fix `HashDuration` concept typo → `HasDuration`.
  3. Remove global `fmt::formatter<std::shared_ptr<T>>` specialization in `repr.h` (host ODR hazard).
  4. Replace `f64` bounds comparison in `checked_event_field` with `std::in_range`.
  5. Wire `MidiReadOptions` through file readers (`read_score()` previously dropped strictness options).
  6. Remove leaked unused `#include "pdqsort.h"` from `ops.h`.
  7. Fix `minimidi` `Message::channel()` on `0xFF` Meta events masking low nibble `0xF` (misassigning lyrics to channel 15).

</DetailBox>

</template>

<template #score>

<div class="rev-strip">
  <span><strong>Single-class note:</strong> Only one template implementation exists (<code>detail::BasicScore&lt;T, S&gt;</code> and <code>detail::BasicTrack&lt;T, S&gt;</code>); public headers export <code>using Score&lt;T = Tick&gt; = detail::BasicScore&lt;T, detail::ValueStorage&gt;</code> (where <code>S::Vec&lt;E&gt;</code> is <code>std::vector&lt;E&gt;</code>), shown in full below.</span>
</div>

<div class="rev-strip">
  <span><strong>In-place (<code>void</code>):</strong> <code>sort</code>, <code>shift_time</code>, <code>shift_pitch</code>, <code>shift_velocity</code> (strong rollback)</span>
  <span><strong>Returning (<code>const</code>):</strong> <code>clip</code>, <code>adjust_time</code>, <code>to&lt;To&gt;</code>, <code>resample</code>, <code>pianoroll</code></span>
  <span><strong>Copying:</strong> C++ copy constructor <code>auto y = x;</code> (no <code>copy()</code> member)</span>
</div>

<SideBySide
  oldLabel="0.6 score.h"
  newLabel="0.7 score.h (BasicScore<T, S> + using Score)"
  summary="Read-only tpq() (ticks per quarter), drops *_inplace / trim / parse<F> / dumps<F>, deletes float overloads for Tick."
>
<template #old>

```cpp
template<TType T>
struct Score {
    i32 ticks_per_quarter;
    shared<vec<shared<Track<T>>>> tracks;
    shared<pyvec<TimeSignature<T>>> time_signatures;
    shared<pyvec<KeySignature<T>>> key_signatures;
    shared<pyvec<Tempo<T>>> tempos;
    shared<pyvec<TextMeta<T>>> markers;

    Score(); // ticks_per_quarter = 0
    explicit Score(i32 tpq);
    Score copy() const;
    Score deepcopy() const;
    template<DataFormat F>
    static Score parse(std::span<const u8>);
    template<DataFormat F>
    vec<u8> dumps() const;

    size_t note_num() const;
    size_t track_num() const;
    bool empty() const;
    vec<unit> get_beats(unit start_time = 0) const;
    vec<unit> get_downbeats(unit start_time = 0) const;

    Score sort(bool reverse = false) const;
    void sort_inplace(bool reverse = false);
    Score clip(unit s, unit e, bool clip_end = false) const;
    void clip_inplace(unit s, unit e, bool clip_end = false);
    Score trim(unit s, unit e, unit min_overlap = 0,
               const std::string& start_mode = "remove",
               const std::string& end_mode = "remove") const;
    Score shift_time(unit offset) const;
    void shift_time_inplace(unit offset);
    Score shift_pitch(i8 offset) const;
    void shift_pitch_inplace(i8 offset);
    Score shift_velocity(i8 offset) const;
    void shift_velocity_inplace(i8 offset);
};
```

</template>
<template #new>

```cpp
// Single template class (public header binds S = ValueStorage -> std::vector)
// time_input_t<T> = i64 for Tick (float overloads = delete), f64 for Quarter/Second
namespace detail {
template<TType T, StoragePolicy S>
class BasicScore {
public:
    using ttype      = T;
    using unit       = typename T::unit;
    using track_type = BasicTrack<T, S>;
    template<typename E> using Vec = typename S::template Vec<E>;
    using TrackVec   = typename S::template TrackVec<T>; // vec<Track> vs shared<vec<shared<Track>>>

    TrackVec tracks;
    Vec<TimeSignature<T>> time_signatures;
    Vec<KeySignature<T>> key_signatures;
    Vec<Tempo<T>> tempos;
    Vec<TextEvent<T>> markers;

    BasicScore() = default;       // tpq() == 960
    explicit BasicScore(i64 tpq); // >= 1; float overload = delete
    BasicScore(i64 tpq, TrackVec, Vec<TimeSignature<T>>,
               Vec<KeySignature<T>>, Vec<Tempo<T>>, Vec<TextEvent<T>>);

    // In-memory codecs (from_*/to_*) vs file I/O (read_*/write_*); no unified from_file/to_file
    // Built-in core MIDI lives on Score (GPL ABC is isolated in packages/symusic-abc/)
    [[nodiscard]] static BasicScore from_midi(
        std::span<const u8>, const MidiReadOptions& = {});
    [[nodiscard]] static BasicScore read_midi(
        const std::filesystem::path&, const MidiReadOptions& = {});
    [[nodiscard]] vec<u8> to_midi() const; // tpq 1..32767
    void write_midi(const std::filesystem::path&) const;

    [[nodiscard]] i32 tpq() const;
    [[nodiscard]] unit start() const;
    [[nodiscard]] unit end() const;
    [[nodiscard]] size_t note_count() const;
    [[nodiscard]] size_t track_count() const;
    [[nodiscard]] bool is_empty() const;
    [[nodiscard]] vec<unit> beats(time_input_t<T> start = 0) const;     // Tick float = delete
    [[nodiscard]] vec<unit> downbeats(time_input_t<T> start = 0) const; // Tick float = delete
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool operator==(const BasicScore& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset); // Tick float = delete
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicScore clip(
        time_input_t<T> s, time_input_t<T> e, const ClipOptions& = {}) const; // Tick float = delete
    [[nodiscard]] BasicScore adjust_time(
        std::span<const unit> orig, std::span<const unit> tgt) const;
    template<TType To>
    [[nodiscard]] BasicScore<To, S> to(time_input_t<To> min_duration = 0) const; // To=Tick float = delete
    [[nodiscard]] BasicScore<Tick, S> resample(i64 tpq, i64 min_duration = 0) const; // float = delete
    [[nodiscard]] ScorePianoroll pianoroll(
        const PianorollOptions& = {}) const requires std::same_as<T, Tick>;
private:
    i32 tpq_ = 960;
};
} // namespace detail
template<TType T = Tick>
using Score = detail::BasicScore<T, detail::ValueStorage>;
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6 track.h"
  newLabel="0.7 track.h (BasicTrack<T, S> + using Track)"
  summary="Drops stored Track::pedals (derived from Control Change 64 (CC64) sustain pedal via pedals()), removes POINTER_METHODS and note_num()."
>
<template #old>

```cpp
template<TType T>
struct Track {
    std::string name;
    u8 program = 0;
    bool is_drum = false;
    shared<pyvec<Note<T>>> notes;
    shared<pyvec<ControlChange<T>>> controls;
    shared<pyvec<PitchBend<T>>> pitch_bends;
    shared<pyvec<Pedal<T>>> pedals; // drifted from CC64
    shared<pyvec<TextMeta<T>>> lyrics;
    POINTER_METHODS(Track)
    size_t note_num() const;
    bool empty() const;
};
```

</template>
<template #new>

```cpp
// Single template struct (public header binds S = ValueStorage)
namespace detail {
template<TType T, StoragePolicy S>
struct BasicTrack {
    using ttype = T;
    using unit  = typename T::unit;
    template<typename E> using Vec = typename S::template Vec<E>;

    std::string name;
    u8 program = 0; // 0..127
    bool is_drum = false;
    Vec<Note<T>> notes;
    Vec<ControlChange<T>> controls;
    Vec<PitchBend<T>> pitch_bends;
    Vec<TextEvent<T>> lyrics;

    BasicTrack() = default;
    BasicTrack(std::string name, i64 program = 0, bool is_drum = false);
    BasicTrack(std::string name, i64 program, bool is_drum,
               Vec<Note<T>>, Vec<ControlChange<T>>, Vec<PitchBend<T>>, Vec<TextEvent<T>>);
    void set_program(i64 value); // 0..127

    [[nodiscard]] unit start() const;
    [[nodiscard]] unit end() const;
    [[nodiscard]] bool is_empty() const;
    [[nodiscard]] vec<Pedal<T>> pedals() const; // derived from CC64
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool operator==(const BasicTrack& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset); // Tick float = delete
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicTrack clip(
        time_input_t<T> s, time_input_t<T> e, const ClipOptions& = {}) const; // Tick float = delete
    [[nodiscard]] BasicTrack adjust_time(
        std::span<const unit> orig, std::span<const unit> tgt) const;
    [[nodiscard]] TrackPianoroll pianoroll(
        const PianorollOptions& = {}) const requires std::same_as<T, Tick>;
};
} // namespace detail
template<TType T = Tick>
using Track = detail::BasicTrack<T, detail::ValueStorage>;
```

</template>
</SideBySide>

<DetailBox title="End-to-End C++20 Diff & Free Functions (sort_events / convert_time)">

<SideBySide oldLabel="0.6 C++" newLabel="0.7 C++20">
<template #old>

```cpp
auto bytes = read_file("piece.mid");
auto shared = Score<Tick>::parse<DataFormat::MIDI>(bytes);
shared.clip_inplace(0, 1920);
ScoreNative<Tick> score = to_native(shared);
NoteArr<Tick> cols(score.tracks[0].notes);
auto midi_out = score.dumps<DataFormat::MIDI>();
Synthesizer synth("gm.sf3", 44100, 4);
psynth::AudioData audio = synth.render(shared, true);
```

</template>
<template #new>

```cpp
auto score = Score<>::read_midi("piece.mid", {.strict = false});
auto tempo = Tempo<>::from_qpm(0, 120.0);
auto window = score.clip(0, 1920, {.tail = ClipMode::Cut});
const Tick::unit orig[] = {0, 960, 1920};
const Tick::unit target[] = {0, 1200, 1920};
auto resampled = window.adjust_time(orig, target).resample(480);
Synthesizer synth("gm.sf3", {
    .sample_rate = 44100,
    .interpolation = SynthInterpolation::Highest,
});
AudioBuffer audio = synth.render(resampled, {.sample_frames = 44100 * 30});
write_wav("out.wav", audio);
```

</template>
</SideBySide>

```cpp
template<TType T>     void sort_tracks(vec<Track<T>>& tracks, SortOrder = SortOrder::Ascending);
template<TimeEvent E> void sort_events(vec<E>& events, SortOrder = SortOrder::Ascending);
template<TimeEvent E> [[nodiscard]] bool is_sorted(std::span<const E>, SortOrder = SortOrder::Ascending);
template<TType To, TType From> [[nodiscard]] typename To::unit      convert_time(time_input_t<From>, const Score<From>&); // From=Tick float = delete
template<TType To, TType From> [[nodiscard]] vec<typename To::unit> convert_times(std::span<const typename From::unit>, const Score<From>&);
```

</DetailBox>

</template>

<template #events>

<NoteLayoutSvg />

| Event (`T = Tick`) | Fields & Defaults | Validated Range | Sort Key | Key 0.7 Change |
|---|---|---|---|---|
| `Note<T>` | `duration{0}`, `pitch{0}`, `velocity{64}` | `duration >= 0`; `pitch / velocity` `0..127` | `(time, duration, pitch, velocity)` | Default velocity `64` (`0x40`); `empty()` → `is_silent()`; drop `start()` |
| `Tempo<T>` | `mspq{500000}` (`i32`, microseconds per quarter) | `mspq >= 1` (`<= 16,777,215` on MIDI) | `time` | Drops 2-arg ctor; use `from_qpm` (quarters per minute) / `from_mspq` |
| `KeySignature<T>` | `fifths{0}` (`i8`), `minor{false}` | `fifths` `-7..7` | `time` | Replaces `key/tonality`; `tonic()` fixes direction & underflow |
| `ControlChange<T>` | `number{0}`, `value{0}` (`u8`) | `0..127` | **`time`** (stable) | Preserves same-tick Control Change 64 (CC64) / Bank Select / Registered Parameter Number (RPN) order |
| `TimeSignature<T>` | `numerator{4}`, `denominator{4}` (`u8`) | `numerator 1..255`; `denominator` power of 2 in `1..128` | `time` | Validates denominator on construction |
| `PitchBend<T>` | `value{0}` (`i32`) | `-8192..8191` | `time` | Checked `i64` input before storing `i32` |
| `TextEvent<T>` | `text{}` (`std::string` UTF-8) | Valid timestamp | `time` | Renamed from `TextMeta`; excluded from `EventColumns` / `to_numpy` |
| `Pedal<T>` | `duration{0}` *(derived only)* | `duration >= 0` | `time` | Never stored; returned by `Track::pedals()` from CC64 |

<SideBySide
  oldLabel="0.6 event.h"
  newLabel="0.7 event.h"
  summary="Checked i64/f64 inputs (Tick float = delete), removes Tempo 2-arg ctor and macro-injected methods."
>
<template #old>

```cpp
template<TType T>
struct Note : TimeStamp<T> {
    unit duration{0};
    i8 pitch{0}, velocity{0};
    Note(unit time, unit duration, i8 pitch, i8 velocity); // wraps!
    unit start() const;
    bool empty() const;
};

template<TType T>
struct Tempo : TimeStamp<T> {
    i32 mspq{};
    Tempo(unit time, i32 mspq); // {0, 120} = 500,000 QPM
    static i32 qpm2mspq(f64 qpm);
    static f64 mspq2qpm(i32 mspq);
    Tempo& set_qpm(f64 qpm);
};

template<TType T>
struct KeySignature : TimeStamp<T> {
    i8 key{0}, tonality{0};
    u8 degree() const { return (key * 5) % 12 + tonality * 12; }
};
```

</template>
<template #new>

```cpp
template<TType T>
struct TimeStamp {
    using ttype = T;
    using unit  = typename T::unit;
    bool operator==(const TimeStamp&) const = default;
}; // empty tag base so numeric events stay std::is_standard_layout and == compiles in C++20

template<TType T> using time_input_t =
    std::conditional_t<std::same_as<T, Tick>, i64, f64>;

template<TType T = Tick>
struct Note : TimeStamp<T> {
    typename T::unit time{0};
    typename T::unit duration{0};
    i8               pitch{0};
    i8               velocity{64};
    Note() = default;
    Note(time_input_t<T> time, time_input_t<T> duration,
         i64 pitch, i64 velocity = 64); // Tick float = delete
    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] bool is_silent() const;
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);
    [[nodiscard]] std::string to_string() const;
    bool operator==(const Note&) const = default;
};

template<TType T = Tick>
struct Tempo : TimeStamp<T> {
    typename T::unit time{0};
    i32              mspq{500000}; // microseconds per quarter
    Tempo() = default; // no 2-arg ctor
    [[nodiscard]] static Tempo from_qpm(time_input_t<T> time, f64 qpm);  // Tick float = delete
    [[nodiscard]] static Tempo from_mspq(time_input_t<T> time, i64 mspq); // Tick float = delete
    [[nodiscard]] static i32 qpm_to_mspq(f64 qpm);
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq);
    [[nodiscard]] f64 qpm() const;
    void set_qpm(f64 qpm);
    [[nodiscard]] std::string to_string() const;
    bool operator==(const Tempo&) const = default;
};

template<TType T = Tick>
struct KeySignature : TimeStamp<T> {
    typename T::unit time{0};
    i8               fifths{0};
    bool             minor{false};
    KeySignature() = default;
    KeySignature(time_input_t<T> time, i64 fifths, bool minor = false); // Tick float = delete
    [[nodiscard]] u8 tonic() const; // floored 0..11
    [[nodiscard]] std::string to_string() const;
    bool operator==(const KeySignature&) const = default;
};
```

</template>
</SideBySide>

### Complete Remaining Event, Time-Unit & Options Declarations (`include/symusic/`)

```cpp
namespace symusic {

struct Tick    : TimeUnit<i32> {};
struct Quarter : TimeUnit<f32> {};
struct Second  : TimeUnit<f32> {};

template<typename T> concept TType       = std::is_base_of_v<TimeUnit<typename T::unit>, T>;
template<typename T> concept TimeEvent   = std::is_base_of_v<TimeStamp<typename T::ttype>, T>;
template<typename T> concept HasDuration = requires(T t) { { t.duration } -> std::convertible_to<typename T::unit>; };

class ParseError     : public std::runtime_error { using std::runtime_error::runtime_error; };
class CancelledError : public std::runtime_error { using std::runtime_error::runtime_error; };

enum class SortOrder     : u8 { Ascending, Descending };
enum class ClipMode      : u8 { Keep, Drop, Cut };
enum class PianorollMode : u8 { Onset, Frame, Offset };
enum class AudioChannels : u8 { Mono = 1, Stereo = 2 };
enum class AudioEncoding : u8 { Pcm16, Float32 };

struct MidiReadOptions {
    bool strict = true;
};

struct ClipOptions {
    ClipMode head = ClipMode::Drop;
    ClipMode tail = ClipMode::Keep;
};
struct PianorollOptions {
    vec<PianorollMode> modes           = {PianorollMode::Frame, PianorollMode::Onset};
    std::pair<u8, u8>  pitch_range     = {0, 128}; // half-open [low, high)
    bool               encode_velocity = false;
};

template<TType T = Tick>
struct Pedal : TimeStamp<T> { // returned by Track::pedals(); never stored
    typename T::unit time{0};
    typename T::unit duration{0};
    Pedal() = default;
    Pedal(time_input_t<T> time, time_input_t<T> duration); // Tick float = delete
    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] std::string to_string() const;
    bool operator==(const Pedal&) const = default;
};

template<TType T = Tick>
struct ControlChange : TimeStamp<T> {
    typename T::unit time{0};
    u8               number{0};
    u8               value{0};
    ControlChange() = default;
    ControlChange(time_input_t<T> time, i64 number, i64 value); // both 0..127; Tick float = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};
    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator); // numerator 1..255; denominator power of 2 in 1..128; Tick float = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};
    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value); // -8192..8191; Tick float = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const PitchBend&) const = default;
};

template<TType T = Tick>
struct TextEvent : TimeStamp<T> {
    typename T::unit time{0};
    std::string      text{}; // UTF-8
    TextEvent() = default;
    TextEvent(time_input_t<T> time, std::string text); // Tick float = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const TextEvent&) const = default;
};

template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset); // Tick float overload = delete

} // namespace symusic
```

</template>

<template #media>

<SideBySide
  oldLabel="0.6 soa.h & pianoroll.h"
  newLabel="0.7 EventColumns<E> & vec<u8> Pianoroll"
  summary="One validated EventColumns<E> replaces 8 *Arr structs; Pianoroll switches to vec<u8> + O(1) take()."
>
<template #old>

```cpp
template<TType T> struct NoteArr {
    vec<unit> time, duration;
    vec<i8> pitch, velocity;
    vec<Note<T>> to_vec() const; // unchecked
    pyvec<Note<T>> to_pyvec() const;
};

class TrackPianoroll {
    std::unique_ptr<pianoroll_t[]> dataPtr;
public:
    pianoroll_t* release(); // manual delete[]!
    pianoroll_t* operator()(size_t m, size_t p, size_t t);
    pianoroll_t get(size_t m, size_t p, size_t t);
};
```

</template>
<template #new>

```cpp
// Numeric events only (excludes TextEvent; KeySignature::minor stored as u8 to avoid std::vector<bool>)
template<typename E>
concept ColumnEvent = TimeEvent<E> && !std::same_as<E, TextEvent<typename E::ttype>>;

template<ColumnEvent E> class EventColumns {
public:
    explicit EventColumns(std::span<const E>);
    [[nodiscard]] size_t size() const noexcept;
    template<size_t I> [[nodiscard]] auto& column() noexcept;
    template<size_t I> [[nodiscard]] const auto& column() const noexcept;
    void for_each(auto&& visit);
    void for_each(auto&& visit) const;
    [[nodiscard]] vec<E> to_events() const; // validates all rows
};
template<ColumnEvent E, typename... Spans>
[[nodiscard]] vec<E> events_from_columns(Spans... columns);

// 0.7 Zero-dependency Array of Structures (AoS) C99 interchange protocol (include/symusic/c_score_abi.h)
class OwnedCScore { // move-only Resource Acquisition Is Initialization (RAII) owner; safe across threads & PyCapsule
public:
    OwnedCScore(OwnedCScore&&) noexcept;
    OwnedCScore& operator=(OwnedCScore&&) noexcept;
    ~OwnedCScore() noexcept;
    [[nodiscard]] const SymusicCScore* get() const noexcept;
    [[nodiscard]] SymusicCScore        release_ownership() && noexcept;
};
class CScoreView { // non-copyable, non-movable scoped view (no release_ownership)
public:
    CScoreView(const CScoreView&) = delete;
    CScoreView(CScoreView&&)      = delete;
    ~CScoreView() noexcept;
    [[nodiscard]] const SymusicCScore* get() const noexcept;
};
template<TType T>
[[nodiscard]] OwnedCScore into_c_score(Score<T>&&);            // zero-copy owning move
template<TType T>
[[nodiscard]] CScoreView borrow_c_score(const Score<T>&);      // scoped borrow (score must stay alive & unmutated)
template<TType T>
CScoreView borrow_c_score(const Score<T>&&) = delete;          // blocks temporaries
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore&); // borrowing: ttype == T (else invalid_argument); NEVER invokes release()
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(OwnedCScore&&);        // consuming: ttype == T (else invalid_argument); RAII releases once (even on throw)

class TrackPianoroll { // (mode, pitch, time)
public:
    TrackPianoroll(size_t mode_dim, size_t pitch_dim, size_t time_dim);
    [[nodiscard]] pianoroll_t* data() noexcept;
    [[nodiscard]] const pianoroll_t* data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t> span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t& operator()(size_t m, size_t p, size_t t);
    [[nodiscard]] const pianoroll_t& operator()(size_t m, size_t p, size_t t) const;
    [[nodiscard]] pianoroll_t get(size_t m, size_t p, size_t t) const;
    void set(size_t m, size_t p, size_t start, size_t duration, pianoroll_t val);
    void clear() noexcept;
    [[nodiscard]] std::tuple<size_t, size_t, size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t> take() && noexcept; // O(1) move
};

class ScorePianoroll { // (mode, track, pitch, time)
public:
    ScorePianoroll(size_t mode_dim, size_t track_dim, size_t pitch_dim, size_t time_dim);
    [[nodiscard]] pianoroll_t* data() noexcept;
    [[nodiscard]] const pianoroll_t* data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t> span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t& operator()(size_t m, size_t trk, size_t p, size_t t);
    [[nodiscard]] const pianoroll_t& operator()(size_t m, size_t trk, size_t p, size_t t) const;
    [[nodiscard]] pianoroll_t get(size_t m, size_t trk, size_t p, size_t t) const;
    void set(size_t m, size_t trk, size_t p, size_t start, size_t duration, pianoroll_t val);
    void clear() noexcept;
    [[nodiscard]] std::tuple<size_t, size_t, size_t, size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t> take() && noexcept;
};
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6 synth.h (hard-linked prestosynth)"
  newLabel="0.7 audio.h (pure-MIT WAV & RenderOptions)"
  summary="Core stays 100% pure MIT with zero-dep WAV (16-bit Pulse-Code Modulation (PCM) default) and shared RenderOptions; concrete FluidSynth / PrestoSynth engines move to packages/{symusic-fluidsynth,prestosynth}/ over c_score_abi.h."
>
<template #old>

```cpp
#include "prestosynth/synthesizer.h"

class Synthesizer {
    psynth::Synthesizer synthesizer;
public:
    Synthesizer(const std::filesystem::path& soundfont_path,
                u32 sample_rate, u8 quality);
    // Notes only; (channels, samples)
    template<TType T>
    psynth::AudioData render(const Score<T>&, bool stereo);
};
```

</template>
<template #new>

```cpp
// Pure-MIT core (include/symusic/audio.h): zero dlopen, zero Threads, zero LGPL
struct RenderOptions {
    AudioChannels         channels      = AudioChannels::Stereo;
    std::optional<size_t> sample_frames = {}; // exact frame length
    f64                   tail_seconds  = 1.0;
    std::stop_token       stop_token    = {}; // CancelledError
};

struct AudioBuffer {
    vec<f32> samples;          // interleaved (frames * channels)
    size_t   channels    = 0;
    int      sample_rate = 0;

    [[nodiscard]] size_t  sample_frames() const;
    [[nodiscard]] vec<u8> to_wav(AudioEncoding = AudioEncoding::Pcm16) const;
};

[[nodiscard]] vec<u8> to_wav(std::span<const f32> samples, int sample_rate,
                             AudioChannels, AudioEncoding = AudioEncoding::Pcm16);
void write_wav(const std::filesystem::path&, const AudioBuffer&,
               AudioEncoding = AudioEncoding::Pcm16);
void write_wav(const std::filesystem::path&, std::span<const f32> samples,
               int sample_rate, AudioChannels, AudioEncoding = AudioEncoding::Pcm16);

// Concrete synth backends live in independently versioned companion packages (outside 0.7 core promise):
//   packages/symusic-fluidsynth/  (LGPL-2.1-or-later, consumes SymusicCScore zero-copy)
//   packages/prestosynth/ (MIT,               consumes SymusicCScore zero-copy)
```

</template>
</SideBySide>

<DetailBox title="Companion packages/ Isolation, SoundFont Manifest & Stability Boundary">

- **100% pure-MIT core**: Core `symusic` drops `dlopen`, `Threads`, FluidSynth, PrestoSynth, and `abcmidi` completely—leaving only 7 core CMake options and a ~1–2 MB default Python wheel.
- **Companion `packages/` (outside core 0.7 stability promise)**: `packages/symusic-fluidsynth/` (LGPL-2.1-or-later, PR #132 FluidSynth 2.6+ + `fluidsynth.wasm` seam), `packages/prestosynth/` (MIT fast notes-only renderer), and `packages/symusic-abc/` (GPL-2.0-or-later, per-call subprocess on Python / WASI `.wasm` on JS) each ship independent `LICENSE` / `pyproject.toml` / `CMakeLists.txt` and interchange with core `symusic` zero-copy over `c_score_abi.h` (or MIDI).
- **`assets/soundfonts.json`**: Keeps `libcurl` and HTTPS / Transport Layer Security (TLS) out of core; one declarative JSON manifest (preset ID, URL, SHA-384 digest, license) is shared across every SoundFont synth backend.

</DetailBox>

</template>
</TabGroup>
