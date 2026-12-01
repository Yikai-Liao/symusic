---
title: minimidi
---

<TrackBanner
  track="独立仓 minimidi v0.10"
  version="0.7 单头文件 · 纯标准库"
  versionTone="green"
  title="minimidi"
  summary="独立纯 C++20 标准库 Standard MIDI File (SMF) 单头文件（<minimidi/minimidi.hpp>），作为 PRIVATE 依赖隐藏在 symusic 内部：对称 MidiFile/MidiFileReader/MidiFileWriter + MidiTrack/MidiTrackReader/MidiTrackWriter 命名，全库统一为一套 Event 模型（4 字节 ChannelMessage + 零拷贝 Meta/SysEx），以及 24 字节单块 Arena 支撑的实体化 MidiFile 文档与原始负载回放。"
/>

<MinimidiSvg />

<div class="rev-strip">
  <span><strong>快速直达：</strong><a href="/zh/headers.html#minimidi-hpp">单头文件 <code>minimidi/minimidi.hpp</code></a> · <a href="/zh/headers.html#layout-minimidi">仓库目录结构</a> · <a href="/zh/headers.html#cmake-options">CMake <code>MINIMIDI_*</code> 入参</a></span>
</div>

## 1. 统一事件模型、流式读取器与作用域写出器 (`include/minimidi/minimidi.hpp`)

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

// 定长通道消息载荷（1..2 B；原样保留畸形 >127 数据字节以支持原始负载回放）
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
    [[nodiscard]] static PitchBend from_value(std::int32_t value);  // 宽入参强校验编码（-8192..8191，防止检查前窄化）
    bool                           operator==(const PitchBend&) const = default;
};

using ChannelBody = std::variant<
    NoteOff, NoteOn, PolyPressure, ControlChange,
    ProgramChange, ChannelPressure, PitchBend>; // 3 B（2 B 载荷 + 1 B 标签）

// 流式 MidiTrackReader 与拥有型 MidiTrack 共享的 4 B 组合值类型：
// channel 只声明一次（不重复 7 遍），平凡可拷贝/可析构，零堆分配
struct ChannelMessage {
    std::uint8_t channel = 0; // 0..15
    ChannelBody  body    = NoteOff{};

    [[nodiscard]] bool is_note_off() const noexcept; // NoteOff 或 velocity == 0 的 NoteOn
    bool               operator==(const ChannelMessage&) const = default;
};

// 变长 Meta 与 System Exclusive (SysEx) 零拷贝载荷：
// type/kind 独立为显式字段，避开 SMF 字节流里 VLQ 长度横亘在 meta_type 与 data 之间的间隙
struct Meta {
    std::uint8_t type = 0;
    ByteSpan     data = {};

    [[nodiscard]] std::optional<std::uint32_t>     tempo_mspq() const noexcept;
    [[nodiscard]] std::optional<TimeSignatureData> time_signature() const noexcept;
    [[nodiscard]] std::optional<KeySignatureData>  key_signature() const noexcept;
    [[nodiscard]] std::string_view                 text() const noexcept;
};

struct SysEx {
    std::uint8_t kind = 0xF0; // 0xF0 或 0xF7
    ByteSpan     data = {};
};

using EventBody = std::variant<ChannelMessage, Meta, SysEx>;

// 全库唯一事件聚合体（单一时间真相源：单调递增 u64 tick）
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

// 轻量 MTrk 轨读取器：零堆分配，支持 O(1) 跳轨与多线程并行解析
class MidiTrackReader {
public:
    [[nodiscard]] std::size_t track_index() const noexcept;
    [[nodiscard]] ByteSpan    raw_bytes() const noexcept;

    // 按文件顺序流式回调 Event（游标驻留寄存器）；fn 返回 false 立即早停。
    // 读到 End-of-Track 时返回 eot_delta，提前停止或缺少 EOT 时返回 std::nullopt。
    template<typename Fn>
        requires(std::invocable<Fn&, const Event&> && std::convertible_to<std::invoke_result_t<Fn&, const Event&>, bool>)
    [[nodiscard]] std::optional<std::uint32_t> for_each(Fn&& fn) const;
};

// 拉取式 SMF 文件读取器：O(1) 读文件头，直接可范围遍历 MidiTrackReader（无需额外 TrackRange 包装）
class MidiFileReader {
public:
    class Iterator {
    public:
        [[nodiscard]] MidiTrackReader operator*() const noexcept;
        Iterator&                     operator++();
        bool                          operator==(std::default_sentinel_t) const noexcept;
    };

    [[nodiscard]] static MidiFileReader   from_bytes(ByteSpan bytes); // O(1) 校验 MThd，零堆分配
    [[nodiscard]] const Header&           header() const noexcept;
    [[nodiscard]] Iterator                begin() const;              // for (MidiTrackReader t : reader)
    [[nodiscard]] std::default_sentinel_t end() const noexcept;
};

// 仅在 MidiFileWriter::write_track 作用域内有效的不可拷贝写出句柄（宽 uint64_t delta 校验 < 2^28）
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

// 内存无 seek 强校验写出器：校验 format 0..2（Format 0 <= 1 轨）、ntrks <= 65535、
// 数据字节 <= 127、tpq 1..32767、mspq <= 16777215、delta 与 Meta/SysEx VLQ < 2^28、MTrk <= UINT32_MAX
class MidiFileWriter {
public:
    MidiFileWriter(std::uint32_t format, Division division);
    MidiFileWriter(std::uint32_t format, std::uint32_t ticks_per_quarter);

    // 作用域写轨：退出自动写 EOT 并回填 MTrk 块长；lambda 抛异常时原子回滚本轨字节
    template<typename Fn>
        requires(std::invocable<Fn&, MidiTrackWriter&>)
    void write_track(Fn&& fn, std::uint64_t eot_delta = 0);

    // 终结并消费 writer（之后再次调用 write_track / finish / write_file 抛 std::logic_error）
    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path); // 循环处理 short write
};

} // namespace minimidi
```

## 2. 单块 Arena 支撑的实体化 `MidiFile` 文档（同单头文件 `<minimidi/minimidi.hpp>`）

不再复制第二套 `Message` / `MetaMessage` / `SysExMessage` 类型体系，彻底去掉第三方 `ankerl::svector` 与多余头文件（`<vector>` 本就由 `MidiFileWriter` 引入）：每条 `MidiTrack` 内部用 **24 字节平凡可拷贝、平凡可析构** 的记录数组（`uint64_t tick` + `variant<ChannelMessage, MetaRef, SysExRef>`）配合一块连续 `bytes_` 字节 Arena 存放变长 Meta/SysEx（零逐条 `malloc`、零析构循环），迭代与下标直接返回与 `MidiTrackReader` **完全同一个 `Event`**（返回 `const Event` 使 `track[0] = ev` 和 `track[0].tick = 96` 在编译期报错；编辑请调用显式 `replace(i, ev)` 与 `erase(i)`）。

```cpp
namespace minimidi {

class MidiTrack {
public:
    std::uint32_t eot_delta = 0; // 保留轨末 End-of-Track (EOT) delta

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t event_count, std::size_t payload_bytes = 0);

    // 直接产出与 MidiTrackReader 同构的 minimidi::Event（Meta/SysEx span 借用轨内 bytes_ arena）。
    // 返回 const Event，在编译期禁止 track[0] = ev 与 track[0].tick = ... 这类误改临时对象操作。
    [[nodiscard]] const Event operator[](std::size_t i) const noexcept;
    [[nodiscard]] const Event at(std::size_t i) const;
    [[nodiscard]] auto        begin() const noexcept; // 前向迭代器，按值产出 const Event（O(1) 随机访问请用 operator[]）
    [[nodiscard]] auto        end() const noexcept;

    void push(std::uint64_t tick, ChannelMessage msg);
    void push(std::uint64_t tick, Meta msg);
    void push(std::uint64_t tick, SysEx msg);
    void push(const Event& ev); // 自引用安全：若 Meta/SysEx 指向自身 bytes_ 则先暂存再扩容
    void push_tempo(std::uint64_t tick, std::uint32_t mspq);
    void push_time_signature(std::uint64_t tick, const TimeSignatureData& ts);
    void push_key_signature(std::uint64_t tick, const KeySignatureData& ks);
    void push_text(std::uint64_t tick, MetaType type, std::string_view text);

    void replace(std::size_t i, const Event& ev); // 替换第 i 条事件（自引用安全，变长载荷追加至 bytes_ arena）
    void erase(std::size_t i);                    // 删除第 i 条记录（可用 compact() 回收残留 arena 字节）
    void sort();    // 仅对 24 B POD 记录按 tick 稳定排序（不触碰 bytes_ arena）
    void clear() noexcept;
    void compact(); // 按需收缩 replace() / erase() 留下的未使用 bytes_ arena 空间

    [[nodiscard]] bool operator==(const MidiTrack& other) const noexcept;
};

struct MidiFile {
    std::uint16_t          format   = 1;                // SMF Format 0, 1, or 2
    Division               division = TpqDivision{960}; // tracks.size() 为唯一轨数真相源（绝不失步）
    std::vector<MidiTrack> tracks;

    // 构建于 MidiFileReader/MidiTrackReader 之上，保留轨序、时间分频、SysEx、未知 Meta 与 >127 数据字节
    [[nodiscard]] static MidiFile from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile read_file(const std::filesystem::path& path);

    void sort(); // 对全部轨道按 tick 稳定排序

    // 严格校验写出（走 MidiFileWriter，无符号减法前先校验 tick 非递减，未排序抛 std::invalid_argument）
    [[nodiscard]] std::vector<std::uint8_t> to_bytes() const;
    void                                    write_file(const std::filesystem::path& path) const;

    // 独立原始负载回放（同样先校验 tick 非递减；保留精确 tick、消息顺序、含 >127 字节在内的原始负载与 EOT delta；
    // 状态字节允许确定性重编码，不承诺对 running status 原样逐字节一致）
    [[nodiscard]] std::vector<std::uint8_t> to_bytes_raw() const;
    void                                    write_file_raw(const std::filesystem::path& path) const;
    bool                                    operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

## 3. 线层契约、三档保真度与仓库目录布局

| 维度 | 契约（仅覆盖 MIDI 1.0 SMF；未来 MIDI 2.0 Universal MIDI Packet (UMP) 单独建类型） |
|---|---|
| **输入与生命周期** | 单段只读 `ByteSpan`，流式读取成功路径零堆分配。`MidiTrackReader::for_each` 期间 `Meta::data`/`SysEx::data` 直指输入缓冲（`ChannelMessage` 为 4 B 按值传递）。`MidiTrack` 返回 `const Event` 借用轨内 `bytes_` arena 直至轨道变更或销毁（编译期拦截 `track[0] = ev`；`push(track[0])` 与 `replace(i, track[j])` 先暂存自引用载荷，扩容绝不悬垂）。 |
| **文件头与时间** | 支持 Format 0 / 1 / 2 与 `Division`（`TpqDivision` / `SmpteDivision`），超出 6 字节的 Header 扩展跳过；`MidiFileReader::from_bytes()` O(1) 读头。单一时间真相源 `u64 tick`（delta 由 `ev.tick - prev_tick` 无损算出；`to_bytes()` / `to_bytes_raw()` 在无符号减法前校验非递减，未排序抛 `std::invalid_argument`）；超过 4 字节的 Variable-Length Quantity (VLQ，变长整数) 报错。 |
| **轨拉取与错误** | `for (MidiTrackReader t : reader)` 惰性产出 `MTrk` 切片（支持 O(1) 跳轨与并行解析）；`t.for_each(fn)` 约束 `std::invocable<Fn&, const Event&>` 且返回值可转为 `bool`（不用 `std::predicate`，有状态的访问器可在计数到达时停止），返回 `std::optional<std::uint32_t>`（读到 EOT 返回 `eot_delta`，早停或缺失 EOT 返回 `std::nullopt`），`fn` 返回 `false` 立即早停，异常原样传播；结构错误抛 `ParseError(byte_offset, track_index, event_index)`。 |
| **写出与宽度检查** | 宽入参（`int32_t` 弯音、`uint32_t` format/tpq、`uint64_t` delta/eot_delta）防止检查前截断；强制校验 Format 0 至多 1 轨、`ntrks <= 65535`（`uint16_t`）、数据字节 `<= 127`、`tpq 1..32767`、`mspq <= 16777215`、delta 与 Meta/SysEx VLQ `< 2^28` 及单轨 `MTrk <= UINT32_MAX`；`finish()` / `write_file()` 消费终结 writer（之后再写或重复调用抛 `std::logic_error`）。 |
| **SMF 边界细节** | End-of-Track (EOT，轨末标记) 的 delta 计入轨道长度并由 `for_each` 返回，EOT 后尾随字节及未知 chunk 按声明长度跳过；`0xF0`/`0xF7` 均带 VLQ 长度；兼容真实文件跨 Meta / SysEx 复用 Running Status。 |
| **三档保真度** | **消息语义**（`symusic::Score` 往返）· **原始负载**（流式 `Event` 原样字节）· **原始负载回放**（`MidiFile::to_bytes_raw()` / `write_file_raw()`，精确保留 tick、轨序与消息序、含 `>127` 字节在内的原始负载、未知 Meta/SysEx 与 EOT delta，允许按确定性规则重编码状态字节）。 |

<DetailBox title="minimidi 仓库目录结构与已修复的旧版缺陷">

```text
minimidi/
  include/minimidi/minimidi.hpp  # 零依赖纯 C++20 单头文件（Event、MidiFileReader/Writer、24B Arena MidiFile）
  bindings/python/               # 可选独立 Python 绑定（pip install minimidi，零依赖 symusic）
  tests/ & bench/                # 畸形 VLQ / SMPTE / SysEx 测试语料与流式 vs 实体化吞吐基准
  cmake/                         # minimidi::minimidi 安装导出与 ConfigVersion.cmake
  docs/ & AGENTS.md              # 线格式契约、统一 C++20 规范与代理路由
```

1. 对称的 2×3 命名（`MidiFile` / `MidiFileReader` / `MidiFileWriter` + `MidiTrack` / `MidiTrackReader` / `MidiTrackWriter`）消除了 `Smf*` 与 `Midi*` 割裂、`*View` 后缀以及多余的 `TrackRange` 包装类。
2. 互斥和类型彻底杜绝 `0xFF` Meta 掩码通道 15（仅 `ChannelMessage` 持有 `channel`）以及在 `NoteOn` 上误调 `pitch_bend()`。
3. `Meta::type` 显式分离，修复 SMF 字节流里 VLQ 长度横亘在 `meta_type` 与 `data` 之间导致旧方案无法真正零拷贝的缺陷；`MidiTrack` 返回 `const Event` 从编译期杜绝 `track[0] = ev` 误改临时对象。
4. 消除缓冲区越界读、`reinterpret_cast` 强转未定义行为（Undefined Behavior, UB）、SMPTE 时间码 union UB 与公开头泄漏 `ankerl::svector`；用 `std::optional<std::uint32_t>` 准确保留 EOT delta，修复 `0xF7` SysEx 续包，移除派生可变 `delta_tick` 并禁用 `std::ios_base::failure`。

</DetailBox>
