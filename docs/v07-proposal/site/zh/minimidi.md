---
title: minimidi
---

<TrackBanner
  track="独立仓 minimidi v0.10"
  version="0.7 单头文件 · 纯标准库"
  versionTone="green"
  title="minimidi"
  summary="独立纯 C++20 标准库 Standard MIDI File (SMF) 单头文件（<minimidi/minimidi.hpp>），作为 PRIVATE 依赖隐藏在 symusic 内部：全库统一为一套 Event 模型（4 字节 ChannelMessage + 零拷贝 MetaView/SysExView），提供拉取式 SmfView/TrackView 流式解析、作用域 SmfWriter::write_track 写出，以及 24 字节单块字节 Arena 支撑的无损 MidiFile 对象树（Document Object Model, DOM）与字节回放。"
/>

<MinimidiSvg />

<div class="rev-strip">
  <span><strong>快速直达：</strong><a href="/zh/headers.html#minimidi-hpp">单头文件 <code>minimidi/minimidi.hpp</code></a> · <a href="/zh/headers.html#layout-minimidi">仓库目录结构</a> · <a href="/zh/headers.html#cmake-options">CMake <code>MINIMIDI_*</code> 入参</a></span>
</div>

## 1. 统一事件模型、流式视图与作用域写出 (`include/minimidi/minimidi.hpp`)

```cpp
namespace minimidi {

using ByteSpan = std::span<const std::uint8_t>;

// SMF Header 时间分频：ticks per quarter (TPQ) 或 Society of Motion Picture and Television Engineers (SMPTE) 帧率时间码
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

// 定长通道消息载荷（1..2 B；原样保留畸形 >127 数据字节以支持无损重放）
struct NoteOff         { std::uint8_t pitch = 0, velocity = 0; bool operator==(const NoteOff&) const = default; };
struct NoteOn          { std::uint8_t pitch = 0, velocity = 0;
                         [[nodiscard]] bool is_note_off() const noexcept { return velocity == 0; }
                         bool operator==(const NoteOn&) const = default; };
struct PolyPressure    { std::uint8_t pitch = 0, pressure = 0; bool operator==(const PolyPressure&) const = default; };
struct ControlChange   { std::uint8_t number = 0, value = 0;   bool operator==(const ControlChange&) const = default; };
struct ProgramChange   { std::uint8_t program = 0;             bool operator==(const ProgramChange&) const = default; };
struct ChannelPressure { std::uint8_t pressure = 0;            bool operator==(const ChannelPressure&) const = default; };
struct PitchBend {
    std::uint8_t lsb = 0, msb = 64; // 中位 = 0（8192 -> lsb=0, msb=64）
    [[nodiscard]] std::int16_t     value() const noexcept;          // 读写对称 14-bit 解码（-8192..8191）
    [[nodiscard]] static PitchBend from_value(std::int16_t value);  // 仅 PitchBend 暴露弯音值编解码
    bool                           operator==(const PitchBend&) const = default;
};

using ChannelBody = std::variant<
    NoteOff, NoteOn, PolyPressure, ControlChange,
    ProgramChange, ChannelPressure, PitchBend>; // 3 B（2 B 载荷 + 1 B 标签）

// 流式 TrackView 与拥有型 MidiTrack 共享的 4 B 组合值类型：
// channel 只声明一次（不重复 7 遍），平凡可拷贝/可析构，零堆分配
struct ChannelMessage {
    std::uint8_t channel = 0; // 0..15
    ChannelBody  body    = NoteOff{};

    [[nodiscard]] bool is_note_off() const noexcept; // NoteOff 或 velocity == 0 的 NoteOn
    bool               operator==(const ChannelMessage&) const = default;
};

// 变长 Meta 与 System Exclusive (SysEx) 零拷贝视图：
// type/kind 独立为显式字段，避开 SMF 字节流里 VLQ 长度横亘在 meta_type 与 data 之间的间隙
struct MetaView {
    std::uint8_t type = 0;
    ByteSpan     data = {};

    [[nodiscard]] std::optional<std::uint32_t>     tempo_mspq() const noexcept;
    [[nodiscard]] std::optional<TimeSignatureData> time_signature() const noexcept;
    [[nodiscard]] std::optional<KeySignatureData>  key_signature() const noexcept;
    [[nodiscard]] std::string_view                 text() const noexcept;
};

struct SysExView {
    std::uint8_t kind = 0xF0; // 0xF0 或 0xF7
    ByteSpan     data = {};
};

using EventBody = std::variant<ChannelMessage, MetaView, SysExView>;

// 全库唯一事件类型（单一时间真相源：单调递增 u64 tick）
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

// 轻量 MTrk 轨切片：零堆分配，支持 O(1) 跳轨与多线程并行解析
class TrackView {
public:
    [[nodiscard]] std::size_t track_index() const noexcept;
    [[nodiscard]] ByteSpan    raw_bytes() const noexcept;

    // 按文件顺序流式回调 Event（游标驻留寄存器）；fn 返回 false 立即早停；直接返回 eot_delta
    template<typename Fn>
        requires(std::invocable<Fn&, const Event&>)
    std::uint32_t for_each(Fn&& fn) const;
};

// 拉取式 SMF 读取器：O(1) 读文件头，零堆分配，彻底移除 4 回调 SmfVisitor 与 Control 枚举
class SmfView {
public:
    Header header{};

    [[nodiscard]] static SmfView parse(ByteSpan bytes); // O(1) 校验 MThd，无需扫描全部轨道
    [[nodiscard]] TrackRange     tracks() const noexcept; // 产出 TrackView 的范围（for (TrackView t : smf.tracks())）
};

// 仅在 SmfWriter::write_track 作用域内有效的不可拷贝写出句柄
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

// 内存无 seek 强校验写出器：校验数据字节 <= 127、tpq 1..32767、mspq <= 16777215、delta < 2^28
class SmfWriter {
public:
    SmfWriter(std::uint16_t format, Division division);
    SmfWriter(std::uint16_t format, std::uint16_t ticks_per_quarter);

    // 作用域写轨：退出自动写 EOT 并回填 MTrk 块长；lambda 抛异常时原子回滚本轨字节
    template<typename Fn>
        requires(std::invocable<Fn&, TrackWriter&>)
    void write_track(Fn&& fn, std::uint32_t eot_delta = 0);

    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path); // 循环处理 short write
};

} // namespace minimidi
```

## 2. 单块 Arena 支撑的无损 `MidiFile` 对象树（同单头文件 `<minimidi/minimidi.hpp>`）

不再复制第二套 `Message` / `MetaMessage` / `SysExMessage` 类型体系，彻底去掉第三方 `ankerl::svector` 与多余头文件（`<vector>` 本就由 `SmfWriter` 引入）：每条 `MidiTrack` 内部用 **24 字节平凡可拷贝、平凡可析构** 的记录数组（`uint64_t tick` + `variant<ChannelMessage, MetaRef, SysExRef>`）配合一块连续 `bytes_` 字节 Arena 存放变长 Meta/SysEx（零逐条 `malloc`、零析构循环），迭代与下标访问直接产出与 `TrackView` **完全同一个 `Event`**。

```cpp
namespace minimidi {

class MidiTrack {
public:
    std::uint32_t eot_delta = 0; // 保留轨末 End-of-Track (EOT) delta

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t event_count, std::size_t payload_bytes = 0);

    // 直接产出与 TrackView 同构的 minimidi::Event（Meta/SysEx span 借用轨内 bytes_ arena）
    [[nodiscard]] Event  operator[](std::size_t i) const noexcept;
    [[nodiscard]] Event  at(std::size_t i) const;
    [[nodiscard]] auto   begin() const noexcept; // 随机访问迭代器，按值产出 Event
    [[nodiscard]] auto   end() const noexcept;

    void push(std::uint64_t tick, ChannelMessage msg);
    void push(std::uint64_t tick, MetaView msg);
    void push(std::uint64_t tick, SysExView msg);
    void push(const Event& ev);
    void push_tempo(std::uint64_t tick, std::uint32_t mspq);
    void push_time_signature(std::uint64_t tick, const TimeSignatureData& ts);
    void push_key_signature(std::uint64_t tick, const KeySignatureData& ks);
    void push_text(std::uint64_t tick, MetaType type, std::string_view text);

    void sort();    // 仅对 24 B POD 记录按 tick 稳定排序（不触碰 bytes_ arena）
    void clear() noexcept;
    void compact(); // 按需收缩未使用的 bytes_ arena 空间

    [[nodiscard]] bool operator==(const MidiTrack& other) const noexcept;
};

struct MidiFile {
    Header                 header{};
    std::vector<MidiTrack> tracks;

    // 构建于 SmfView/TrackView 之上，保留轨序、时间分频、SysEx、未知 Meta 与 >127 数据字节
    [[nodiscard]] static MidiFile from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile read_file(const std::filesystem::path& path);

    void sort(); // 对全部轨道按 tick 稳定排序

    // 严格校验写出（走 SmfWriter，按 tick 以 O(1) 现算 delta，永不失步）
    [[nodiscard]] std::vector<std::uint8_t> to_bytes() const;
    void                                    write_file(const std::filesystem::path& path) const;

    // 无损字节回放（独立路径：按原样回写原始负载，包含 >127 字节，不削弱校验写出契约）
    [[nodiscard]] std::vector<std::uint8_t> to_bytes_raw() const;
    void                                    write_file_raw(const std::filesystem::path& path) const;
    bool                                    operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

## 3. 线层契约、三档保真度与仓库目录布局

| 维度 | 契约（仅覆盖 MIDI 1.0 SMF；未来 MIDI 2.0 Universal MIDI Packet (UMP) 单独建类型） |
|---|---|
| **输入与生命周期** | 单段只读 `ByteSpan`，流式读取成功路径零堆分配。`TrackView::for_each` 期间 `MetaView`/`SysExView` span 直指输入缓冲（`ChannelMessage` 为 4 B 按值传递）。`MidiTrack` 的 span 借用轨内 `bytes_` arena，直至轨道发生扩容或销毁。 |
| **文件头与时间** | 支持 Format 0 / 1 / 2 与 `Division`（`TpqDivision` / `SmpteDivision`），超出 6 字节的 Header 扩展跳过；`SmfView::parse()` O(1) 读头。单一时间真相源 `u64 tick`（delta 由 `ev.tick - prev_tick` 无损算出）；超过 4 字节的 Variable-Length Quantity (VLQ，变长整数) 报错。 |
| **轨拉取与错误** | `for (TrackView t : smf.tracks())` 惰性产出 `MTrk` 切片（支持 O(1) 跳轨与并行解析）；`t.for_each(fn)` 返回 `eot_delta`，`fn` 返回 `false` 立即早停，异常原样传播；结构错误抛 `ParseError(byte_offset, track_index, event_index)`。 |
| **SMF 边界细节** | End-of-Track (EOT，轨末标记) 的 delta 计入轨道长度并由 `for_each` 返回，EOT 后尾随字节及未知 chunk 按声明长度跳过；`0xF0`/`0xF7` 均带 VLQ 长度；兼容真实文件跨 Meta / SysEx 复用 Running Status。 |
| **三档保真度** | **消息语义**（`symusic::Score` 往返）· **原始负载**（流式 `Event` 原样字节）· **字节回放**（`MidiFile::to_bytes_raw()` / `write_file_raw()`，独立于严格校验的 `to_bytes()` / `write_file()`）。 |

<DetailBox title="minimidi 仓库目录结构与已修复的旧版缺陷">

```text
minimidi/
  include/minimidi/minimidi.hpp  # 零依赖纯 C++20 单头文件（Event、SmfView/TrackView、SmfWriter、24B Arena MidiFile）
  tests/ & bench/                # 畸形 VLQ / SMPTE / SysEx 测试语料与吞吐基准
  cmake/                         # minimidi::minimidi 安装导出与 ConfigVersion.cmake
  docs/ & AGENTS.md              # 线格式契约、统一 C++20 规范与代理路由
```

1. 互斥和类型彻底杜绝 `0xFF` Meta 掩码通道 15（仅 `ChannelMessage` 持有 `channel`）以及在 `NoteOn` 上误调 `pitch_bend()`。
2. `MetaView::type` 显式分离，修复 SMF 字节流里 VLQ 长度横亘在 `meta_type` 与 `data` 之间导致旧方案无法真正零拷贝的缺陷。
3. 消除缓冲区越界读、`reinterpret_cast` 强转未定义行为（Undefined Behavior, UB）、SMPTE 时间码 union UB 与公开头泄漏 `ankerl::svector`。
4. 保留轨末 EOT delta、修复 `0xF7` SysEx 续包、移除派生可变 `delta_tick` 并禁用 `std::ios_base::failure`。

</DetailBox>
