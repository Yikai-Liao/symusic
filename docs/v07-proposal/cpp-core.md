# Native C++ API & Language Standard

symusic 0.7 establishes a **100% pure MIT**, static-only, C++-first **C++20** core (`symusic::symusic`, default `ValueStorage`). The Python binding uses it in 0.7; the TypeScript binding uses its Wasm build on Node.js, Bun and browsers, and Go uses the C ABI ([JS & CLI direction](./js-cli.md)). Public headers under `include/symusic/` provide complete class declarations over stdlib-only `detail::ValueStorage` and depend solely on the C++20 standard library: `minimidi` and `{fmt}` are `PRIVATE` implementation dependencies, out-of-line storage-generic `*_impl.h` member definitions live in repo-private `src/`, and the core links no `pyvec`, no `zpp_bits` (kept private inside `bindings/python/` for same-version pickles), no `libcurl`/TLS, no `dlopen`/`Threads`, and nothing under the GPL or LGPL (FluidSynth and ABC live in separately packaged `packages/{symusic-fluidsynth,symusic-abc}/`; legacy 0.6 `prestosynth` is dropped from `symusic`). Behaviour that every binding must reproduce, such as clip windows, rounding and MIDI export, is specified once in [semantics.md](./semantics.md); this page gives the C++ spelling.

## Layered Architecture

```text
bindings/python (nanobind + pyvec v0.2 SharedStorage + private zpp_bits SYMZ v2 pickle; lazy extras for packages/*)
bindings/js (TS model + Wasm MIDI I/O on all JS hosts)   bindings/c & bindings/go (Go structs + cgo)   C++ (find_package)
        │                                                           │                         │
        └─────────────────────────────┬─────────────────────────────┴─────────────────────────┘
                                      ▼
       symusic::symusic  (100% Pure MIT Static C++20 Core · ValueStorage · Stdlib-Only Headers · 0 GPL/LGPL)
             Score<T> · Track · Event · EventColumns<E> · Pianoroll · AudioBuffer/WAV · c_score_abi.h (0.x)
        ┌─────────────────────────────┴─────────────────────────────┐
        ▼                                                           ▼
  minimidi + fmt                                       packages/* (c_score_abi.h snapshot / MIDI)
  (PRIVATE to src/)                         symusic-fluidsynth (LGPL) · symusic-abc (GPL)
```

## Native C++ API Alignment

Reconciling `origin/07/pr6-api` headers with the proposed Python 0.7 surface ([RFC #136](./rfc-136.md)) while keeping idioms genuinely native C++20:

| Area | Current (`07/pr6-api`) | Proposed Native C++ 0.7 |
|---|---|---|
| Defaults & naming | `Score<T, S = ValueStorage>`, public mutable `Score::ticks_per_quarter`, `Tempo<T>` (`microseconds_per_quarter`), `TextMeta<T>`, `get_beats()` / `get_downbeats()` | Single-parameter `Score<T = Tick>` and `Track<T = Tick>` aliasing `detail::BasicScore<T, detail::ValueStorage>` / `detail::BasicTrack<T, detail::ValueStorage>` (complete class template declarations in `include/symusic/` with stdlib-only `detail::ValueStorage`; out-of-line member definitions in repo-private `src/*_impl.h` explicitly instantiated in static `symusic::symusic`), `Score` as a `class` whose resolution is read-only `tpq()` (set by constructor; only `resample()` produces a different one), `Tempo<T = Tick>` (`mspq`), `TextEvent<T>`, `beats(start=0)` / `downbeats(start=0)` |
| Event constructors & `Note` defaults | `i8` pitch/velocity; constructors take storage types, so `Note(0, 480, 300, 64)` wraps; constructor requires `velocity`, default sets `0`; redundant `start()` | Checked native wide inputs (`i64` for `Tick` times and all musical integers, `f64` for `Quarter`/`Second` times and `qpm` — standard C++ convention; callers wanting implicit conversion warnings use `-Wconversion`, while Python strictly validates `__index__` and rejects `bool`/floats at the binding boundary). `time_input_t<T>` is `i64` for `Tick` (`std::overflow_error` outside `i32`) and `f64` for `Quarter`/`Second` (`std::invalid_argument` on NaN/Inf, `std::overflow_error` outside finite `f32`); musical integers validate range (`std::invalid_argument`, e.g., `pitch`/`velocity` `0..127`, `duration >= 0`). `i8` storage, default `velocity = 64` (`0x40`), drop `start()` (keep `.time`, `.end()`). Fields stay public; assigning one is unchecked, and every encoder validates what it writes. MIDI export skips silent notes (`velocity == 0` or `duration == 0`) and rejects a `tpq` outside `1..32767` ([MIDI export](./semantics.md#midi-export)) |
| `Tempo` construction | `Tempo::from_qpm(t, 120.0)` exists, but brace initialization `Tempo<Tick>{0, 120}` silently means `120 µs/quarter` (500,000 QPM) | `Tempo` has no two-number constructor, so `Tempo<Tick>{0, 120}` no longer compiles. Every construction names its unit: `Tempo::from_qpm(t, 120.0)` or `Tempo::from_mspq(t, 500000)` (`mspq` = microseconds per quarter); static converters `qpm_to_mspq` / `mspq_to_qpm` |
| `clip`/`trim` & `adjust_time` | `clip(start, end, bool clip_end)`; `trim(start, end, min_overlap, start_mode, end_mode)` with string modes; mutating free `void ops::adjust_time` | `clip(start, end, const ClipOptions& = {})`; `ClipOptions` holds `head` (default `ClipMode::Drop`) and `tail` (default `ClipMode::Keep`) of `enum class ClipMode { Keep, Drop, Cut }`; `trim`, `min_overlap` and mutating `ops::*` helpers go; returning `score.adjust_time(orig, target)` taking `span`. Both follow [clip](./semantics.md#clip) and [adjust_time](./semantics.md#warping-time) |
| File I/O, free helpers & members | Free `read_file`/`write_file`, `read_score(path, format, decode_abc)` and `read_score_file(path)` returning bytes; free `convert` / `resample` / `pianoroll`; public `repr.h` pulling `<fmt/...>` | Minimal public header surface splitting pure in-memory codecs (`from_*`/`to_*`) from file I/O (`read_*`/`write_*`), with no generic `from_file`/`to_file` or `DataFormat` enum: core MIDI lives on `Score` as `Score::from_midi(bytes, opts)` / `to_midi()` and `Score::read_midi(path, opts)` / `write_midi(path)` (raw `read_file`/`write_file`, `read_score`, `serialize`/`deserialize`, and `<fmt/...>` leave public headers; GPL ABC leaves `symusic` completely for standalone `symusic-abc`, [boundaries](./cpp-boundaries.md)). Members `to<To>()` (explicitly instantiated for all `3 × 3` unit pairs), single-step `resample()`, `Tick`-only `pianoroll()`; free `sort_tracks`, `sort_events`, `is_sorted`, `convert_time`, `convert_times`, and `events_from_columns` serve `std::vector`/`std::span` |
| `Pianoroll` & Audio / Synth | `operator()` returns `T*`, non-`const get()`, `release()` hands out a raw `uint8_t*` for `delete[]`; no score-level declaration; `Synthesizer` hard-links `prestosynth` | Backed by `vec<pianoroll_t>`: `operator()` returns `T&` (+ `const`, bounds-checked), `span` view, O(1) `take() &&`, `ScorePianoroll` declared in full, `std::overflow_error` on volume overflow. Core keeps only zero-dep pure-MIT `AudioBuffer`, `RenderOptions` (`channels`, `sample_frames`, `tail_seconds`, `stop_token`), and `to_wav()` / `write_wav()` (`include/symusic/audio.h`), while FluidSynth lives in separately packaged `packages/symusic-fluidsynth/` consuming `SymusicCScore` copying snapshots via experimental `0.x` `c_score_abi.h` (independently versioned, outside core 0.7 stability promise; 0.6 `prestosynth` is removed from `symusic`) |
| Emptiness idiom | `Score::empty()`, `Track::empty()`, `Note::empty()` | Uniform `is_*` predicates in C++ and Python: `Score::is_empty()`, `Track::is_empty()`, `Note::is_silent()` ([emptiness](./semantics.md#bounds-and-emptiness); only STL sequence containers like `std::vector` / `pyvec` keep `.empty()`). Later bindings follow their host's predicate spelling |
| Sorting | `sort(bool reverse = false)` | `sort(SortOrder order = SortOrder::Ascending)`, because a setting is never a `bool` parameter ([conventions](../development/conventions.md#language-rules)); Python keeps `reverse=` as `list.sort` does. Stable, with the keys in [sort keys](./semantics.md#sort-keys) |
| Copies | A `copy()` member on every event, track and score | No `copy()` member: value types copy with their copy constructor (`auto y = x;`), which with `ValueStorage` shares nothing. Python keeps `copy()` |

> [!WARNING]
> **7 verified defects caught during the `07/pr6-api` header audit**
>
> - **`std::numeric_limits<f32>::min()` instead of `lowest()`** in `Track::end` / `ops::end` (`Score::end()` already uses `lowest()`) — breaks negative floating-point timestamps (add regression test for all-negative + empty track returning `0`).
> - **`HashDuration` typo** (`HasDuration`) in public concepts.
> - **Global `fmt::formatter<std::shared_ptr<T>>`** specialization in `repr.h` — ODR hazard for any host project using `fmt`.
> - **`checked_event_field` compares via `f64`.** Every current destination field's bounds are exact in `f64`, so no input is misjudged today; a future `i64` destination would lose exact bounds checking above `2^53`. Compare integers with `std::in_range` instead.
> - **`read_score()` cannot accept `MidiReadOptions`**: its MIDI branch always uses the defaults, so a file reader cannot select `overflow = ByteOverflow::Clamp`.
> - **Unused `#include "pdqsort.h"`** leaked by `ops.h`.
> - **`minimidi` `Message::channel()` on `0xFF` Meta events** masks the low nibble (`0xF`), misassigning lyrics to channel 15 on the no-notes fallback in `ScoreBuilder::finish_group`.

## Decision: Stay on C++20

> [!TIP]
> **Proposed Decision**
>
> `symusic`, `minimidi` and `pyvec` stay on **C++20** (`cxx_std_20`). Lowering to C++17 would help only hosts that cannot compile C++20: Android NDK r23–r25, whose libc++ lacks `std::ranges::sort`, hosts pinned to `/std:c++17` such as ROS 2 and older JUCE projects, and old Xcode toolchains. The planned C ABI, JS/WASM and Go `cgo` bindings consume a compiled library and do not depend on its language standard. The cost would be rewriting about 178 constrained template parameters, 23 `requires` clauses and 125 `std::span` uses at #134.
>
> Lowering later stays possible without breaking callers as long as public signatures do not change. The one exception is vocabulary types in signatures: `std::span` must either stay or be replaced before 0.7 freezes the API, so that choice is settled now: public signatures keep `std::span`.

`zpp_bits` is removed from the C++ core (`include/symusic/` and `src/`, dropping `DataFormat::ZPP` from public C++ headers so C++ interchange uses standard MIDI and C++ consumers never pull `zpp_bits`). Inside `bindings/python/`, PR #129/#134's private `zpp_bits` **`SYMZ v2`** pickle serializer stays in place for same-version Python pickles (version header explicitly rejects cross-version payloads with `ValueError`, with no cross-version binary wire promise).

## Proposed C++ 0.7 API Synopsis

Complete public C++20 declarations for every proposed and changed type in `namespace symusic` (draft until RFC #136 closes and the post-Wave-4 freeze gate passes). `symusic::symusic` is a **static-only** C++20 library (no Windows `BUILD_SHARED_LIBS=ON` DLL export-macro sprawl; the 0.8+ C99 engine `bindings/c/` provides a clean C shared-library boundary without STL types). `TType` is **closed** to `Tick`, `Quarter`, and `Second` (`Score<CustomUnit>` fails at concept check, never at link time). Public headers declare the complete class templates `detail::BasicTrack<T, S>` and `detail::BasicScore<T, S>` over stdlib-only `detail::ValueStorage` so callers can construct values, access fields, and instantiate `std::vector<Track<T>>`, while **out-of-line member function definitions** live in repo-private `src/*_impl.h` and are explicitly instantiated per unit. Public `symusic::Track<T = Tick>` and `symusic::Score<T = Tick>` alias `detail::BasicTrack<T, detail::ValueStorage>` and `detail::BasicScore<T, detail::ValueStorage>` so the storage policy never enters caller signatures. The behaviour behind each declaration is in [semantics.md](./semantics.md).

### Time Units, Concepts, Enums & Options

```cpp
namespace symusic {

struct Tick    : TimeUnit<i32> {};
struct Quarter : TimeUnit<f32> {};
struct Second  : TimeUnit<f32> {};

// Closed unit concept: rejects user-defined TimeUnit subclasses at compile time (never link time).
template<typename T>
concept TType = std::same_as<T, Tick> || std::same_as<T, Quarter> || std::same_as<T, Second>;

// Native wide numeric inputs (standard C++ convention; range-checked at runtime before narrowing to storage types).
template<TType T>
using time_input_t = std::conditional_t<std::same_as<T, Tick>, i64, f64>;

class ParseError     : public std::runtime_error { using std::runtime_error::runtime_error; };
class CancelledError : public std::runtime_error { using std::runtime_error::runtime_error; };

enum class ByteOverflow : u8 { Raise, Clamp }; // 7-bit MIDI channel data byte > 127 handling
struct MidiReadOptions {
    ByteOverflow overflow = ByteOverflow::Raise; // Raise: throw ParseError; Clamp: clamp >127 channel data bytes to 127
};

enum class SortOrder : u8 { Ascending, Descending };

enum class ClipMode : u8 { Keep, Drop, Cut };
struct ClipOptions {
    ClipMode head = ClipMode::Drop; // note extending before start
    ClipMode tail = ClipMode::Keep; // note extending past end
};

enum class PianorollMode : u8 { Onset, Frame, Offset };
struct PianorollOptions {
    vec<PianorollMode> modes           = {PianorollMode::Frame, PianorollMode::Onset}; // axis 0 follows this order
    std::pair<u8, u8>  pitch_range     = {0, 128}; // half-open [low, high), 0 <= low < high <= 128
    bool               encode_velocity = false;
};

enum class AudioChannels : u8 { Mono = 1, Stereo = 2 };
enum class AudioEncoding : u8 { Pcm16, Float32 }; // WAV sample encoding (zero-dep MIT)

// Universal per-render contract shared across every synth backend package (packages/*).
struct RenderOptions {
    AudioChannels              channels      = AudioChannels::Stereo;
    std::optional<std::size_t> sample_frames = {};  // exact output length; empty => natural length
    f64                        tail_seconds  = 1.0; // >= 0, finite; part of the natural length, ignored with sample_frames
    std::stop_token            stop_token    = {};  // checked at each render block; throws CancelledError when requested
};

} // namespace symusic
```

### Events (`event.h`)

All events inherit the empty tag `TimeStamp<T>` (`using ttype = T; using unit = typename T::unit;`) and declare `typename T::unit time{0};` directly as their first field—keeping every numeric event `std::is_standard_layout` and `std::is_trivially_copyable` (`sizeof` and `offsetof` `static_assert`-verified against `c_score_abi.h` for zero-copy AoS export). Events default to `T = Tick`, and are structs with public fields and checked constructors. Constructors take native wide inputs (`time_input_t<T>` = `i64` for `Tick` or `f64` for `Quarter`/`Second`, and `i64` for musical integers) and range-check before narrowing to storage fields: `Tick` times/durations outside `i32` throw `std::overflow_error`; `Quarter`/`Second` times/durations throw `std::invalid_argument` on NaN/Inf and `std::overflow_error` outside finite `f32`; musical integers outside their musical domain or durations `< 0` throw `std::invalid_argument` (callers wanting warnings on C++ implicit numeric conversions enable `-Wconversion`). Assigning a field directly is unchecked: keeping it valid is the caller's precondition for correct results, never for memory safety, and encoders check every value they write ([conventions](../development/conventions.md#design-rules)). Events compare by value (`operator==`), stream with `operator<<` (`<iosfwd>` in header, no `<fmt/...>` leak), copy by value (no `copy()` member), and drop `serialize()`/`deserialize()`, `operator->`/`operator*`, and redundant `start()`.

```cpp
namespace symusic {

// Empty tag base (zero data members) so every numeric event stays std::is_standard_layout
// and byte-identical to SymusicC* in c_score_abi.h.
template<TType T>
struct TimeStamp {
    using ttype = T;
    using unit  = typename T::unit;
    bool operator==(const TimeStamp&) const = default; // Required so derived events' = default operator== compiles in C++20
};

template<TType T = Tick>
struct Note : TimeStamp<T> {
    typename T::unit time{0};
    typename T::unit duration{0};
    i8               pitch{0};
    i8               velocity{64}; // default 64 (MIDI 1.0 0x40)

    Note() = default;
    Note(time_input_t<T> time, time_input_t<T> duration, i64 pitch, i64 velocity = 64); // pitch, velocity 0..127

    [[nodiscard]] typename T::unit end() const;        // checked add_time(time, duration)
    [[nodiscard]] bool             is_silent() const;  // duration == 0 || velocity == 0 (replaces empty())
    void                           shift_pitch(i64 offset);    // result must stay 0..127
    void                           shift_velocity(i64 offset); // result must stay 0..127
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Note&) const = default;
};

template<TType T = Tick>
struct Pedal : TimeStamp<T> { // returned by Track::pedals(); never stored
    typename T::unit time{0};
    typename T::unit duration{0};

    Pedal() = default;
    Pedal(time_input_t<T> time, time_input_t<T> duration);

    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Pedal&) const = default;
};

template<TType T = Tick>
struct ControlChange : TimeStamp<T> {
    typename T::unit time{0};
    u8               number{0};
    u8               value{0};

    ControlChange() = default;
    ControlChange(time_input_t<T> time, i64 number, i64 value); // both 0..127

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};

    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator); // numerator 1..255; denominator a power of 2 in 1..128

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct KeySignature : TimeStamp<T> {
    typename T::unit time{0};
    i8               fifths{0};    // -7..7 sharps/flats (replaces key)
    bool             minor{false}; // replaces i8 tonality

    KeySignature() = default;
    KeySignature(time_input_t<T> time, i64 fifths, bool minor = false);

    [[nodiscard]] u8          tonic() const; // (7 * fifths + 9 * minor) mod 12 (floored, 0..11; replaces degree())
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const KeySignature&) const = default;
};

template<TType T = Tick>
struct Tempo : TimeStamp<T> {
    typename T::unit time{0};
    i32              mspq{500000}; // microseconds per quarter, > 0; MIDI export requires <= 16777215 (reverts #134's microseconds_per_quarter)

    Tempo() = default; // no two-number constructor: Tempo<Tick>{0, 120} does not compile
    [[nodiscard]] static Tempo         from_qpm(time_input_t<T> time, f64 qpm);
    [[nodiscard]] static Tempo         from_mspq(time_input_t<T> time, i64 mspq);
    [[nodiscard]] static i32           qpm_to_mspq(f64 qpm); // round half away from zero, then range-checked
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq) { // inline constexpr; throws invalid_argument if <= 0
        if (mspq <= 0) {
            throw std::invalid_argument("mspq must be positive");
        }
        return 60000000.0 / static_cast<f64>(mspq);
    }

    [[nodiscard]] f64         qpm() const;
    void                      set_qpm(f64 qpm); // void (no longer returns Tempo&)
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const Tempo&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};

    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value); // -8192..8191

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const PitchBend&) const = default;
};

template<TType T = Tick>
struct TextEvent : TimeStamp<T> { // renamed from TextMeta
    typename T::unit time{0};
    std::string      text{}; // UTF-8

    TextEvent() = default;
    TextEvent(time_input_t<T> time, std::string text);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TextEvent&) const = default;
};

// Closed event concept: only the 8 concrete event templates over TType (rejects TimeStamp<T> and custom subclasses).
template<typename E>
concept TimeEvent = requires { typename E::ttype; } && TType<typename E::ttype> && (
    std::same_as<E, Note<typename E::ttype>>
    || std::same_as<E, Pedal<typename E::ttype>>
    || std::same_as<E, ControlChange<typename E::ttype>>
    || std::same_as<E, TimeSignature<typename E::ttype>>
    || std::same_as<E, KeySignature<typename E::ttype>>
    || std::same_as<E, Tempo<typename E::ttype>>
    || std::same_as<E, PitchBend<typename E::ttype>>
    || std::same_as<E, TextEvent<typename E::ttype>>
);

template<typename T>
concept HasDuration = TimeEvent<T> && requires(T t) { { t.duration } -> std::convertible_to<typename T::unit>; }; // fixes HashDuration

template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset);

template<TimeEvent E>
std::ostream& operator<<(std::ostream& os, const E& event);

extern template struct Note<Tick>;
extern template struct Note<Quarter>;
extern template struct Note<Second>; // ... and likewise for all 8 events

} // namespace symusic
```

### `Track` & `Score` (`track.h`, `score.h`)

No `*_inplace` methods, no `trim()`, no `ScoreNative`/`TrackNative`, no `serialize()`/`deserialize()`, no `copy()`. Installed headers (`include/symusic/detail/storage.h`, `track.h`, `score.h`) provide the **complete class template declarations** of `detail::BasicTrack<T, S>` and `detail::BasicScore<T, S>` over stdlib-only `detail::ValueStorage`, plus `extern template` declarations (for `ValueStorage` and all 9 `to<To>()` specializations) and public aliases `Track<T = Tick>` / `Score<T = Tick>` (shown expanded for `ValueStorage` below). Only the **out-of-line member function definitions** live in repo-private `src/*_impl.h` and are explicitly instantiated in `src/`. Mutators return `void` with the strong exception guarantee; transforms are `[[nodiscard]] const` and return a fresh value that shares nothing with the receiver, even when nothing changes (`to<Tick>()` on a `Tick` score, `resample()` to the same `tpq`).

```cpp
namespace symusic {

// Complete class template detail::BasicTrack<T, S> is declared in include/symusic/track.h
// (with out-of-line method bodies in repo-private src/track_impl.h, explicitly instantiated in src/).
// Public single-parameter alias:
//   template<TType T = Tick> using Track = detail::BasicTrack<T, detail::ValueStorage>;
// Expanded view for S = detail::ValueStorage:
template<TType T = Tick>
struct Track {
    using ttype = T;
    using unit  = typename T::unit;

    std::string            name;
    u8                     program = 0; // 0..127
    bool                   is_drum = false;
    vec<Note<T>>           notes;
    vec<ControlChange<T>>  controls;
    vec<PitchBend<T>>      pitch_bends;
    vec<TextEvent<T>>      lyrics;      // stored pedals removed

    Track() = default;
    explicit Track(std::string name, i64 program = 0, bool is_drum = false);
    Track(std::string           name,
          i64                   program,
          bool                  is_drum,
          vec<Note<T>>          notes,
          vec<ControlChange<T>> controls,
          vec<PitchBend<T>>     pitch_bends,
          vec<TextEvent<T>>     lyrics);

    void set_program(i64 value); // validates 0..127

    // Queries
    [[nodiscard]] unit          start() const;
    [[nodiscard]] unit          end() const;
    [[nodiscard]] bool          is_empty() const;  // no events in any list (replaces empty())
    [[nodiscard]] vec<Pedal<T>> pedals() const;    // derived on demand from CC64 in controls
    [[nodiscard]] std::string   to_string() const;
    [[nodiscard]] std::string   summary() const;
    bool                        operator==(const Track& other) const;

    // In-place mutators (void, strong guarantee)
    void sort(SortOrder order = SortOrder::Ascending); // stable, on every event list
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    // Returning transforms (leave receiver unchanged)
    [[nodiscard]] Track          clip(time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}) const;
    [[nodiscard]] Track          adjust_time(std::span<const unit> original, std::span<const unit> target) const;
    [[nodiscard]] TrackPianoroll pianoroll(const PianorollOptions& opts = {}) const requires std::same_as<T, Tick>;
};

template<TType T>
std::ostream& operator<<(std::ostream& os, const Track<T>& track);

// Complete class template detail::BasicScore<T, S> is declared in include/symusic/score.h
// (with out-of-line method bodies in repo-private src/score_impl.h, explicitly instantiated in src/).
// Public single-parameter alias:
//   template<TType T = Tick> using Score = detail::BasicScore<T, detail::ValueStorage>;
// Expanded view for S = detail::ValueStorage:
template<TType T = Tick>
class Score {
public:
    using ttype      = T;
    using unit       = typename T::unit;
    using track_type = Track<T>;

    vec<Track<T>>         tracks;
    vec<TimeSignature<T>> time_signatures;
    vec<KeySignature<T>>  key_signatures;
    vec<Tempo<T>>         tempos;
    vec<TextEvent<T>>     markers;

    Score() = default; // tpq() == 960
    explicit Score(i64 tpq); // >= 1
    Score(i64                   tpq,
          vec<Track<T>>         tracks,
          vec<TimeSignature<T>> time_signatures,
          vec<KeySignature<T>>  key_signatures,
          vec<Tempo<T>>         tempos,
          vec<TextEvent<T>>     markers);

    // In-memory codecs (from_*/to_*) vs file I/O (read_*/write_*); no generic from_file/to_file.
    // Built-in core MIDI lives on Score (GPL ABC lives in standalone symusic-abc).
    // read_midi/write_midi report file errors as std::filesystem::filesystem_error.
    [[nodiscard]] static Score from_midi(std::span<const u8> bytes, const MidiReadOptions& opts = {});
    [[nodiscard]] static Score read_midi(const std::filesystem::path& path, const MidiReadOptions& opts = {});
    [[nodiscard]] vec<u8>      to_midi() const; // requires tpq() in 1..32767
    void                       write_midi(const std::filesystem::path& path) const;

    // Queries
    [[nodiscard]] i32         tpq() const;          // ticks per quarter (replaces ticks_per_quarter)
    [[nodiscard]] unit        start() const;
    [[nodiscard]] unit        end() const;
    [[nodiscard]] std::size_t note_count() const;   // replaces note_num()
    [[nodiscard]] std::size_t track_count() const;  // replaces track_num()
    [[nodiscard]] bool        is_empty() const;     // no events anywhere; empty tracks do not count (replaces empty())
    [[nodiscard]] vec<unit>   beats(time_input_t<T> start = 0) const;     // replaces get_beats()
    [[nodiscard]] vec<unit>   downbeats(time_input_t<T> start = 0) const; // replaces get_downbeats()
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool                      operator==(const Score& other) const;

    // In-place mutators (void, strong guarantee)
    void sort(SortOrder order = SortOrder::Ascending); // stable, on every event list; keeps track order
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);    // every track, drums included
    void shift_velocity(i64 offset);

    // Returning transforms (leave receiver unchanged)
    [[nodiscard]] Score          clip(time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}) const;
    [[nodiscard]] Score          adjust_time(std::span<const unit> original, std::span<const unit> target) const;
    template<TType To>
    [[nodiscard]] Score<To>      to(time_input_t<To> min_duration = 0) const; // floor in the target unit
    [[nodiscard]] Score<Tick>    resample(i64 tpq, i64 min_duration = 0) const; // one rounding step
    [[nodiscard]] ScorePianoroll pianoroll(const PianorollOptions& opts = {}) const requires std::same_as<T, Tick>;

private:
    i32 tpq_ = 960;
};

template<TType T>
std::ostream& operator<<(std::ostream& os, const Score<T>& score);

} // namespace symusic
```

### Free Operations, `EventColumns`, `Pianoroll` & Audio/WAV (`ops.h`, `conversion.h`, `soa.h`, `pianoroll.h`, `audio.h`)

Because `ValueStorage` uses plain `std::vector`, track-list sorting, event-span sorting, and point/batch time-map queries are provided as free functions in `namespace symusic`; legacy mutating free functions (`ops::clip`, `ops::trim`, `ops::clip_with_sentinel`, `ops::adjust_time`) and raw file/serialization helpers (`read_file`, `write_file`, `read_score_file`, `read_score`, `serialize`, `deserialize`) are removed from the public surface.

`EventColumns<E>` is header-only inline in `soa.h` (stdlib-only, zero `extern template` boilerplate), covers every numeric event (`TextEvent` is excluded, matching `to_numpy()`), and pairs with `events_from_columns<E>(...)`, the single core validation authority backing Python `from_numpy` and JS `fromColumns`.

A pianoroll stores one dense `vec<pianoroll_t>` (`u8`) array in row-major order, so `std::move(roll).take()` moves the vector out in O(1) without copying, and volume overflow throws `std::overflow_error`. Pointers, references and spans from `data()`, `span()` and `operator()` stay valid until the roll is destroyed, moved from or taken; `clear()` zeroes the values and keeps them valid. After move or `take()`, every dimension is `0` and `span()` is empty.

`render()`, `AudioBuffer`, `to_wav()` and `write_wav()` follow [rendering](./semantics.md#rendering) and [audio buffers and WAV](./semantics.md#audio-buffers-and-wav); their `ValueError` is `std::invalid_argument`, `OverflowError` is `std::overflow_error`, cancellation throws `CancelledError`, and file errors are `std::filesystem::filesystem_error`.

```cpp
namespace symusic {

// Vector/span operations for ValueStorage callers (default keys from semantics.md#sort-keys)
template<TType T>
void sort_tracks(vec<Track<T>>& tracks, SortOrder order = SortOrder::Ascending);
template<TimeEvent E>
void sort_events(vec<E>& events, SortOrder order = SortOrder::Ascending);
template<TimeEvent E>
[[nodiscard]] bool is_sorted(std::span<const E> events, SortOrder order = SortOrder::Ascending);

// Point and batch time conversion through a score's tempo map without copying the score
template<TType To, TType From>
[[nodiscard]] typename To::unit convert_time(time_input_t<From> time, const Score<From>& context);
template<TType To, TType From>
[[nodiscard]] vec<typename To::unit> convert_times(std::span<const typename From::unit> times, const Score<From>& context);

// Numeric events only (excludes TextEvent). ColumnValue<KeySignature<T>, 2> is u8 so std::vector<bool> never appears.
template<typename E>
concept ColumnEvent = TimeEvent<E> && !std::same_as<E, TextEvent<typename E::ttype>>;

// Header-only inline in soa.h (replaces 8 legacy *Arr structs; zero extern template boilerplate).
template<ColumnEvent E>
class EventColumns {
public:
    explicit EventColumns(std::span<const E> events);
    [[nodiscard]] std::size_t size() const noexcept;
    template<std::size_t I> [[nodiscard]] auto&       column() noexcept;
    template<std::size_t I> [[nodiscard]] const auto& column() const noexcept;
    void for_each(auto&& visit);             // visit(std::string_view field_name, vec<ColumnValue>& column)
    void for_each(auto&& visit) const;       // visit(std::string_view field_name, const vec<ColumnValue>& column)
    [[nodiscard]] vec<E> to_events() const;  // validates every row before building any event (Tempo -> from_mspq; minor in 0..1)
};

// Equal-length 1-D spans matching E's field count & column scalar types, validated per semantics.md#numeric-input.
template<ColumnEvent E, typename... T>
[[nodiscard]] vec<E> events_from_columns(std::span<const T>... columns);

// 0.7 experimental (0.x, unfrozen until 0.8+) copying C99 snapshot bridge (include/symusic/c_score.h).
// Keeps c_score_abi.h 100% pure C99; always owns a self-contained copying snapshot (never borrows or dangles).
class OwnedCScore { // move-only RAII owner; safe across threads and PyCapsule hand-off
public:
    OwnedCScore() noexcept = default;
    [[nodiscard]] static OwnedCScore from_raw(SymusicCScore&& raw) noexcept; // adopts C/PyCapsule owner & zeroes raw
    OwnedCScore(const OwnedCScore&)            = delete;
    OwnedCScore& operator=(const OwnedCScore&) = delete;
    OwnedCScore(OwnedCScore&&) noexcept;
    OwnedCScore& operator=(OwnedCScore&&) noexcept;
    ~OwnedCScore() noexcept; // invokes raw.release(&raw) if non-null
    [[nodiscard]] explicit operator bool() const noexcept;      // false when empty / moved-from / released
    [[nodiscard]] const SymusicCScore* get() const & noexcept;  // nullptr when empty / moved-from / released
    const SymusicCScore*               get() const && = delete; // blocks dangling to_c_score(s).get()
    [[nodiscard]] SymusicCScore        release_ownership() && noexcept; // transfers ownership to C / PyCapsule & zeroes self
};

template<TType T>
[[nodiscard]] OwnedCScore to_c_score(const Score<T>& score);               // self-contained linear copying snapshot (~0.03 ms / 100k notes; never dangles)
template<TType T>
[[nodiscard]] Score<T>    score_from_c_score(const SymusicCScore& c);      // borrowing: requires c.ttype == T (else invalid_argument); NEVER invokes c.release()
template<TType T>
[[nodiscard]] Score<T>    score_from_c_score(OwnedCScore&& owned);         // consuming: requires ttype == T (else invalid_argument); RAII releases once (even on throw)

class TrackPianoroll { // (mode, pitch, time)
public:
    TrackPianoroll(std::size_t mode_dim, std::size_t pitch_dim, std::size_t time_dim);
    TrackPianoroll(const TrackPianoroll&)            = default;
    TrackPianoroll& operator=(const TrackPianoroll&) = default;
    TrackPianoroll(TrackPianoroll&& other) noexcept;            // zeroes other's dims so moved-from dims() == {0,0,0}
    TrackPianoroll& operator=(TrackPianoroll&& other) noexcept; // self-move-safe; zeroes other's dims
    ~TrackPianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t&                 operator()(std::size_t mode, std::size_t pitch, std::size_t time);       // bounds-checked (out_of_range)
    [[nodiscard]] const pianoroll_t&           operator()(std::size_t mode, std::size_t pitch, std::size_t time) const; // bounds-checked (out_of_range)
    void                                       set(std::size_t mode, std::size_t pitch, std::size_t start, std::size_t duration, pianoroll_t value); // checks mode/pitch & start+duration <= time_dim (out_of_range)
    void                                       clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t>             take() && noexcept; // O(1) move out & zeroes dims; replaces release()
};

class ScorePianoroll { // (mode, track, pitch, time)
public:
    ScorePianoroll(std::size_t mode_dim, std::size_t track_dim, std::size_t pitch_dim, std::size_t time_dim);
    ScorePianoroll(const ScorePianoroll&)            = default;
    ScorePianoroll& operator=(const ScorePianoroll&) = default;
    ScorePianoroll(ScorePianoroll&& other) noexcept;            // zeroes other's dims so moved-from dims() == {0,0,0,0}
    ScorePianoroll& operator=(ScorePianoroll&& other) noexcept; // self-move-safe; zeroes other's dims
    ~ScorePianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t&                 operator()(std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time);       // bounds-checked (out_of_range)
    [[nodiscard]] const pianoroll_t&           operator()(std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time) const; // bounds-checked (out_of_range)
    void                                       set(std::size_t mode, std::size_t track, std::size_t pitch, std::size_t start, std::size_t duration, pianoroll_t value); // bounds-checked (out_of_range)
    void                                       clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t>             take() && noexcept;
};

struct AudioBuffer {
    vec<f32>    samples;          // interleaved frames (L, R, L, R, ... for stereo)
    std::size_t channels    = 0;  // 1 (Mono) or 2 (Stereo)
    int         sample_rate = 0;  // Hz

    [[nodiscard]] std::size_t sample_frames() const; // samples.size() / channels; 0 when channels == 0
    [[nodiscard]] vec<u8>     to_wav(AudioEncoding encoding = AudioEncoding::Pcm16) const; // zero-dep MIT WAV bytes
};

// Zero-dependency MIT WAV encoders (accepting an AudioBuffer or a sliced sample span)
[[nodiscard]] vec<u8> to_wav(
    std::span<const f32> samples,
    int                  sample_rate,
    AudioChannels        channels,
    AudioEncoding        encoding = AudioEncoding::Pcm16
);
void write_wav(
    const std::filesystem::path& path,
    const AudioBuffer&           audio,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);
void write_wav(
    const std::filesystem::path& path,
    std::span<const f32>         samples,
    int                          sample_rate,
    AudioChannels                channels,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

// Concrete synth engines live in separately packaged, independently versioned companion packages
// (not covered by core 0.7 stability promise) and consume SymusicCScore copying snapshots via c_score_abi.h (0.x):
//   - packages/symusic-fluidsynth/  (LGPL-2.1-or-later: FluidSynthSettings, FluidSynth)
// Third-party backends (such as a standalone PrestoSynth package) can target c_score_abi.h directly.

} // namespace symusic
```

## C++ Before / After

**0.7 Native C++20 Proposal (planned API)**

```cpp
#include <span>
#include <symusic.h>
#include <symusic/c_score.h>
#include <symusic_fluidsynth/fluid_synth.h> // optional LGPL companion package (packages/symusic-fluidsynth/)
using namespace symusic;

int main() {
    auto score = Score<>::read_midi("piece.mid", {.overflow = ByteOverflow::Clamp});

    auto tempo = Tempo<>::from_qpm(0, 120.0);  // names its unit
    auto window = score.clip(0, 1920, {.tail = ClipMode::Cut});  // cut notes at end

    const Tick::unit original[] = {0, 960, 1920};
    const Tick::unit target[] = {0, 1200, 1920};
    auto warped = window.adjust_time(std::span(original), std::span(target));
    auto resampled = warped.resample(480);  // one rounding step

    auto snapshot = to_c_score(resampled);  // self-contained copying C99 snapshot (~0.03 ms / 100k notes)
    symusic::fluidsynth::FluidSynth synth("gm.sf3", {.sample_rate = 44100, .interpolation = symusic::fluidsynth::Interpolation::Highest});
    AudioBuffer audio = synth.render(*snapshot.get(), {.sample_frames = 44100 * 30});  // exactly 30 s, stereo
    write_wav("out.wav", audio);  // zero-dependency MIT WAV in core symusic
}
```

**0.7 Current (PRs #129–#134)**

```cpp
#include "symusic.h"
using namespace symusic;

// Score<Tick> defaults to ValueStorage (pure std::vector, zero shared_ptr)
auto bytes = read_score_file("piece.mid");
auto score = Score<Tick>::from_midi(
    bytes, {.invalid_data_bytes = InvalidDataBytes::Clamp}
);

auto window = score.clip(0, 1920);
EventColumns<Note<Tick>> cols(window.tracks[0].notes);
auto pedals = window.tracks[0].pedals();  // derived from CC64
auto midi_out = window.to_midi();

// Runtime-loaded FluidSynth (dlopen / LoadLibraryExW)
Synthesizer synth(lib_path, "gm.sf3", SynthSettings{.sample_rate = 44100});
AudioBuffer audio = synth.render(window, /*stereo=*/true);
```

**0.6 (Legacy)**

```cpp
#include "symusic.h"
using namespace symusic;

auto bytes = read_file("piece.mid");
auto shared = Score<Tick>::parse<DataFormat::MIDI>(bytes);
shared.clip_inplace(0, 1920);
ScoreNative<Tick> score = to_native(shared);  // free function in 0.6

NoteArr<Tick> cols(score.tracks[0].notes);
auto midi_out = score.dumps<DataFormat::MIDI>();

Synthesizer synth("gm.sf3", 44100, 4);
psynth::AudioData audio = synth.render(shared, true);
```
