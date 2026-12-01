---
title: minimidi
---

<TrackBanner
  track="Standalone minimidi v0.10"
  version="0.7 Single Header · Pure Stdlib"
  versionTone="green"
  title="minimidi"
  summary="Standalone C++20 stdlib-only Standard MIDI File (SMF) single header (<minimidi/minimidi.hpp>) linked PRIVATE in symusic: symmetric MidiFile/MidiFileReader/MidiFileWriter + MidiTrack/MidiTrackReader/MidiTrackWriter, one unified Event model (4-byte ChannelMessage + zero-copy Meta/SysEx), and a 24-byte arena-backed MidiFile document with raw payload replay."
/>

<MinimidiSvg />

<div class="rev-strip">
  <span><strong>Direct links:</strong> <a href="/headers.html#minimidi-hpp">Single header <code>minimidi/minimidi.hpp</code></a> · <a href="/headers.html#layout-minimidi">Repo layout</a> · <a href="/headers.html#cmake-options">CMake <code>MINIMIDI_*</code> options</a></span>
</div>

## 1. Unified Event Model, Streaming Reader & Scoped Writer (`include/minimidi/minimidi.hpp`)

```cpp
namespace minimidi {

using ByteSpan = std::span<const std::uint8_t>;

// SMF Header timing division: ticks per quarter (TPQ) or Society of Motion Picture and Television Engineers (SMPTE) timecode
struct TpqDivision {
    std::uint16_t ticks_per_quarter;
    bool          operator==(const TpqDivision&) const = default;
};

struct SmpteDivision {
    std::int8_t  frames_per_second;
    std::uint8_t ticks_per_frame;
    bool         operator==(const SmpteDivision&) const = default;
};
using Division = std::variant<TpqDivision, SmpteDivision>;

struct Header {
    std::uint16_t format      = 1; // SMF Format 0, 1, or 2
    std::uint16_t track_count = 0;
    Division      division    = TpqDivision{960};
    bool          operator==(const Header&) const = default;
};

enum class MetaType : std::uint8_t {
    Text = 0x01, TrackName = 0x03, Lyric = 0x05, Marker = 0x06,
    EndOfTrack = 0x2F, SetTempo = 0x51, SmpteOffset = 0x54, TimeSignature = 0x58, KeySignature = 0x59
};

struct TimeSignatureData {
    std::uint8_t numerator               = 4;
    std::uint8_t denominator             = 4;
    std::uint8_t clocks_per_click        = 24;
    std::uint8_t thirty_seconds_per_beat = 8;
    bool         operator==(const TimeSignatureData&) const = default;
};

struct KeySignatureData {
    std::int8_t fifths = 0; // -7..7
    bool        minor  = false;
    bool        operator==(const KeySignatureData&) const = default;
};

// Fixed-size channel voice payloads (1..2 B; preserve raw >127 data bytes verbatim)
struct NoteOff         { std::uint8_t pitch = 0, velocity = 0; bool operator==(const NoteOff&) const = default; };
struct NoteOn          { std::uint8_t pitch = 0, velocity = 0;
                         [[nodiscard]] bool is_note_off() const noexcept { return velocity == 0; }
                         bool operator==(const NoteOn&) const = default; };
struct PolyPressure    { std::uint8_t pitch = 0, pressure = 0; bool operator==(const PolyPressure&) const = default; };
struct ControlChange   { std::uint8_t number = 0, value = 0;   bool operator==(const ControlChange&) const = default; };
struct ProgramChange   { std::uint8_t program = 0;             bool operator==(const ProgramChange&) const = default; };
struct ChannelPressure { std::uint8_t pressure = 0;            bool operator==(const ChannelPressure&) const = default; };
struct PitchBend {
    std::uint8_t lsb = 0, msb = 64; // center = 0 (8192 -> lsb=0, msb=64)
    [[nodiscard]] std::int16_t     value() const noexcept;          // symmetric 14-bit decode (-8192..8191)
    [[nodiscard]] static PitchBend from_value(std::int32_t value);  // wide checked encode (-8192..8191; no pre-check narrowing)
    bool                           operator==(const PitchBend&) const = default;
};

using ChannelBody = std::variant<
    NoteOff, NoteOn, PolyPressure, ControlChange,
    ProgramChange, ChannelPressure, PitchBend>; // 3 B (2 B payload + 1 B tag)

// Composed 4 B value shared identically by streaming MidiTrackReader and owning MidiTrack:
// channel declared once (never repeated 7x), trivially copyable, zero heap allocations
struct ChannelMessage {
    std::uint8_t channel = 0; // 0..15
    ChannelBody  body    = NoteOff{};

    [[nodiscard]] bool is_note_off() const noexcept; // NoteOff or (NoteOn && velocity == 0)
    bool               operator==(const ChannelMessage&) const = default;
};

// Zero-copy Meta & System Exclusive (SysEx) payloads:
// explicit type/kind byte fixes the SMF wire gap where VLQ length sits between meta_type and data
struct Meta {
    std::uint8_t type = 0;
    ByteSpan     data = {};

    [[nodiscard]] std::optional<std::uint32_t>     tempo_mspq() const noexcept;
    [[nodiscard]] std::optional<TimeSignatureData> time_signature() const noexcept;
    [[nodiscard]] std::optional<KeySignatureData>  key_signature() const noexcept;
    [[nodiscard]] std::string_view                 text() const noexcept;
};

struct SysEx {
    std::uint8_t kind = 0xF0; // 0xF0 or 0xF7
    ByteSpan     data = {};
};

using EventBody = std::variant<ChannelMessage, Meta, SysEx>;

// Single unified Event aggregate across the entire library (single time authority: monotonic u64 tick)
struct Event {
    std::uint64_t tick = 0;
    EventBody     body = ChannelMessage{};
};

struct ParseError : std::runtime_error {
    std::size_t byte_offset = 0;
    std::size_t track_index = 0;
    std::size_t event_index = 0;
    ParseError(const std::string& msg, std::size_t off, std::size_t trk, std::size_t ev);
};

// Lightweight MTrk chunk reader: zero heap alloc, supports O(1) track skip & parallel parsing
class MidiTrackReader {
public:
    [[nodiscard]] std::size_t track_index() const noexcept;
    [[nodiscard]] ByteSpan    raw_bytes() const noexcept;

    // Streams Events in file order keeping cursor in registers; stops early if fn returns false.
    // Returns eot_delta when End-of-Track is reached, or std::nullopt on early stop / missing EOT.
    template<typename Fn>
        requires(std::invocable<Fn&, const Event&> && std::convertible_to<std::invoke_result_t<Fn&, const Event&>, bool>)
    [[nodiscard]] std::optional<std::uint32_t> for_each(Fn&& fn) const;
};

// Pull SMF reader: O(1) header access, directly range-iterable over MidiTrackReader (zero TrackRange wrapper)
class MidiFileReader {
public:
    class Iterator {
    public:
        [[nodiscard]] MidiTrackReader operator*() const noexcept;
        Iterator&                     operator++();
        bool                          operator==(std::default_sentinel_t) const noexcept;
    };

    [[nodiscard]] static MidiFileReader   from_bytes(ByteSpan bytes); // Validates MThd in O(1), 0 heap alloc
    [[nodiscard]] const Header&           header() const noexcept;
    [[nodiscard]] Iterator                begin() const;              // for (MidiTrackReader t : reader)
    [[nodiscard]] std::default_sentinel_t end() const noexcept;
};

// Scoped non-copyable track writer passed into MidiFileWriter::write_track (wide uint64_t delta checked < 2^28)
class MidiTrackWriter {
public:
    MidiTrackWriter(const MidiTrackWriter&)            = delete;
    MidiTrackWriter& operator=(const MidiTrackWriter&) = delete;

    void write(std::uint64_t delta, ChannelMessage msg);
    void write(std::uint64_t delta, Meta msg);
    void write(std::uint64_t delta, SysEx msg);
    void write(std::uint64_t delta, const EventBody& body);
    void write_tempo(std::uint64_t delta, std::uint32_t mspq);
    void write_time_signature(std::uint64_t delta, const TimeSignatureData& ts);
    void write_key_signature(std::uint64_t delta, const KeySignatureData& ks);
    void write_text(std::uint64_t delta, MetaType type, std::string_view text);
};

// In-memory non-seeking checked writer: validates format 0..2 (Format 0 <= 1 track), ntrks <= 65535,
// data <= 127, tpq 1..32767, mspq <= 16777215, delta & Meta/SysEx VLQ < 2^28, MTrk <= UINT32_MAX
class MidiFileWriter {
public:
    MidiFileWriter(std::uint32_t format, Division division);
    MidiFileWriter(std::uint32_t format, std::uint32_t ticks_per_quarter);

    // Scoped track write: auto-writes EOT, backfills MTrk length, rolls back atomically on throw
    template<typename Fn>
        requires(std::invocable<Fn&, MidiTrackWriter&>)
    void write_track(Fn&& fn, std::uint64_t eot_delta = 0);

    // Finalizes and consumes writer (subsequent write_track / finish / write_file throw std::logic_error)
    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path); // Handles short writes
};

} // namespace minimidi
```

## 2. Arena-Backed Materialized `MidiFile` Document (same `<minimidi/minimidi.hpp>`)

No second `Message` / `MetaMessage` / `SysExMessage` hierarchy, zero third-party `ankerl::svector`, and no extra header file (`<vector>` is already included by `MidiFileWriter`): each `MidiTrack` stores **24-byte trivially copyable, trivially destructible** internal records (`uint64_t tick` + `variant<ChannelMessage, MetaRef, SysExRef>`) plus one contiguous `bytes_` arena for variable-length Meta/SysEx payloads (zero per-message `malloc`, zero destructor loop), and yields the **exact same `Event`** as `MidiTrackReader` (returned as `const Event` so `track[0] = ev` and `track[0].tick = 96` fail at compile time; edits go through `replace(i, ev)` and `erase(i)`).

```cpp
namespace minimidi {

class MidiTrack {
public:
    std::uint32_t eot_delta = 0; // Preserved End-of-Track (EOT) delta

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t event_count, std::size_t payload_bytes = 0);

    // Yields the exact same minimidi::Event as MidiTrackReader (Meta/SysEx spans borrow from bytes_ arena).
    // Returns const Event so track[0] = ev and track[0].tick = ... are compile errors.
    [[nodiscard]] const Event operator[](std::size_t i) const noexcept;
    [[nodiscard]] const Event at(std::size_t i) const;
    [[nodiscard]] auto        begin() const noexcept; // Forward iterator yielding const Event (use operator[] for O(1) random access)
    [[nodiscard]] auto        end() const noexcept;

    void push(std::uint64_t tick, ChannelMessage msg);
    void push(std::uint64_t tick, Meta msg);
    void push(std::uint64_t tick, SysEx msg);
    void push(const Event& ev); // Self-alias safe: stages Meta/SysEx spans from bytes_ before realloc
    void push_tempo(std::uint64_t tick, std::uint32_t mspq);
    void push_time_signature(std::uint64_t tick, const TimeSignatureData& ts);
    void push_key_signature(std::uint64_t tick, const KeySignatureData& ks);
    void push_text(std::uint64_t tick, MetaType type, std::string_view text);

    void replace(std::size_t i, const Event& ev); // In-place edit (self-alias safe; appends payload to bytes_)
    void erase(std::size_t i);                    // Removes record i (reclaim unused bytes_ via compact())
    void sort();    // Stable sort on 24 B POD records by tick (never touches bytes_ arena)
    void clear() noexcept;
    void compact(); // Reclaims unused bytes_ arena space left by replace() / erase()

    [[nodiscard]] bool operator==(const MidiTrack& other) const noexcept;
};

struct MidiFile {
    std::uint16_t          format   = 1;                // SMF Format 0, 1, or 2
    Division               division = TpqDivision{960}; // tracks.size() is the sole track-count authority
    std::vector<MidiTrack> tracks;

    // Built on MidiFileReader/MidiTrackReader; preserves track order, division, SysEx, unknown Meta, and >127 data bytes
    [[nodiscard]] static MidiFile from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile read_file(const std::filesystem::path& path);

    void sort(); // Stable sort every track by tick

    // Checked write via MidiFileWriter (enforces SMF limits; rejects unsorted ticks before subtraction)
    [[nodiscard]] std::vector<std::uint8_t> to_bytes() const;
    void                                    write_file(const std::filesystem::path& path) const;

    // Separate raw payload replay (rejects unsorted ticks; preserves exact ticks, order, raw payloads incl. >127 bytes, EOT delta;
    // status bytes may be re-encoded deterministically rather than preserving original running status)
    [[nodiscard]] std::vector<std::uint8_t> to_bytes_raw() const;
    void                                    write_file_raw(const std::filesystem::path& path) const;
    bool                                    operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

## 3. Wire Contract, Fidelity Levels & Repo Layout

| Area | Contract (MIDI 1.0 SMF only; MIDI 2.0 Universal MIDI Packet (UMP) gets its own types later) |
|---|---|
| **Input & Lifetime** | Single read-only `ByteSpan`; streaming reads allocate nothing on success. During `MidiTrackReader::for_each`, `Meta::data`/`SysEx::data` point into the caller's input buffer (`ChannelMessage` is 4 B by value). On `MidiTrack`, `const Event` spans borrow from `bytes_` until the track is mutated or destroyed (blocking `track[0] = ev` at compile time; `push(track[0])` and `replace(i, track[j])` stage self-aliased spans before reallocating). |
| **Header & Time** | Formats 0, 1, 2; `Division` (`TpqDivision` or `SmpteDivision`); header bytes beyond 6 skipped. `MidiFileReader::from_bytes()` reads the header in O(1). Single time authority `u64 tick` (delta computed O(1) as `ev.tick - prev_tick`; `to_bytes()` / `to_bytes_raw()` reject unsorted ticks with `std::invalid_argument` before unsigned subtraction); Variable-Length Quantity (VLQ) `> 4` bytes is an error. |
| **Pull Tracks & Errors** | `for (MidiTrackReader t : reader)` yields `MTrk` chunks lazily (enabling O(1) skip & parallel parsing); `t.for_each(fn)` requires `std::invocable<Fn&, const Event&>` returning a type convertible to `bool` (not `std::predicate`, so a stateful visitor may stop after a count), returns `std::optional<std::uint32_t>` (`eot_delta` when EOT is reached, `std::nullopt` on early stop / missing EOT), stops early if `fn` returns `false`, and propagates exceptions unchanged. Structural errors throw `ParseError(byte_offset, track_index, event_index)`. |
| **Writer & Width Checks** | Wide parameter types (`int32_t` pitch-bend value, `uint32_t` format/tpq, `uint64_t` delta/eot_delta) prevent narrowing before validation. Enforces Format 0 `<= 1` track, `ntrks <= 65535` (`uint16_t`), data `<= 127`, `tpq 1..32767`, `mspq <= 16777215`, delta & Meta/SysEx VLQ `< 2^28`, and `MTrk <= UINT32_MAX`. `finish()` / `write_file()` consume the writer (`std::logic_error` on repeat calls or writes after finish). |
| **SMF Edge Rules** | End-of-Track (EOT) delta counts toward track length; trailing bytes after EOT and unknown chunks skip by declared length; `0xF0`/`0xF7` carry VLQ lengths; running status carries across Meta/SysEx for real-world files. |
| **3 Fidelity Levels** | **Message semantics** (`symusic::Score` round-trip) · **Raw payload** (streaming `Event` bytes as written) · **Raw payload replay** (`MidiFile::to_bytes_raw()` / `write_file_raw()`, preserving exact ticks, order, raw payloads incl. `>127` bytes, unknown Meta/SysEx, and EOT delta while re-encoding status bytes deterministically). |

<DetailBox title="Repository Layout & Legacy Parser Defects Fixed">

```text
minimidi/
  include/minimidi/minimidi.hpp  # Zero-dep C++20 single header (Event, MidiFileReader/Writer, 24B arena MidiFile)
  bindings/python/               # Optional standalone Python binding (pip install minimidi, zero dep on symusic)
  tests/ & bench/                # Malformed VLQ/SMPTE/SysEx corpus & streaming vs materialized benchmarks
  cmake/                         # minimidi::minimidi install export + ConfigVersion.cmake
  docs/ & AGENTS.md              # Wire-format contract, unified C++20 rules, agent routing
```

1. Symmetric 2×3 naming (`MidiFile` / `MidiFileReader` / `MidiFileWriter` + `MidiTrack` / `MidiTrackReader` / `MidiTrackWriter`) eliminates `Smf*` vs `Midi*` splits, `*View` suffixes, and `TrackRange` boilerplate.
2. Mutually exclusive sum types eliminate `0xFF` Meta channel masking (only `ChannelMessage` has `channel`) and prevent cross-event calls like `pitch_bend()` on a `NoteOn`.
3. Explicit `Meta::type` fixes the SMF wire gap where the VLQ length separates `meta_type` from `meta_data` (true zero-copy), and `const Event` returns prevent accidental mutation of temporary `Event` values (`track[0] = ev`).
4. Eliminates buffer over-reads, `reinterpret_cast` type-punning Undefined Behavior (UB), SMPTE timecode union UB, and public `ankerl::svector` dependency leaks; preserves EOT delta (`std::optional<std::uint32_t>`), handles `0xF7` SysEx continuation packets, drops mutable derived `delta_tick`, and bans `std::ios_base::failure`.

</DetailBox>
