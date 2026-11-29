---
title: minimidi
---

<TrackBanner
  track="独立仓 minimidi v0.10"
  version="0.7 Tier-1 & Tier-2 · PRIVATE"
  versionTone="green"
  title="minimidi"
  summary="独立 C++20 Standard MIDI File (SMF) 读写库，作为 PRIVATE 依赖隐藏在 symusic 内部：0.7 同时交付 Tier-1 零堆分配流式解析/校验写出（支持 ticks per quarter (TPQ) 与 Society of Motion Picture and Television Engineers (SMPTE) 时间码）及基于 SmallBytes 小缓冲优化（Small Buffer Optimization, SBO）的 Tier-2 无损 MidiFile 对象树（Document Object Model, DOM）与字节回放。"
/>

<MinimidiSvg />

<div class="rev-strip">
  <span><strong>快速直达：</strong><a href="/zh/headers.html#minimidi-hpp">Tier-1 <code>minimidi.hpp</code></a> · <a href="/zh/headers.html#minimidi-file">Tier-2 <code>midi_file.hpp</code></a> · <a href="/zh/headers.html#layout-minimidi">仓库目录结构</a> · <a href="/zh/headers.html#cmake-options">CMake <code>MINIMIDI_*</code> 入参</a></span>
</div>

## Tier-1 流式读取与校验写出 (`include/minimidi/`)

```cpp
namespace minimidi {

using ByteSpan   = std::span<const std::uint8_t>;
using SmallBytes = ankerl::svector<std::uint8_t, 7>; // 8 字节栈内联（7B 负载 + 1B 长度），通道消息与常见 Meta 零堆分配

enum class Control : std::uint8_t { Continue, Stop };

// SMF Header 时间分频：ticks per quarter (TPQ) 或 Society of Motion Picture and Television Engineers (SMPTE) 帧率时间码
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

// EventKind::SysEx = System Exclusive (系统专有消息)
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
    std::uint8_t  status;      // 原始状态字节（Channel 0x8n..0xEn / 0xFF Meta / 0xF0 / 0xF7）
    ByteSpan      payload;     // 直指输入只读缓冲（含 >127 数据字节；Meta 的 payload[0] 为 meta_type）

    [[nodiscard]] MessageType                 message_type() const noexcept;
    [[nodiscard]] std::optional<std::uint8_t> channel() const noexcept;     // 仅 Channel 消息有值
    [[nodiscard]] bool                        is_note_off() const noexcept; // 0x8n 或 velocity == 0 的 0x9n
    [[nodiscard]] std::uint8_t                data1() const noexcept;       // 通道数据字节 1
    [[nodiscard]] std::uint8_t                data2() const noexcept;       // 通道数据字节 2（单字节消息返回 0）
    [[nodiscard]] std::optional<MetaType>     meta_type() const noexcept;   // 仅 Meta 消息有值（payload[0]）
    [[nodiscard]] ByteSpan                    meta_data() const noexcept;   // Meta 数据区（payload.subspan(1)）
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

// 成功路径零堆分配；返回 Stop 立即停止后续检查；回调异常原样传播
template<SmfVisitor Visitor>
void read_smf(ByteSpan bytes, Visitor& visitor);

// 内存无 seek 写出器：校验数据字节 <= 127、tpq 1..32767、mspq（microseconds per quarter）<= 16777215、delta < 2^28；
// 任意校验失败抛异常并丢弃半成品
class TrackWriter {
public:
    void write_channel(std::uint32_t delta, std::uint8_t status, ByteSpan data);
    void write_meta(std::uint32_t delta, std::uint8_t meta_type, ByteSpan data);
    void write_sysex(std::uint32_t delta, std::uint8_t kind, ByteSpan data); // 0xF0 / 0xF7
    void end_track(std::uint32_t eot_delta = 0); // 回填当前 MTrk chunk 长度
};

class SmfWriter {
public:
    SmfWriter(std::uint16_t format, Division division);                // 同时支持 TpqDivision (1..32767) 与 SmpteDivision
    SmfWriter(std::uint16_t format, std::uint16_t ticks_per_quarter);  // 便捷重载；校验 tpq 1..32767
    [[nodiscard]] TrackWriter               begin_track();
    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path); // 循环处理 short write
};

} // namespace minimidi
```

## Tier-2 无损 `MidiFile` 对象树 (`include/minimidi/midi_file.hpp`)

```cpp
namespace minimidi {

struct Message {
    std::uint32_t delta_tick = 0;
    std::uint64_t abs_tick   = 0;
    EventKind     kind       = EventKind::Channel;
    std::uint8_t  status     = 0;   // 原始状态字节（Channel / 0xFF Meta / 0xF0 / 0xF7）
    SmallBytes    payload;          // 8 字节栈内联 SBO（<=7B 零堆分配；原样保留 >127 通道数据字节）

    [[nodiscard]] static Message from_view(const EventView& ev);
    // 安全类型化工厂（取代旧版 reinterpret_cast cast<NoteOn>() 未定义行为）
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
    std::uint32_t        eot_delta = 0; // 保留轨末 End-of-Track (EOT) delta
    void sort();                        // 按 abs_tick 稳定排序并重算 delta_tick
    bool operator==(const MidiTrack&) const = default;
};

struct MidiFile {
    Header                 header{};
    std::vector<MidiTrack> tracks;

    // 直接构建于 Tier-1 read_smf() 之上，保留轨序、时间分频、SysEx、未知 Meta 与 >127 数据字节
    [[nodiscard]] static MidiFile             from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile             read_file(const std::filesystem::path& path);

    void sort(); // 对全部轨道按 abs_tick 稳定排序

    // 严格校验写出（走 SmfWriter，支持 TpqDivision 与 SmpteDivision）
    [[nodiscard]] std::vector<std::uint8_t>   to_bytes() const;
    void                                      write_file(const std::filesystem::path& path) const;

    // 无损字节回放（独立路径：按原样回写原始负载，包含 >127 字节，不削弱校验写出契约）
    [[nodiscard]] std::vector<std::uint8_t>   to_bytes_raw() const;
    void                                      write_file_raw(const std::filesystem::path& path) const;
    bool operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

## 线层契约、三档保真度与仓库目录布局

| 维度 | 契约（仅覆盖 MIDI 1.0 SMF；未来 MIDI 2.0 Universal MIDI Packet (UMP) 单独建类型） |
|---|---|
| **输入与生命周期** | 单段只读 `ByteSpan`，成功路径零堆分配。`EventView` 在回调期间有效，`payload` 直指调用方输入缓冲。 |
| **文件头与时间** | 支持 Format 0 / 1 / 2 与 `Division`（`TpqDivision` / `SmpteDivision`），超出 6 字节的 Header 扩展跳过；携带原始 `delta_tick` 与 `u64 abs_tick`，超过 4 字节的 Variable-Length Quantity (VLQ，变长整数) 报错。 |
| **回调顺序与错误** | 固定顺序：`on_header` → (`on_track_begin` → `on_event*` → `on_track_end`)*；返回 `Control::Stop` 立即停止；异常原样传播；结构错误抛 `ParseError(byte_offset, track_index, event_index)`。 |
| **SMF 边界细节** | End-of-Track (EOT，轨末标记) 的 delta 计入轨道长度，EOT 后尾随字节及未知 chunk 按声明长度跳过；`0xF0`/`0xF7` 均带 VLQ 长度；兼容真实文件跨 Meta / System Exclusive (SysEx) 复用 Running Status。 |
| **三档保真度** | **消息语义**（`symusic::Score` 往返）· **原始负载**（Tier-1 `EventView` 原样字节）· **字节回放**（Tier-2 `to_bytes_raw()` / `write_file_raw()`，独立于严格校验的 `to_bytes()` / `write_file()`）。 |

<DetailBox title="minimidi 仓库目录结构与已修复的旧版缺陷">

```text
minimidi/
  include/minimidi/           # Tier-1 流式 SMF + Tier-2 无损 MidiFile 对象树头文件（C++20）
  include/minimidi/detail/    # 私有 VLQ、状态字节、SmallBytes (svector) 与编码辅助
  tests/ & bench/             # 畸形 VLQ / SMPTE / SysEx 测试语料与吞吐基准
  cmake/                      # minimidi::minimidi 安装导出与 ConfigVersion.cmake
  docs/ & AGENTS.md           # 线格式契约、统一 C++20 规范与代理路由
```

1. `0xFF` Meta 事件的 `channel()` 由低 4 位掩码（此前误归通道 15 导致歌词错轨）改为返回 `std::nullopt`。
2. 修复缓冲区越界读、`reinterpret_cast` 强转未定义行为（Undefined Behavior, UB）与 SMPTE 时间码 union UB。
3. 修复轨末 EOT delta 丢失与 `0xF7` SysEx 续包处理。
4. 禁用 `std::ios_base::failure`，结构错误统一携带 `byte_offset`、`track_index`、`event_index`。

</DetailBox>
