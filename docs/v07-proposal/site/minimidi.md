---
title: minimidi
---

<TrackBanner
  track="Standalone minimidi v0.10"
  version="0.7 Tier-1 & Tier-2 · PRIVATE"
  versionTone="green"
  title="minimidi"
  summary="Standalone C++20 Standard MIDI File (SMF) library linked PRIVATE in symusic: 0.7 ships both Tier-1 zero-allocation streaming (ticks per quarter (TPQ) and Society of Motion Picture and Television Engineers (SMPTE) timecode) and Tier-2 lossless MidiFile Document Object Model (DOM) backed by SmallBytes Small Buffer Optimization (SBO) with byte replay."
/>

<MinimidiSvg />

<div class="rev-strip">
  <span><strong>Direct links:</strong> <a href="/headers.html#minimidi-hpp">Tier-1 <code>minimidi.hpp</code></a> · <a href="/headers.html#minimidi-file">Tier-2 <code>midi_file.hpp</code></a> · <a href="/headers.html#layout-minimidi">Repo layout</a> · <a href="/headers.html#cmake-options">CMake <code>MINIMIDI_*</code> options</a></span>
</div>

## Tier-1 Streaming Read & Checked Write (`include/minimidi/`)

```cpp
namespace minimidi {

using ByteSpan   = std::span<const std::uint8_t>;
using SmallBytes = ankerl::svector<std::uint8_t, 7>; // 8 bytes inline (7B payload + 1B size); 0 heap alloc for channel & common Meta

enum class Control : std::uint8_t { Continue, Stop };

// SMF Header timing division: ticks per quarter (TPQ) or Society of Motion Picture and Television Engineers (SMPTE) timecode
struct TpqDivision {
    std::uint16_t ticks_per_quarter;
};

struct SmpteDivision {
    std::int8_t  frames_per_second;
    std::uint8_t ticks_per_frame;
};
using Division = std::variant<TpqDivision, SmpteDivision>;

struct Header {
    std::uint16_t format      = 1; // SMF Format 0, 1, or 2
    std::uint16_t track_count = 0;
    Division      division    = TpqDivision{960};
};

// EventKind::SysEx = System Exclusive message
enum class EventKind : std::uint8_t { Channel, Meta, SysEx };
enum class MessageType : std::uint8_t {
    NoteOff = 0x80, NoteOn = 0x90, PolyPressure = 0xA0, ControlChange = 0xB0,
    ProgramChange = 0xC0, ChannelPressure = 0xD0, PitchBend = 0xE0, SysEx = 0xF0, Meta = 0xFF
};
enum class MetaType : std::uint8_t {
    Text = 0x01, TrackName = 0x03, Lyric = 0x05, Marker = 0x06,
    EndOfTrack = 0x2F, SetTempo = 0x51, SmpteOffset = 0x54, TimeSignature = 0x58, KeySignature = 0x59
};

struct EventView {
    std::uint32_t delta_tick;
    std::uint64_t abs_tick;
    EventKind     kind;
    std::uint8_t  status;      // Raw status byte (Channel 0x8n..0xEn / 0xFF Meta / 0xF0 / 0xF7)
    ByteSpan      payload;     // Points into input buffer (incl. >127 data bytes; for Meta, payload[0] is meta_type)

    [[nodiscard]] MessageType                 message_type() const noexcept;
    [[nodiscard]] std::optional<std::uint8_t> channel() const noexcept;     // Channel messages only
    [[nodiscard]] bool                        is_note_off() const noexcept; // 0x8n or 0x9n with velocity == 0
    [[nodiscard]] std::uint8_t                data1() const noexcept;       // Channel data byte 1
    [[nodiscard]] std::uint8_t                data2() const noexcept;       // Channel data byte 2 (0 for 1-byte msgs)
    [[nodiscard]] std::optional<MetaType>     meta_type() const noexcept;   // Meta messages only (payload[0])
    [[nodiscard]] ByteSpan                    meta_data() const noexcept;   // Meta payload after meta_type (payload.subspan(1))
};

struct ParseError : std::runtime_error {
    std::size_t byte_offset = 0;
    std::size_t track_index = 0;
    std::size_t event_index = 0;
    ParseError(const std::string& msg, std::size_t off, std::size_t trk, std::size_t ev);
};

template<typename V>
concept SmfVisitor = requires(V& v, const Header& h, std::size_t idx,
                              const EventView& ev, std::size_t off) {
    { v.on_header(h) }           -> std::same_as<Control>;
    { v.on_track_begin(idx) }    -> std::same_as<Control>;
    { v.on_event(ev, idx, off) } -> std::same_as<Control>;
    { v.on_track_end(idx) }      -> std::same_as<Control>;
};

// Zero heap allocation on success; Stop halts without scanning further; exceptions propagate unchanged
template<SmfVisitor Visitor>
void read_smf(ByteSpan bytes, Visitor& visitor);

// In-memory non-seeking writer: validates data <= 127, tpq 1..32767, mspq (microseconds per quarter) <= 16777215, delta < 2^28;
// throws on invalid input and discards partial output
class TrackWriter {
public:
    void write_channel(std::uint32_t delta, std::uint8_t status, ByteSpan data);
    void write_meta(std::uint32_t delta, std::uint8_t meta_type, ByteSpan data);
    void write_sysex(std::uint32_t delta, std::uint8_t kind, ByteSpan data); // 0xF0 / 0xF7
    void end_track(std::uint32_t eot_delta = 0); // Backfills MTrk chunk length
};

class SmfWriter {
public:
    SmfWriter(std::uint16_t format, Division division);                // Supports both TpqDivision (1..32767) & SmpteDivision
    SmfWriter(std::uint16_t format, std::uint16_t ticks_per_quarter);  // Convenience; validates tpq 1..32767
    [[nodiscard]] TrackWriter               begin_track();
    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path); // Handles short writes
};

} // namespace minimidi
```

## Tier-2 Lossless `MidiFile` DOM (`include/minimidi/midi_file.hpp`)

```cpp
namespace minimidi {

struct Message {
    std::uint32_t delta_tick = 0;
    std::uint64_t abs_tick   = 0;
    EventKind     kind       = EventKind::Channel;
    std::uint8_t  status     = 0;   // Raw status byte (Channel / 0xFF Meta / 0xF0 / 0xF7)
    SmallBytes    payload;          // 8B inline SBO (0 heap alloc <= 7B; keeps >127 data bytes verbatim)

    [[nodiscard]] static Message from_view(const EventView& ev);
    // Safe typed factories (replacing legacy reinterpret_cast cast<NoteOn>() Undefined Behavior (UB))
    [[nodiscard]] static Message note_on(std::uint64_t tick, std::uint8_t ch, std::uint8_t pitch, std::uint8_t velocity);
    [[nodiscard]] static Message note_off(std::uint64_t tick, std::uint8_t ch, std::uint8_t pitch, std::uint8_t velocity = 0);
    [[nodiscard]] static Message control_change(std::uint64_t tick, std::uint8_t ch, std::uint8_t num, std::uint8_t val);
    [[nodiscard]] static Message program_change(std::uint64_t tick, std::uint8_t ch, std::uint8_t program);
    [[nodiscard]] static Message pitch_bend(std::uint64_t tick, std::uint8_t ch, std::int16_t value);
    [[nodiscard]] static Message set_tempo(std::uint64_t tick, std::uint32_t mspq);
    [[nodiscard]] static Message time_signature(std::uint64_t tick, std::uint8_t num, std::uint8_t den);
    [[nodiscard]] static Message key_signature(std::uint64_t tick, std::int8_t fifths, bool minor);
    [[nodiscard]] static Message meta(std::uint64_t tick, MetaType type, ByteSpan data);
    [[nodiscard]] static Message sysex(std::uint64_t tick, std::uint8_t kind, ByteSpan data);

    [[nodiscard]] MessageType                 message_type() const noexcept;
    [[nodiscard]] std::optional<std::uint8_t> channel() const noexcept;
    [[nodiscard]] bool                        is_note_off() const noexcept;
    [[nodiscard]] std::uint8_t                data1() const noexcept;
    [[nodiscard]] std::uint8_t                data2() const noexcept;
    [[nodiscard]] std::optional<MetaType>     meta_type() const noexcept;
    [[nodiscard]] ByteSpan                    meta_data() const noexcept;
    bool operator==(const Message&) const = default;
};

struct MidiTrack {
    std::vector<Message> messages;
    std::uint32_t        eot_delta = 0; // Preserved End-of-Track (EOT) delta
    void sort();                        // Stable sort by abs_tick & recompute delta_tick
    bool operator==(const MidiTrack&) const = default;
};

struct MidiFile {
    Header                 header{};
    std::vector<MidiTrack> tracks;

    // Built on Tier-1 read_smf(); preserves track order, division, SysEx, unknown Meta, and >127 data bytes
    [[nodiscard]] static MidiFile             from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile             read_file(const std::filesystem::path& path);

    void sort(); // Stable sort every track by abs_tick

    // Checked write (enforces all SMF wire limits via SmfWriter for both TpqDivision & SmpteDivision)
    [[nodiscard]] std::vector<std::uint8_t>   to_bytes() const;
    void                                      write_file(const std::filesystem::path& path) const;

    // Lossless byte replay (separate path: writes raw payloads unchanged, incl. >127 bytes)
    [[nodiscard]] std::vector<std::uint8_t>   to_bytes_raw() const;
    void                                      write_file_raw(const std::filesystem::path& path) const;
    bool operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

## Wire Contract, Fidelity Levels & Repo Layout

| Area | Contract (MIDI 1.0 SMF only; MIDI 2.0 Universal MIDI Packet (UMP) gets its own types later) |
|---|---|
| **Input & Lifetime** | Single read-only `ByteSpan`; zero heap allocation on success. `EventView` lives during its callback; `payload` points into the caller's input buffer. |
| **Header & Time** | Formats 0, 1, 2; `Division` (`TpqDivision` or `SmpteDivision`); header bytes beyond 6 skipped. Each event carries raw `delta_tick` and `u64 abs_tick`; Variable-Length Quantity (VLQ) `> 4` bytes is an error. |
| **Visitor & Errors** | Fixed order: `on_header` → (`on_track_begin` → `on_event*` → `on_track_end`)*. `Control::Stop` halts immediately; exceptions propagate unchanged. Structural errors throw `ParseError` with `(byte_offset, track_index, event_index)`. |
| **SMF Edge Rules** | End-of-Track (EOT) delta counts toward track length; trailing bytes after EOT and unknown chunks skip by declared length; `0xF0`/`0xF7` carry VLQ lengths; running status carries across Meta/System Exclusive (SysEx) for real-world files. |
| **3 Fidelity Levels** | **Message semantics** (`symusic::Score` round-trip) · **Raw payload** (Tier-1 `EventView` bytes as written) · **Byte replay** (Tier-2 `to_bytes_raw()` / `write_file_raw()`, separate from checked `to_bytes()` / `write_file()`). |

<DetailBox title="Repository Layout & Legacy Parser Defects Fixed">

```text
minimidi/
  include/minimidi/           # Tier-1 streaming SMF + Tier-2 lossless MidiFile DOM headers (C++20)
  include/minimidi/detail/    # Private VLQ, status-byte, SmallBytes (svector), and wire encoder helpers
  tests/ & bench/             # Malformed VLQ/SMPTE/SysEx corpus & throughput benchmarks
  cmake/                      # minimidi::minimidi install export + ConfigVersion.cmake
  docs/ & AGENTS.md           # Wire-format contract, unified C++20 rules, agent routing
```

1. `0xFF` Meta `channel()` now returns `std::nullopt` instead of masking low nibble into channel 15.
2. Eliminates buffer over-reads, `reinterpret_cast` type-punning Undefined Behavior (UB), and SMPTE timecode union UB.
3. Preserves EOT delta and handles `0xF7` SysEx continuation packets.
4. Bans `std::ios_base::failure`; structural errors report `byte_offset`, `track_index`, and `event_index`.

</DetailBox>
