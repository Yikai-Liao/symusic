---
title: minimidi
---

<TrackBanner
  track="Standalone minimidi v0.10"
  version="0.7 Single Header · Pure Stdlib"
  versionTone="green"
  title="minimidi"
  summary="Standalone C++20 stdlib-only Standard MIDI File (SMF) single header (<minimidi/minimidi.hpp>) linked PRIVATE in symusic: one unified Event model (4-byte ChannelMessage + zero-copy MetaView/SysExView), pull SmfView/TrackView streaming, scoped SmfWriter::write_track, and a 24-byte arena-backed lossless MidiFile Document Object Model (DOM) with byte replay."
/>

<MinimidiSvg />

<div class="rev-strip">
  <span><strong>Direct links:</strong> <a href="/headers.html#minimidi-hpp">Single header <code>minimidi/minimidi.hpp</code></a> · <a href="/headers.html#layout-minimidi">Repo layout</a> · <a href="/headers.html#cmake-options">CMake <code>MINIMIDI_*</code> options</a></span>
</div>

## 1. Unified Event Model, Streaming Views & Scoped Writer (`include/minimidi/minimidi.hpp`)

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
    [[nodiscard]] static PitchBend from_value(std::int16_t value);  // symmetric encode (only on PitchBend)
    bool                           operator==(const PitchBend&) const = default;
};

using ChannelBody = std::variant<
    NoteOff, NoteOn, PolyPressure, ControlChange,
    ProgramChange, ChannelPressure, PitchBend>; // 3 B (2 B payload + 1 B tag)

// Composed 4 B value shared identically by streaming TrackView and owning MidiTrack:
// channel declared once (never repeated 7x), trivially copyable, zero heap allocations
struct ChannelMessage {
    std::uint8_t channel = 0; // 0..15
    ChannelBody  body    = NoteOff{};

    [[nodiscard]] bool is_note_off() const noexcept; // NoteOff or (NoteOn && velocity == 0)
    bool               operator==(const ChannelMessage&) const = default;
};

// Zero-copy views for variable-length Meta & System Exclusive (SysEx):
// explicit type/kind byte fixes the SMF wire gap where VLQ length sits between meta_type and data
struct MetaView {
    std::uint8_t type = 0;
    ByteSpan     data = {};

    [[nodiscard]] std::optional<std::uint32_t>     tempo_mspq() const noexcept;
    [[nodiscard]] std::optional<TimeSignatureData> time_signature() const noexcept;
    [[nodiscard]] std::optional<KeySignatureData>  key_signature() const noexcept;
    [[nodiscard]] std::string_view                 text() const noexcept;
};

struct SysExView {
    std::uint8_t kind = 0xF0; // 0xF0 or 0xF7
    ByteSpan     data = {};
};

using EventBody = std::variant<ChannelMessage, MetaView, SysExView>;

// Single unified Event type across the entire library (single time authority: monotonic u64 tick)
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

// Lightweight MTrk chunk slice: zero heap alloc, supports O(1) track skip & parallel parsing
class TrackView {
public:
    [[nodiscard]] std::size_t track_index() const noexcept;
    [[nodiscard]] ByteSpan    raw_bytes() const noexcept;

    // Streams Events in file order keeping cursor in registers; stops early if fn returns false; returns eot_delta
    template<typename Fn>
        requires(std::invocable<Fn&, const Event&>)
    std::uint32_t for_each(Fn&& fn) const;
};

// Pull SMF reader: O(1) header access, zero heap allocations, no 4-callback Visitor or Control enum
class SmfView {
public:
    Header header{};

    [[nodiscard]] static SmfView parse(ByteSpan bytes); // Validates MThd in O(1) without scanning tracks
    [[nodiscard]] TrackRange     tracks() const noexcept; // Range yielding TrackView (for (TrackView t : smf.tracks()))
};

// Scoped non-copyable track writer passed into SmfWriter::write_track
class TrackWriter {
public:
    TrackWriter(const TrackWriter&)            = delete;
    TrackWriter& operator=(const TrackWriter&) = delete;

    void write(std::uint32_t delta, ChannelMessage msg);
    void write(std::uint32_t delta, MetaView msg);
    void write(std::uint32_t delta, SysExView msg);
    void write(std::uint32_t delta, const EventBody& body);
    void write_tempo(std::uint32_t delta, std::uint32_t mspq);
    void write_time_signature(std::uint32_t delta, const TimeSignatureData& ts);
    void write_key_signature(std::uint32_t delta, const KeySignatureData& ks);
    void write_text(std::uint32_t delta, MetaType type, std::string_view text);
};

// In-memory non-seeking checked writer: validates data <= 127, tpq 1..32767, mspq <= 16777215, delta < 2^28
class SmfWriter {
public:
    SmfWriter(std::uint16_t format, Division division);
    SmfWriter(std::uint16_t format, std::uint16_t ticks_per_quarter);

    // Scoped track write: auto-writes EOT, backfills MTrk length, rolls back atomically on throw
    template<typename Fn>
        requires(std::invocable<Fn&, TrackWriter&>)
    void write_track(Fn&& fn, std::uint32_t eot_delta = 0);

    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path); // Handles short writes
};

} // namespace minimidi
```

## 2. Arena-Backed Lossless `MidiFile` DOM (same `<minimidi/minimidi.hpp>`)

No second `Message` / `MetaMessage` / `SysExMessage` hierarchy, zero third-party `ankerl::svector`, and no extra header file (`<vector>` is already included by `SmfWriter`): each `MidiTrack` stores **24-byte trivially copyable, trivially destructible** internal records (`uint64_t tick` + `variant<ChannelMessage, MetaRef, SysExRef>`) plus one contiguous `bytes_` arena for variable-length Meta/SysEx payloads (zero per-message `malloc`, zero destructor loop), and yields the **exact same `Event`** as `TrackView`.

```cpp
namespace minimidi {

class MidiTrack {
public:
    std::uint32_t eot_delta = 0; // Preserved End-of-Track (EOT) delta

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t event_count, std::size_t payload_bytes = 0);

    // Yields the exact same minimidi::Event as TrackView (Meta/SysEx spans borrow from bytes_ arena)
    [[nodiscard]] Event  operator[](std::size_t i) const noexcept;
    [[nodiscard]] Event  at(std::size_t i) const;
    [[nodiscard]] auto   begin() const noexcept; // Random-access iterator yielding Event
    [[nodiscard]] auto   end() const noexcept;

    void push(std::uint64_t tick, ChannelMessage msg);
    void push(std::uint64_t tick, MetaView msg);
    void push(std::uint64_t tick, SysExView msg);
    void push(const Event& ev);
    void push_tempo(std::uint64_t tick, std::uint32_t mspq);
    void push_time_signature(std::uint64_t tick, const TimeSignatureData& ts);
    void push_key_signature(std::uint64_t tick, const KeySignatureData& ks);
    void push_text(std::uint64_t tick, MetaType type, std::string_view text);

    void sort();    // Stable sort on 24 B POD records by tick (never touches bytes_ arena)
    void clear() noexcept;
    void compact(); // Reclaims unused bytes_ arena space if needed

    [[nodiscard]] bool operator==(const MidiTrack& other) const noexcept;
};

struct MidiFile {
    Header                 header{};
    std::vector<MidiTrack> tracks;

    // Built on SmfView/TrackView; preserves track order, division, SysEx, unknown Meta, and >127 data bytes
    [[nodiscard]] static MidiFile from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile read_file(const std::filesystem::path& path);

    void sort(); // Stable sort every track by tick

    // Checked write via SmfWriter (enforces all SMF wire limits; computes O(1) deltas from tick)
    [[nodiscard]] std::vector<std::uint8_t> to_bytes() const;
    void                                    write_file(const std::filesystem::path& path) const;

    // Separate lossless byte replay (writes raw payloads unchanged, incl. >127 data bytes)
    [[nodiscard]] std::vector<std::uint8_t> to_bytes_raw() const;
    void                                    write_file_raw(const std::filesystem::path& path) const;
    bool                                    operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

## 3. Wire Contract, Fidelity Levels & Repo Layout

| Area | Contract (MIDI 1.0 SMF only; MIDI 2.0 Universal MIDI Packet (UMP) gets its own types later) |
|---|---|
| **Input & Lifetime** | Single read-only `ByteSpan`; streaming reads allocate nothing on success. During `TrackView::for_each`, `MetaView`/`SysExView` spans point into the caller's input buffer (`ChannelMessage` is 4 B by value). On `MidiTrack`, spans borrow from the track's `bytes_` arena until the track is mutated or destroyed. |
| **Header & Time** | Formats 0, 1, 2; `Division` (`TpqDivision` or `SmpteDivision`); header bytes beyond 6 skipped. `SmfView::parse()` reads the header in O(1). Single time authority `u64 tick` (delta computed O(1) as `ev.tick - prev_tick`); Variable-Length Quantity (VLQ) `> 4` bytes is an error. |
| **Pull Tracks & Errors** | `for (TrackView t : smf.tracks())` yields `MTrk` chunks lazily (enabling O(1) skip & parallel parsing); `t.for_each(fn)` returns `eot_delta`, stops early if `fn` returns `false`, and propagates exceptions unchanged. Structural errors throw `ParseError(byte_offset, track_index, event_index)`. |
| **SMF Edge Rules** | End-of-Track (EOT) delta counts toward track length; trailing bytes after EOT and unknown chunks skip by declared length; `0xF0`/`0xF7` carry VLQ lengths; running status carries across Meta/SysEx for real-world files. |
| **3 Fidelity Levels** | **Message semantics** (`symusic::Score` round-trip) · **Raw payload** (streaming `Event` bytes as written) · **Byte replay** (`MidiFile::to_bytes_raw()` / `write_file_raw()`, separate from checked `to_bytes()` / `write_file()`). |

<DetailBox title="Repository Layout & Legacy Parser Defects Fixed">

```text
minimidi/
  include/minimidi/minimidi.hpp  # Zero-dep C++20 single header (Event, SmfView/TrackView, SmfWriter, 24B arena MidiFile)
  tests/ & bench/                # Malformed VLQ/SMPTE/SysEx corpus & throughput benchmarks
  cmake/                         # minimidi::minimidi install export + ConfigVersion.cmake
  docs/ & AGENTS.md              # Wire-format contract, unified C++20 rules, agent routing
```

1. Mutually exclusive sum types eliminate `0xFF` Meta channel masking (only `ChannelMessage` has `channel`) and prevent cross-event calls like `pitch_bend()` on a `NoteOn`.
2. Explicit `MetaView::type` fixes the SMF wire gap where the VLQ length separates `meta_type` from `meta_data` (true zero-copy).
3. Eliminates buffer over-reads, `reinterpret_cast` type-punning Undefined Behavior (UB), SMPTE timecode union UB, and public `ankerl::svector` dependency leaks.
4. Preserves EOT delta, handles `0xF7` SysEx continuation packets, drops mutable derived `delta_tick`, and bans `std::ios_base::failure`.

</DetailBox>
