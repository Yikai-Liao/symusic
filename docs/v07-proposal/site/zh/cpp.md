---
title: C++ Core
---

<TrackBanner
  track="symusic::symusic"
  version="0.7 · C++20"
  versionTone="green"
  title="C++ Core"
  summary="公开头文件只依赖 C++20 标准库，默认 std::vector 存储，严格区分原地修改与返回新值（Command-Query Separation, CQS），音频后端换为运行时加载的 FluidSynth 2.6+。"
/>

<TabGroup
  :tabs="[
    { id: 'headers', label: '头文件与 CMake' },
    { id: 'score',   label: 'Score · Track' },
    { id: 'events',  label: '事件与校验' },
    { id: 'media',   label: 'Columns · Pianoroll · Synth' }
  ]"
>

<template #headers>

<SideBySide
  oldLabel="0.6 include/symusic/*.h"
  newLabel="0.7 include/symusic/*.h"
  summary="去除公开头文件对第三方库的间接引用，避免宿主项目的 fmt/spdlog 发生 One Definition Rule (ODR，单一定义规则) 冲突，并移除 zpp_bits 与 MetaMacro.h。"
>
<template #old>

```cpp
// 0.6 间接引入下游编译单元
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
// 0.7 仅包含 C++20 标准库头
#include <cstdint>
#include <filesystem>
#include <iosfwd> // <ostream> 留在 .cpp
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
  oldLabel="0.6 双套平行结构体"
  newLabel="0.7 单实现 + using 公开别名"
  summary="内部仅维护一套模板 detail::BasicScore<T, S>（Python 实例化 SharedStorage，C++ 实例化 ValueStorage），公开头用 using 导出单参数 Score<T>，废除 ScoreNative 与 to_native()。"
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
// 内部单一实现（src/score_impl.h，按时间单位显式实例化）
namespace symusic::detail {
template<TType T, StoragePolicy S>
class BasicScore { /* 唯一类体定义，完整成员见 Score · Track 页 */ };
}

// 公开头（include/symusic/score.h，仅暴露单模板参数别名）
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

### `symusic` 仓库目录布局与旧文件清理

```text
include/symusic/            # 公开 C++20 声明头（纯标准库）+ 零依赖 C99 交换头 c_score_abi.h (0.7)
src/                        # 核心 C++20 编译单元 + 私有 *_impl.h + 私有 MIDI 解析单元 + 可选 symusic::abc
bindings/
  python/                   # nanobind + anchorvec SharedStorage + 私有 C++20 SYMZ v3 pickle 编解码器
  js/                       # 原生 TS 对象模型 + Node/Bun Node-API (N-API) 与 WebAssembly (WASM) 承接 MIDI/ABC/FluidSynth (0.8+)
  c/                        # C99 二进制接口（Application Binary Interface, ABI），供 Go/Rust/C 接入 (0.8+)
  go/                       # 原生 Go 结构体 + Go-C 桥接（cgo）经 bindings/c 承接 MIDI/ABC/FluidSynth (0.8+)
extras/
  abcmidi/                  # 共享 GNU General Public License v2 (GPLv2) 外部进程转换器构建配方
  fluidsynth/               # 共享 Lesser General Public License (LGPL) 运行时动态库构建配方
assets/soundfonts.json      # 声明式 SoundFont 音源清单（ID、URL、SHA-384 校验和、许可证）
conformance/ & testdata/    # 跨绑定共享语义契约与 MIDI/ABC 测试夹具
bench/ & tools/             # 可复现微基准与自动化验证脚本
docs/ & skills/             # 单一权威文档体系（docs/README.md）与随仓代理技能
CMakePresets.json & cmake/  # 标准构建预设与 ConfigVersion.cmake
```

<div class="rev-strip">
  <span><strong>旧文件清理：</strong>移除 <code>MANIFEST.in</code>、冗余的 <code>setuptools</code>/<code>scikit-build</code> 构建依赖、<code>include/symusic/vendor/</code>、死文件 <code>unordered_dense.h</code> 与遗留脚本 <code>pre_commit.sh</code> / <code>build_docs_with_pagefind.sh</code>。</span>
</div>

<DetailBox title="7 项统一 C++20 规范、CMake 卫生规则与 7 个已验证头文件缺陷">

| 维度 | 强制执行契约（`symusic` · `minimidi` · `anchorvec`） |
|---|---|
| **命名** | `PascalCase` 类型、`snake_case` 函数/成员、`kPascalCase` 常量；禁用 `get_` 前缀；统一 `is_empty()` / `is_silent()` / `is_sorted()`（`.empty()` 仅限标准序列容器）。 |
| **头文件** | `include/symusic/` 仅依赖 C++20 标准库（头用 `<iosfwd>`，`.cpp` 用 `<ostream>`）；`*_impl.h` 留在仓内私有 `src/`；头文件禁用 `using namespace`；严格按需包含。 |
| **所有权** | 默认 `ValueStorage`（`std::vector`）；非拥有视图用 `std::span` / `std::string_view`，路径显式用 `const std::filesystem::path&`，选项用聚合 `*Options` 结构体（禁用布尔链）。 |
| **异常体系** | 7 类受控异常（`invalid_argument`、`ParseError`、`overflow_error`、`out_of_range`、`filesystem_error`、`CancelledError`、`runtime_error`）；禁用 `range_error` / `length_error` / `ios_base::failure`。 |
| **安全纪律** | `[[nodiscard]]`、`const` 正确性、`noexcept`、`std::uninitialized_copy` + `std::launder`，零 union/`reinterpret_cast` 类型双关，宽整数入参收窄校验。 |
| **整数别名** | 独立库 `minimidi` 与 `anchorvec` 使用标准 `std::uint*_t` / `std::int*_t`；`symusic` 内部保留 `u8..f64` 并移除 `using size_t` 污染。 |
| **工具链与 CI** | 三仓共享 `.clang-format` / `.clang-tidy`；`-std=c++20 -pedantic-errors -Wall -Wextra -Wpedantic`；持续集成（Continuous Integration, CI）强制跑 AddressSanitizer (ASan) + UndefinedBehaviorSanitizer (UBSan) + 4 项下游接入测试（`submodule`、`FetchContent`、干净前缀 `find_package`、宿主自带 `fmt`）。 |

- **C++20 与 CMake 卫生规则**：三仓统一保留 C++20（公开头保留 `std::span`）。核心要求 CMake `3.21+`（`PROJECT_IS_TOP_LEVEL`；`SYMUSIC_BUILD_FLUIDSYNTH` 要求 `3.25+`），导出 `VERSION` 与 `ConfigVersion.cmake`，核心 `project()` 移除 `LANGUAGES C`，不再向 `INTERFACE` 泄漏链接时优化选项，并须先把 `*_impl.h` / MIDI / `{fmt}` 移入 `src/` 再标为 `PRIVATE`。
- **7 个已验证 `07/pr6-api` 头文件缺陷全部修复**：
  1. `Track::end()` / `ops::end()` 由 `std::numeric_limits<f32>::min()` 改为 `lowest()`（修复全负浮点时间戳）。
  2. 修正概念拼写 `HashDuration` → `HasDuration`。
  3. 删除 `repr.h` 全局 `fmt::formatter<std::shared_ptr<T>>` 特化（消除宿主 ODR 冲突）。
  4. `checked_event_field` 改用 `std::in_range` 替代 `f64` 范围比较。
  5. 文件读取接口接通 `MidiReadOptions`（修复旧 `read_score()` 丢失 `strict` 选项）。
  6. 移除 `ops.h` 泄漏的未使用 `#include "pdqsort.h"`。
  7. 修复 `minimidi` 对 `0xFF` Meta 事件调用 `Message::channel()` 掩码低 4 位（`0xF`）误把歌词归入通道 15 的缺陷。

</DetailBox>

</template>

<template #score>

<div class="rev-strip">
  <span><strong>单一类定义说明：</strong>仓库内只有一套模板类 <code>detail::BasicScore&lt;T, S&gt;</code> 与 <code>detail::BasicTrack&lt;T, S&gt;</code>；公开头文件仅通过 <code>using Score&lt;T = Tick&gt; = detail::BasicScore&lt;T, detail::ValueStorage&gt;</code> 导出（其中 <code>S::Vec&lt;E&gt;</code> 即 <code>std::vector&lt;E&gt;</code>），下方即为该唯一类体的完整成员。</span>
</div>

<div class="rev-strip">
  <span><strong>原地修改 (<code>void</code>)：</strong><code>sort</code>、<code>shift_time</code>、<code>shift_pitch</code>、<code>shift_velocity</code>（越界回滚不改原对象）</span>
  <span><strong>返回新值 (<code>const</code>)：</strong><code>clip</code>、<code>adjust_time</code>、<code>to&lt;To&gt;</code>、<code>resample</code>、<code>pianoroll</code></span>
  <span><strong>拷贝：</strong>直接用拷贝构造 <code>auto y = x;</code>（无 <code>copy()</code> 成员）</span>
</div>

<SideBySide
  oldLabel="0.6 score.h"
  newLabel="0.7 score.h (BasicScore<T, S> + using Score)"
  summary="封装只读 tpq()（ticks per quarter，每四分音符 tick 数），移除 *_inplace / trim / parse<F> / dumps<F>，Tick 标量时间方法禁用浮点重载。"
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
// 唯一模板类定义（公开头通过 using 固定 S = ValueStorage，即 std::vector）
// time_input_t<T>: Tick 为 i64（浮点重载 = delete），Quarter/Second 为 f64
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
    explicit BasicScore(i64 tpq); // >= 1; 浮点重载 = delete
    BasicScore(i64 tpq, TrackVec, Vec<TimeSignature<T>>,
               Vec<KeySignature<T>>, Vec<Tempo<T>>, Vec<TextEvent<T>>);

    // 区分内存编解码（from_*/to_*）与文件读写（read_*/write_*），不做大一统 from_file/to_file
    // 核心内置 MIDI 挂在 Score 上；可选模块 symusic::abc 提供对称的 from_abc/read_abc/to_abc/write_abc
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
    [[nodiscard]] vec<unit> beats(time_input_t<T> start = 0) const;     // Tick 浮点 = delete
    [[nodiscard]] vec<unit> downbeats(time_input_t<T> start = 0) const; // Tick 浮点 = delete
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool operator==(const BasicScore& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset); // Tick 浮点 = delete
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicScore clip(
        time_input_t<T> s, time_input_t<T> e, const ClipOptions& = {}) const; // Tick 浮点 = delete
    [[nodiscard]] BasicScore adjust_time(
        std::span<const unit> orig, std::span<const unit> tgt) const;
    template<TType To>
    [[nodiscard]] BasicScore<To, S> to(time_input_t<To> min_duration = 0) const; // To=Tick 浮点 = delete
    [[nodiscard]] BasicScore<Tick, S> resample(i64 tpq, i64 min_duration = 0) const; // 浮点 = delete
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
  summary="移除 Track::pedals 存储字段（改由 Control Change 64 (CC64) 延音踏板事件按需派生 pedals()），去掉 POINTER_METHODS 与 note_num()。"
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
    shared<pyvec<Pedal<T>>> pedals; // 与 CC64 易失步
    shared<pyvec<TextMeta<T>>> lyrics;
    POINTER_METHODS(Track)
    size_t note_num() const;
    bool empty() const;
};
```

</template>
<template #new>

```cpp
// 唯一模板结构体定义（公开头通过 using 固定 S = ValueStorage）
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
    [[nodiscard]] vec<Pedal<T>> pedals() const; // 从 CC64 派生
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool operator==(const BasicTrack& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset); // Tick 浮点 = delete
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicTrack clip(
        time_input_t<T> s, time_input_t<T> e, const ClipOptions& = {}) const; // Tick 浮点 = delete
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

<DetailBox title="端到端 C++20 使用对比与自由函数 (sort_events / convert_time)">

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
// 给 std::vector / std::span 提供的自由函数（取代旧 ops::clip / read_file / serialize）
template<TType T>     void sort_tracks(vec<Track<T>>& tracks, SortOrder = SortOrder::Ascending);
template<TimeEvent E> void sort_events(vec<E>& events, SortOrder = SortOrder::Ascending);
template<TimeEvent E> [[nodiscard]] bool is_sorted(std::span<const E>, SortOrder = SortOrder::Ascending);
template<TType To, TType From> [[nodiscard]] typename To::unit      convert_time(time_input_t<From>, const Score<From>&); // From=Tick 浮点 = delete
template<TType To, TType From> [[nodiscard]] vec<typename To::unit> convert_times(std::span<const typename From::unit>, const Score<From>&);
```

</DetailBox>

</template>

<template #events>

<NoteLayoutSvg />

| 事件 (`T = Tick`) | 字段与默认值 | 合法范围 | 排序键 | 0.7 关键变更 |
|---|---|---|---|---|
| `Note<T>` | `duration{0}`, `pitch{0}`, `velocity{64}` | `duration >= 0`; `pitch / velocity` `0..127` | `(time, duration, pitch, velocity)` | 默认力度 `64` (`0x40`)；`empty()` → `is_silent()`；删 `start()` |
| `Tempo<T>` | `mspq{500000}` (`i32`，microseconds per quarter，每四分音符微秒数) | `mspq >= 1`（写 MIDI `<= 16,777,215`） | `time` | 删双参构造，仅用 `from_qpm`（quarters per minute，每分钟四分音符数）/ `from_mspq` |
| `KeySignature<T>` | `fifths{0}` (`i8`), `minor{false}` | `fifths` `-7..7` | `time` | 取代 `key/tonality`；`tonic()` 修复五度圈反向与下溢 |
| `ControlChange<T>` | `number{0}`, `value{0}` (`u8`) | `0..127` | **`time`**（稳定） | 不再按 `(number, value)` 排，保留同 tick Control Change 64 (CC64) / Bank / Registered Parameter Number (RPN) 顺序 |
| `TimeSignature<T>` | `numerator{4}`, `denominator{4}` (`u8`) | `numerator 1..255`; `denominator` 为 `1..128` 的 2 的幂 | `time` | 构造即校验分母 |
| `PitchBend<T>` | `value{0}` (`i32`) | `-8192..8191` | `time` | 参数按 `i64` 校验后存入 `i32` |
| `TextEvent<T>` | `text{}` (`std::string` UTF-8) | 合法时间戳 | `time` | 由 `TextMeta` 改名；不进入 `EventColumns` / `to_numpy` |
| `Pedal<T>` | `duration{0}` *（仅派生返回）* | `duration >= 0` | `time` | 不再存储于 `Track`，由 `Track::pedals()` 从 CC64 派生 |

<SideBySide
  oldLabel="0.6 event.h"
  newLabel="0.7 event.h"
  summary="构造参数收 i64 / f64（Tick 禁用浮点），删掉 Tempo 双参构造与宏注入方法。"
>
<template #old>

```cpp
template<TType T>
struct Note : TimeStamp<T> {
    unit duration{0};
    i8 pitch{0}, velocity{0};
    // i8 参数：pitch=200 溢出成 -56
    Note(unit time, unit duration, i8 pitch, i8 velocity);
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
template<TType T> using time_input_t =
    std::conditional_t<std::same_as<T, Tick>, i64, f64>;

template<TType T = Tick>
struct Note : TimeStamp<T> {
    typename T::unit duration{0};
    i8 pitch{0}, velocity{64};
    Note() = default;
    Note(time_input_t<T> time, time_input_t<T> duration,
         i64 pitch, i64 velocity = 64); // Tick 浮点 = delete
    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] bool is_silent() const;
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);
    [[nodiscard]] std::string to_string() const;
    bool operator==(const Note&) const = default;
};

template<TType T = Tick>
struct Tempo : TimeStamp<T> {
    i32 mspq{500000}; // microseconds per quarter
    Tempo() = default; // 无双参构造
    [[nodiscard]] static Tempo from_qpm(time_input_t<T> time, f64 qpm);  // Tick 浮点 = delete
    [[nodiscard]] static Tempo from_mspq(time_input_t<T> time, i64 mspq); // Tick 浮点 = delete
    [[nodiscard]] static i32 qpm_to_mspq(f64 qpm);
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq);
    [[nodiscard]] f64 qpm() const;
    void set_qpm(f64 qpm);
    [[nodiscard]] std::string to_string() const;
    bool operator==(const Tempo&) const = default;
};

template<TType T = Tick>
struct KeySignature : TimeStamp<T> {
    i8 fifths{0};
    bool minor{false};
    KeySignature() = default;
    KeySignature(time_input_t<T> time, i64 fifths, bool minor = false); // Tick 浮点 = delete
    [[nodiscard]] u8 tonic() const; // 非负取模 0..11
    [[nodiscard]] std::string to_string() const;
    bool operator==(const KeySignature&) const = default;
};
```

</template>
</SideBySide>

### 其余事件、时间单位与选项结构体完整定义 (`include/symusic/`)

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
    std::pair<u8, u8>  pitch_range     = {0, 128}; // 半开区间 [low, high)
    bool               encode_velocity = false;
};

template<TType T = Tick>
struct Pedal : TimeStamp<T> { // 仅由 Track::pedals() 返回，不存储
    typename T::unit duration{0};
    Pedal() = default;
    Pedal(time_input_t<T> time, time_input_t<T> duration); // Tick 浮点 = delete
    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] std::string to_string() const;
    bool operator==(const Pedal&) const = default;
};

template<TType T = Tick>
struct ControlChange : TimeStamp<T> {
    u8 number{0}, value{0};
    ControlChange() = default;
    ControlChange(time_input_t<T> time, i64 number, i64 value); // 均校验 0..127；Tick 浮点 = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    u8 numerator{4}, denominator{4};
    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator); // numerator 1..255; denominator 为 1..128 的 2 的幂；Tick 浮点 = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    i32 value{0};
    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value); // 校验 -8192..8191；Tick 浮点 = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const PitchBend&) const = default;
};

template<TType T = Tick>
struct TextEvent : TimeStamp<T> {
    std::string text{}; // UTF-8
    TextEvent() = default;
    TextEvent(time_input_t<T> time, std::string text); // Tick 浮点 = delete
    [[nodiscard]] std::string to_string() const;
    bool operator==(const TextEvent&) const = default;
};

template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset); // Tick 下浮点重载 = delete

} // namespace symusic
```

</template>

<template #media>

<SideBySide
  oldLabel="0.6 soa.h (358 行宏) & pianoroll.h"
  newLabel="0.7 EventColumns<E> & vec<u8> Pianoroll"
  summary="单一模板 EventColumns<E> 取代 8 个 *Arr；Pianoroll 改为 vec<u8> + O(1) take()，消除手动 delete[]。"
>
<template #old>

```cpp
// 8 套宏展开 *Arr，无范围检查
template<TType T> struct NoteArr {
    vec<unit> time, duration;
    vec<i8> pitch, velocity;
    vec<Note<T>> to_vec() const;
    pyvec<Note<T>> to_pyvec() const;
};

class TrackPianoroll {
    std::unique_ptr<pianoroll_t[]> dataPtr;
public:
    pianoroll_t* release(); // 调用方须手动 delete[]
    pianoroll_t* operator()(size_t m, size_t p, size_t t);
    pianoroll_t get(size_t m, size_t p, size_t t); // 非 const
};
```

</template>
<template #new>

```cpp
// 数值事件列（不含 TextEvent；minor 列存 u8 避开 std::vector<bool>）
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
    [[nodiscard]] vec<E> to_events() const; // 全行校验后构造
};
template<ColumnEvent E, typename... Spans>
[[nodiscard]] vec<E> events_from_columns(Spans... columns);

// 0.7 零依赖结构体数组（Array of Structures, AoS）C99 跨扩展交换协议（include/symusic/c_score_abi.h）
class OwnedCScore { // 只移资源获取即初始化（Resource Acquisition Is Initialization, RAII）拥有者；跨线程与 PyCapsule 移交安全
public:
    OwnedCScore(OwnedCScore&&) noexcept;
    OwnedCScore& operator=(OwnedCScore&&) noexcept;
    ~OwnedCScore() noexcept;
    [[nodiscard]] const SymusicCScore* get() const noexcept;
    [[nodiscard]] SymusicCScore        release_ownership() && noexcept;
};
class CScoreView { // 不可拷贝/不可移动作用域视图（无 release_ownership，杜绝逃逸）
public:
    CScoreView(const CScoreView&) = delete;
    CScoreView(CScoreView&&)      = delete;
    ~CScoreView() noexcept;
    [[nodiscard]] const SymusicCScore* get() const noexcept;
};
template<TType T>
[[nodiscard]] OwnedCScore into_c_score(Score<T>&&);            // 零拷贝移交所有权
template<TType T>
[[nodiscard]] CScoreView borrow_c_score(const Score<T>&);      // 零拷贝作用域借用
template<TType T>
CScoreView borrow_c_score(const Score<T>&&) = delete;          // 编译期拦截临时对象
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore&);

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
    [[nodiscard]] vec<pianoroll_t> take() && noexcept; // O(1) 移出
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
  oldLabel="0.6 synth.h (prestosynth)"
  newLabel="0.7 synth.h (FluidSynth 2.6+ & WAV)"
  summary="动态加载 FluidSynth 2.6+，支持 Control Change 64 (CC64) / 弯音 / 256 独立通道；输出改为交错 (frames, channels)，内置无依赖 WAV 编码（默认 16-bit Pulse-Code Modulation, PCM）。"
>
<template #old>

```cpp
#include "prestosynth/synthesizer.h"

class Synthesizer {
    psynth::Synthesizer synthesizer;
public:
    Synthesizer(const std::filesystem::path& soundfont_path,
                u32 sample_rate, u8 quality);
    // 仅播音符，返回 (channels, samples)
    template<TType T>
    psynth::AudioData render(const Score<T>&, bool stereo);
};
```

</template>
<template #new>

```cpp
enum class SynthInterpolation : int {
    None = 0, Linear = 1, FourthOrder = 4,
    Mid = 5, High = 6, Highest = 7
};
struct SynthSettings {
    int                   sample_rate   = 44100;
    int                   polyphony     = 256;
    f64                   gain          = 0.2;
    SynthInterpolation    interpolation = SynthInterpolation::FourthOrder;
    bool                  reverb        = false;
    bool                  chorus        = false;
    int                   cpu_cores     = 1;
    std::filesystem::path library_path  = {}; // 空: 同目录 -> 系统库
};
struct RenderOptions {
    AudioChannels         channels      = AudioChannels::Stereo;
    std::optional<size_t> sample_frames = {}; // 精确帧长
    f64                   tail_seconds  = 1.0;
    std::stop_token       stop_token    = {}; // 取消抛 CancelledError
};
struct AudioBuffer {
    vec<f32> samples;
    size_t   channels    = 0;
    int      sample_rate = 0;

    [[nodiscard]] size_t  sample_frames() const;
    [[nodiscard]] vec<u8> to_wav(AudioEncoding = AudioEncoding::Pcm16) const;
};
class Synthesizer {
public:
    explicit Synthesizer(const std::filesystem::path& soundfont, const SynthSettings& = {});
    explicit Synthesizer(std::span<const u8> soundfont_bytes, const SynthSettings& = {});
    template<TType T>
    [[nodiscard]] AudioBuffer render(const Score<T>&, const RenderOptions& = {}) const;
};
[[nodiscard]] vec<u8> to_wav(std::span<const f32> samples, int sample_rate,
                             AudioChannels, AudioEncoding = AudioEncoding::Pcm16);
void write_wav(const std::filesystem::path&, const AudioBuffer&,
               AudioEncoding = AudioEncoding::Pcm16);
void write_wav(const std::filesystem::path&, std::span<const f32> samples,
               int sample_rate, AudioChannels, AudioEncoding = AudioEncoding::Pcm16);
```

</template>
</SideBySide>

### 可选 `symusic::abc` C++20 适配器 (`include/symusic/abc.h`)

```cpp
namespace symusic::abc {

struct ToolResult {
    int         exit_code = 0;
    std::string stdout_text;
    std::string stderr_text;
};
using ProcessRunner = std::function<ToolResult(
    std::span<const std::string_view> argv, const std::filesystem::path& workdir
)>;
using WarningSink = std::function<void(std::string_view message)>;

struct AbcReadOptions {
    bool                  strict     = true;
    std::optional<int>    tune       = {}; // 可选 X: 曲目编号
    WarningSink           on_warning = {};
    ProcessRunner         runner     = {};
    std::filesystem::path tool_path  = {};
};

struct AbcWriteOptions {
    WarningSink           on_warning = {};
    ProcessRunner         runner     = {};
    std::filesystem::path tool_path  = {};
};

template<TType T = Tick> [[nodiscard]] Score<T>    from_abc(std::string_view text, const AbcReadOptions& = {});
template<TType T = Tick> [[nodiscard]] Score<T>    read_abc(const std::filesystem::path&, const AbcReadOptions& = {});
template<TType T>        [[nodiscard]] std::string to_abc(const Score<T>&, const AbcWriteOptions& = {});
template<TType T>        void                      write_abc(const std::filesystem::path&, const Score<T>&, const AbcWriteOptions& = {});

} // namespace symusic::abc
```

<DetailBox title="动态加载顺序、WebAssembly 后端与 SoundFont 清单">

- **FluidSynth 查找顺序**：显式绝对路径 `SynthSettings::library_path` → 模块同目录打包库（`dladdr` / `GetModuleHandleExW`，不查当前工作目录 Current Working Directory, CWD）→ 系统库。`Synthesizer::Backend` 将 C 函数表与 `dlopen` 分离，浏览器端可从独立 Lesser General Public License (LGPL) `fluidsynth.wasm` 注入导出表。
- **可选 `symusic::abc`**：将原 `_abc.py` 的 328 行文件暂存、曲目隔离、End-of-Track (EOT，轨末标记) 检查与诊断收拢为一个可选 MIT C++ 目标，进程外调用 GNU General Public License v2 (GPLv2) `abc2midi` / `midi2abc`（支持注入自定义 `ProcessRunner`）。
- **`assets/soundfonts.json`**：C++ Core 不引入 `libcurl` 与 HTTPS / Transport Layer Security (TLS，传输层安全协议) 依赖；一份声明式 JSON 清单（ID、URL、SHA-384 校验和、许可证）供各语言标准库下载并校验。打包发布含 FluidSynth / `abcmidi` 的二进制包时仍需附带对应 LGPL / GPLv2 声明。

</DetailBox>

</template>
</TabGroup>
