---
title: C++ Core
---

<TrackBanner
  track="symusic::symusic"
  version="0.7 · C++20"
  versionTone="green"
  title="C++ Core"
  summary="Pure-MIT static-only stdlib-only C++20 public headers (zero GPL/LGPL, zero dlopen/Threads), ValueStorage (std::vector), strict Command-Query Separation (CQS), and companion packages/* over frozen v1 c_score_abi.h."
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
// Complete class declarations live in include/symusic/ (stdlib-only);
// out-of-line member definitions live in repo-private src/score_impl.h (explicitly instantiated in static symusic::symusic)
namespace symusic::detail {
template<TType T, StoragePolicy S>
class BasicScore { /* complete class declaration; see Score · Track tab */ };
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
include/symusic/            # Pure-MIT public C++20 declarations (stdlib-only) + frozen v1 C99 c_score_abi.h & c_score.h (0.7)
src/                        # Pure-MIT static C++20 sources + repo-private *_impl.h + private MIDI wire unit (0 GPL/LGPL/dlopen)
bindings/
  python/                   # nanobind + pyvec v0.2 SharedStorage + private zpp_bits SYMZ v2 pickle; PEP 562 lazy exports for packages/*
  js/                       # TypeScript model + Wasm MIDI I/O on Node.js, Bun and browsers (0.8+)
  c/                        # Pure-MIT C99 MIDI/WAV engine library (bindings/c/include/symusic_c.h, 0.8+)
  go/                       # Native Go structs + Go-to-C bridge (cgo) over bindings/c (0.8+)
packages/                   # Separately licensed/versioned companion packages (excluded from symusic sdist/CMake & 0.7 promise)
  symusic-fluidsynth/       # LGPL-2.1-or-later FluidSynth 2.6+ backend (pip install "symusic[fluidsynth]", via c_score_abi.h)
  symusic-abc/              # GPL-2.0-or-later ABC backend (pip install "symusic[abc]", zero-/tmp pipe subprocess + memfs overlay; WASI .wasm on JS)
assets/soundfonts.json      # Declarative SoundFont manifest (IDs, URLs, SHA-384, licenses; shared across synth backends)
conformance/ & testdata/    # Cross-binding semantic spec (conformance/semantics.md) & shared MIDI fixtures
bench/                      # Repeatable microbenchmarks
docs/ & skills/             # Single-owner docs (docs/README.md) & bundled agent skill
CMakePresets.json & cmake/  # Standard presets (dev/debug/asan-ubsan/coverage/release/wasm) + ConfigVersion.cmake
```

<div class="rev-strip">
  <span><strong>Legacy cleanup:</strong> Remove <code>MANIFEST.in</code>, redundant <code>setuptools</code>/<code>scikit-build</code> build deps, <code>3rdparty/prestosynth</code>, <code>include/symusic/vendor/</code>, <code>include/argparse.h</code>, core <code>synth.h</code>, dead <code>unordered_dense.h</code>, and stray <code>pre_commit.sh</code> / <code>build_docs_with_pagefind.sh</code>; package FluidSynth and ABC separately under <code>packages/</code>.</span>
</div>

<DetailBox title="7-Pillar Style Contract, CMake Hygiene">

| Pillar | Enforceable Contract (`symusic` · `minimidi` · `pyvec` — [full meta-standards & CLI/CI](/headers.html#meta-standards)) |
|---|---|
| **Naming** | `PascalCase` types, `snake_case` functions/members, trailing `_` on private `class` members (`tpq_`), `kPascalCase` constants; no `get_` prefix; uniform `is_empty()` / `is_silent()` / `is_sorted()` (STL `.empty()` on sequence containers only). |
| **Headers** | Public `include/symusic/` uses C++20 stdlib only (`<iosfwd>` in headers, `<ostream>` in `.cpp`); heavy `*_impl.h` and `shift_time` live in repo-private `src/` while `EventColumns<E>` and `events_from_columns` stay header-only inline; no `using namespace` in headers; strict include-what-you-use. `repr.h` has no global `fmt::formatter<std::shared_ptr<T>>` specialization, which is an ODR hazard for host projects using `fmt`. |
| **Ownership** | Pure `ValueStorage` (`std::vector`) by default; non-owning `std::span` / `std::string_view`, explicit `const std::filesystem::path&`, aggregate `*Options` structs (never bool flag chains). |
| **Errors** | 8-class taxonomy (`invalid_argument`, `ParseError`, `overflow_error`, `out_of_range`, `filesystem_error`, `runtime_error`, `std::logic_error` (only for calls on a consumed `minimidi::MidiFileWriter`), implicit `bad_alloc`); bans `range_error`, `length_error`, `ios_base::failure`. |
| **Safety** | `[[nodiscard]]`, `const`-correctness, `noexcept` where non-throwing, `std::uninitialized_copy` + `std::launder`, zero union or `reinterpret_cast` type punning, checked wide narrowing. |
| **Integers** | Standalone `minimidi` and `pyvec` use `std::uint*_t` / `std::int*_t`; `symusic` keeps `u8..f64` inside `namespace symusic` and drops `using size_t` pollution. |
| **Tooling & CI** | Identical `.clang-format` / `.clang-tidy`; `-std=c++20 -pedantic-errors -Wall -Wextra -Wpedantic`; `clice` + `ruff` + `mypy`/`pyright` + CMake stdlib-only header compile test + AddressSanitizer (ASan) + UndefinedBehaviorSanitizer (UBSan) + 4 static consumer tests (`submodule`, `FetchContent`, clean `find_package`, host `fmt`). |

- **C++20 & CMake hygiene**: All three repos stay on C++20 (`std::span` in public headers). Pure-MIT static core `symusic`, `minimidi`, and `pyvec` require CMake `3.21+` (`PROJECT_IS_TOP_LEVEL`; only optional `packages/symusic-fluidsynth/` requires `3.25+` for bundled FluidSynth), use six core options in 0.7 and add `SYMUSIC_BUILD_C_API` in 0.8 + `CMakePresets.json` ([full CMake table](/headers.html#cmake-options)), export `VERSION` + `ConfigVersion.cmake`, drop `LANGUAGES C` from core `project()`, never leak link-time optimization flags onto `INTERFACE`, and move heavy `*_impl.h` / MIDI / `{fmt}` (`FMT_HEADER_ONLY` `PRIVATE` in `src/repr.cpp` so static `libsymusic.a` installs stay self-contained; verified by static `consumer_find_package` calling `score.to_string()`) into `src/` before marking dependencies `PRIVATE`.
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
  summary="Read-only tpq() (ticks per quarter), drops *_inplace / trim / parse<F> / dumps<F>, takes range-checked native i64/f64 time inputs."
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
// time_input_t<T> = i64 for Tick, f64 for Quarter/Second (range-checked before narrowing)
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
    explicit BasicScore(i64 tpq); // >= 1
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
    [[nodiscard]] std::size_t note_count() const;
    [[nodiscard]] std::size_t track_count() const;
    [[nodiscard]] bool is_empty() const;
    [[nodiscard]] vec<unit> beats(time_input_t<T> start = 0) const;
    [[nodiscard]] vec<unit> downbeats(time_input_t<T> start = 0) const;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool operator==(const BasicScore& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicScore clip(
        time_input_t<T> s, time_input_t<T> e, const ClipOptions& = {}) const;
    [[nodiscard]] BasicScore adjust_time(
        std::span<const unit> orig, std::span<const unit> tgt) const;
    template<TType To>
    [[nodiscard]] BasicScore<To, S> to(time_input_t<To> min_duration = 0) const;
    [[nodiscard]] BasicScore<Tick, S> resample(i64 tpq, i64 min_duration = 0) const;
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
    explicit BasicTrack(std::string name, i64 program = 0, bool is_drum = false);
    BasicTrack(std::string name, i64 program, bool is_drum,
               Vec<Note<T>>, Vec<ControlChange<T>>, Vec<PitchBend<T>>, Vec<TextEvent<T>>);

    [[nodiscard]] unit start() const;
    [[nodiscard]] unit end() const;
    [[nodiscard]] bool is_empty() const;
    [[nodiscard]] vec<Pedal<T>> pedals() const; // derived from CC64
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool operator==(const BasicTrack& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicTrack clip(
        time_input_t<T> s, time_input_t<T> e, const ClipOptions& = {}) const;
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
auto score = Score<>::read_midi("piece.mid", {.overflow = ByteOverflow::Clamp});
auto tempo = Tempo<>::from_qpm(0, 120.0);
auto window = score.clip(0, 1920, {.tail = ClipMode::Cut});
const Tick::unit orig[] = {0, 960, 1920};
const Tick::unit target[] = {0, 1200, 1920};
auto resampled = window.adjust_time(orig, target).resample(480);
// Optional companion package (packages/symusic-fluidsynth/, copying snapshot via c_score_abi.h)
symusic::fluidsynth::FluidSynth synth("gm.sf3", {
    .sample_rate = 44100,
    .interpolation = symusic::fluidsynth::Interpolation::Highest,
});
auto snap = to_c_score(resampled);
AudioBuffer audio = synth.render(*snap.get(), {.sample_frames = 44100 * 30});
write_wav("out.wav", audio); // pure-MIT core WAV writer
```

</template>
</SideBySide>

```cpp
template<TType T>     void sort_tracks(vec<Track<T>>& tracks, SortOrder = SortOrder::Ascending);
template<TimeEvent E> void sort_events(vec<E>& events, SortOrder = SortOrder::Ascending);
template<TimeEvent E> [[nodiscard]] bool is_sorted(std::span<const E>, SortOrder = SortOrder::Ascending);
template<TType To, TType From> [[nodiscard]] typename To::unit      convert_time(time_input_t<From>, const Score<From>&);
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
  summary="Checked native i64/f64 inputs (range-validated before narrowing), removes Tempo 2-arg ctor and macro-injected methods."
>
<template #old>

```cpp
template<TType T>
struct Note : TimeStamp<T> {
    unit duration{0};
    i8 pitch{0}, velocity{0};
    Note(unit time, unit duration, i8 pitch, i8 velocity); // wraps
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
         i64 pitch, i64 velocity = 64); // range-checked before narrowing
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
    [[nodiscard]] static Tempo from_qpm(time_input_t<T> time, f64 qpm);
    [[nodiscard]] static Tempo from_mspq(time_input_t<T> time, i64 mspq);
    [[nodiscard]] static i32 qpm_to_mspq(f64 qpm);
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq); // inline constexpr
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
    KeySignature(time_input_t<T> time, i64 fifths, bool minor = false);
    [[nodiscard]] u8 tonic() const; // floored 0..11
    [[nodiscard]] std::string to_string() const;
    bool operator==(const KeySignature&) const = default;
};
```

</template>
</SideBySide>

### Complete Remaining Event, Time-Unit & Options Declarations (`include/symusic/`)

Compare integers with `std::in_range` in `checked_event_field`.

```cpp
namespace symusic {

struct Tick    : TimeUnit<i32> {};
struct Quarter : TimeUnit<f32> {};
struct Second  : TimeUnit<f32> {};

// Closed unit & event concepts: reject custom subclasses at compile time (never link time)
template<typename T> concept TType = std::same_as<T, Tick> || std::same_as<T, Quarter> || std::same_as<T, Second>;
template<typename E> concept TimeEvent = requires { typename E::ttype; } && TType<typename E::ttype> && (
    std::same_as<E, Note<typename E::ttype>> || std::same_as<E, Pedal<typename E::ttype>>
    || std::same_as<E, ControlChange<typename E::ttype>> || std::same_as<E, TimeSignature<typename E::ttype>>
    || std::same_as<E, KeySignature<typename E::ttype>> || std::same_as<E, Tempo<typename E::ttype>>
    || std::same_as<E, PitchBend<typename E::ttype>> || std::same_as<E, TextEvent<typename E::ttype>>);
template<typename T> concept HasDuration = TimeEvent<T> && requires(T t) { { t.duration } -> std::convertible_to<typename T::unit>; };

class ParseError : public std::runtime_error { using std::runtime_error::runtime_error; };

enum class SortOrder     : u8 { Ascending, Descending };
enum class ByteOverflow  : u8 { Raise, Clamp };
enum class ClipMode      : u8 { Keep, Drop, Cut };
enum class PianorollMode : u8 { Onset, Frame, Offset };
enum class AudioChannels : u8 { Mono = 1, Stereo = 2 };
enum class AudioEncoding : u8 { Pcm16, Float32 };

struct MidiReadOptions {
    ByteOverflow overflow = ByteOverflow::Raise;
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
    Pedal(time_input_t<T> time, time_input_t<T> duration);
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
    ControlChange(time_input_t<T> time, i64 number, i64 value); // both 0..127
    [[nodiscard]] std::string to_string() const;
    bool operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};
    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator); // numerator 1..255; denominator power of 2 in 1..128
    [[nodiscard]] std::string to_string() const;
    bool operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};
    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value); // -8192..8191
    [[nodiscard]] std::string to_string() const;
    bool operator==(const PitchBend&) const = default;
};

template<TType T = Tick>
struct TextEvent : TimeStamp<T> {
    typename T::unit time{0};
    std::string      text{}; // UTF-8
    TextEvent() = default;
    TextEvent(time_input_t<T> time, std::string text);
    [[nodiscard]] std::string to_string() const;
    bool operator==(const TextEvent&) const = default;
};

template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset);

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
    pianoroll_t* release(); // manual delete[]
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
    [[nodiscard]] std::size_t size() const noexcept;
    template<std::size_t I> [[nodiscard]] auto& column() noexcept;
    template<std::size_t I> [[nodiscard]] const auto& column() const noexcept;
    void for_each(auto&& visit);
    void for_each(auto&& visit) const;
    [[nodiscard]] vec<E> to_events() const; // validates all rows
};
template<ColumnEvent E, typename... T>
[[nodiscard]] vec<E> events_from_columns(std::span<const T>... columns);

// 0.7 C++20 RAII bridge over frozen v1 C99 include/symusic/c_score_abi.h (lives in include/symusic/c_score.h)
class OwnedCScore { // move-only Resource Acquisition Is Initialization (RAII) owner; safe across threads & PyCapsule
public:
    OwnedCScore() noexcept = default;
    [[nodiscard]] static OwnedCScore from_raw(SymusicCScore&& raw) noexcept;
    OwnedCScore(const OwnedCScore&)            = delete;
    OwnedCScore& operator=(const OwnedCScore&) = delete;
    OwnedCScore(OwnedCScore&&) noexcept;
    OwnedCScore& operator=(OwnedCScore&&) noexcept;
    ~OwnedCScore() noexcept;
    [[nodiscard]] explicit operator bool() const noexcept;
    [[nodiscard]] const SymusicCScore* get() const & noexcept;
    const SymusicCScore*               get() const && = delete; // blocks dangling to_c_score(s).get()
    [[nodiscard]] SymusicCScore        release_ownership() && noexcept;
};
template<TType T>
[[nodiscard]] OwnedCScore to_c_score(const Score<T>&);                 // copying linear snapshot
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore&);       // borrowing: ttype == T (else invalid_argument); NEVER invokes release()
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(OwnedCScore&&);              // consuming: ttype == T (else invalid_argument); RAII releases once (even on throw)

class TrackPianoroll { // (mode, pitch, time); copyable & movable value type
public:
    TrackPianoroll(std::size_t mode_dim, std::size_t pitch_dim, std::size_t time_dim);
    TrackPianoroll(const TrackPianoroll&)            = default;
    TrackPianoroll& operator=(const TrackPianoroll&) = default;
    TrackPianoroll(TrackPianoroll&& other) noexcept;            // zeroes other's dims
    TrackPianoroll& operator=(TrackPianoroll&& other) noexcept; // self-move-safe; zeroes other's dims
    ~TrackPianoroll() = default;
    [[nodiscard]] pianoroll_t* data() noexcept;
    [[nodiscard]] const pianoroll_t* data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t> span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t& operator()(std::size_t m, std::size_t p, std::size_t t);
    [[nodiscard]] const pianoroll_t& operator()(std::size_t m, std::size_t p, std::size_t t) const;
    void set(std::size_t m, std::size_t p, std::size_t start, std::size_t duration, pianoroll_t val);
    void clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t> take() && noexcept; // O(1) move & zeroes dims
};

class ScorePianoroll { // (mode, track, pitch, time); copyable & movable value type
public:
    ScorePianoroll(std::size_t mode_dim, std::size_t track_dim, std::size_t pitch_dim, std::size_t time_dim);
    ScorePianoroll(const ScorePianoroll&)            = default;
    ScorePianoroll& operator=(const ScorePianoroll&) = default;
    ScorePianoroll(ScorePianoroll&& other) noexcept;            // zeroes other's dims
    ScorePianoroll& operator=(ScorePianoroll&& other) noexcept; // self-move-safe; zeroes other's dims
    ~ScorePianoroll() = default;
    [[nodiscard]] pianoroll_t* data() noexcept;
    [[nodiscard]] const pianoroll_t* data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t> span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t& operator()(std::size_t m, std::size_t trk, std::size_t p, std::size_t t);
    [[nodiscard]] const pianoroll_t& operator()(std::size_t m, std::size_t trk, std::size_t p, std::size_t t) const;
    void set(std::size_t m, std::size_t trk, std::size_t p, std::size_t start, std::size_t duration, pianoroll_t val);
    void clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t> take() && noexcept;
};
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6 synth.h (hard-linked prestosynth)"
  newLabel="0.7 audio.h (pure-MIT WAV & RenderOptions)"
  summary="Core stays pure MIT with zero-dep WAV (16-bit Pulse-Code Modulation (PCM) default) and shared RenderOptions; FluidSynth moves to packages/symusic-fluidsynth/ over frozen v1 c_score_abi.h (0.6 prestosynth removed)."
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
//   packages/symusic-fluidsynth/  (LGPL-2.1-or-later, consumes SymusicCScore copying snapshots)
// Third-party renderers can target frozen v1 c_score_abi.h directly.
```

</template>
</SideBySide>

<DetailBox title="Companion packages/ Isolation, SoundFont Manifest & Stability Boundary">

- **Pure-MIT static core**: Core `symusic` drops `dlopen`, `Threads`, FluidSynth, legacy `prestosynth`, and `abcmidi` completely—the core has six CMake options in 0.7, `SYMUSIC_BUILD_C_API` is added in 0.8, and the default Python wheel is ~1–2 MB.
- **Companion `packages/` (outside core 0.7 stability promise)**: `packages/symusic-fluidsynth/` (LGPL-2.1-or-later, FluidSynth 2.6+ + `fluidsynth.wasm` seam, `>=0.7,<0.8`) and `packages/symusic-abc/` (GPL-2.0-or-later, zero-`/tmp` per-call subprocess over pipes on Python / WASI `.wasm` on JS, `>=0.7,<0.8`, fixed 2-function Python bridge) each ship independent `LICENSE` / `pyproject.toml` / `CMakeLists.txt` and interchange via frozen `v1` `c_score_abi.h` copying snapshots or MIDI bytes. Legacy 0.6 `prestosynth` is removed from `symusic` in 0.7.
- **Zero-`/tmp`, zero-fork `packages/symusic-abc/` (subprocess isolation vs. pipe IPC + `memfs` overlay)**: Unmodified `3rdparty/abcmidi` holds 388 mutable static/global symbols in `abc2midi` and 143 in `midi2abc`, has 19 hard `exit()` calls, relies on OS teardown for unfreed heap memory, and sits on a GPL-2.0-or-later license boundary—so each conversion runs in a **short-lived subprocess** for fresh `.bss`/`.data`, crash/timeout containment, multi-thread parallelism, and GPL process isolation. To avoid `/tmp`/`%TEMP%` unreliability without patching or forking upstream, `packages/symusic-abc/` extends the existing `*_wrapper.c` + `abcmidi_compat.h` compile-time overlay (portable equivalent of `-include`/`/FI`) to remap `abcmidi`'s 11 stdio calls (`fopen`/`fclose`/`fseek`/`ftell`/`feof`/`getc`/`putc`/`fgets`/`fscanf`/`fprintf`/`printf`), `main`, and `exit` onto an in-memory VFS (`memfs`) fed over anonymous `stdin`/`stdout` pipes: `from_abc(text)` and `read_abc(stream)` reject all host-file includes (only `read_abc(path)` packs the files named by the main file's own `%%abc-include` / `%%MIDI ptstress` directives strictly inside `path.parent`, blocking `..`, absolute paths, and symlink escapes). A missing or unpacked helper surfaces as an `abcmidi` diagnostic. Diagnostics route strictly to `stderr`; `stdout` carries a binary frame with an `output_closed` flag set only on clean `fclose` (recovering `exit(1)` into `ABCConversionWarning` only when `output_closed == 1` and the bridge’s own check finds a complete SMF (an `MThd` header, every declared `MTrk` chunk present and ending with `EndOfTrack`, and no trailing bytes); partial output raises `ParseError`, and crashes/signals/timeouts raise `RuntimeError`); Windows switches `stdin`/`stdout` via `_setmode(..., _O_BINARY)` before I/O, and Python checks bundle file count and total input bytes before launch and passes a wall-clock `timeout` to `subprocess.run`, which kills the subprocess when it expires; inside the subprocess the `memfs` overlay caps virtual output and `stderr` bytes, so `capture_output=True` buffers at most those caps.
- **`assets/soundfonts.json`**: Keeps `libcurl` and HTTPS / Transport Layer Security (TLS) out of core; one declarative JSON manifest (preset ID, URL, SHA-384 digest, license) is shared across every SoundFont synth backend.

</DetailBox>

</template>
</TabGroup>
