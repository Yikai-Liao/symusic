---
title: C++ Core
---

<TrackBanner
  track="symusic::symusic"
  version="0.7 · C++20"
  versionTone="green"
  title="C++ Core"
  summary="100% 纯 MIT 的纯静态、纯标准库 C++20 公开头文件（零 GPL/LGPL、零 dlopen/Threads），默认 std::vector 存储，严格区分原地修改与返回新值（Command-Query Separation, CQS），FluidSynth 与 ABC 经冻结 v1 c_score_abi.h 或 MIDI 字节独立分包。"
/>

<div class="rev-strip">
  <span><strong>头文件与规范直达：</strong><a href="/zh/headers.html#symusic-score">全部公开头文件（<code>include/symusic/*.h</code>）</a> · <a href="/zh/headers.html#layout-symusic">仓库目录变更（0.6 → 0.7）</a> · <a href="/zh/headers.html#cmake-options">CMake <code>SYMUSIC_*</code> 与 presets</a> · <a href="/zh/headers.html#meta-standards">统一元规范与 CLI/CI</a></span>
</div>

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
// 完整类声明留在纯标准库 include/symusic/；
// 类外成员实现留在仓内私有 src/score_impl.h（在静态库 symusic::symusic 中按时间单位显式实例化）
namespace symusic::detail {
template<TType T, StoragePolicy S>
class BasicScore { /* 完整类声明，成员见 Score · Track 页 */ };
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
include/symusic/            # 100% 纯 MIT 公开 C++20 声明头（纯标准库）+ 冻结 v1 C99 c_score_abi.h 与 c_score.h (0.7)
src/                        # 纯 MIT 静态核心编译单元 + 私有 *_impl.h + 私有 MIDI 解析单元（0 GPL / 0 LGPL / 0 dlopen）
bindings/
  python/                   # nanobind + pyvec v0.2 SharedStorage + 私有 zpp_bits SYMZ v2 pickle；PEP 562 懒加载 packages/*
  js/                       # 原生 TS 对象，Node.js、Bun 和浏览器共用 Wasm MIDI 编解码器（0.8+）
  c/                        # 纯 MIT C99 MIDI/WAV 引擎库（bindings/c/include/symusic_c.h，0.8+）
  go/                       # 原生 Go 结构体 + Go-C 桥接（cgo）经 bindings/c (0.8+)
packages/                   # 独立许可/独立演进的仓内分包（从主包 sdist/wheel/CMake 排除，不纳入核心 0.7 稳定承诺）
  symusic-fluidsynth/       # LGPL-2.1-or-later FluidSynth 2.6+ 后端（pip install "symusic[fluidsynth]"，走 c_score_abi.h）
  symusic-abc/              # GPL-2.0-or-later ABC 后端（pip install "symusic[abc]"，零 /tmp 管道子进程 + memfs 覆层 / JS WASI .wasm）
assets/soundfonts.json      # 声明式 SoundFont 音源清单（ID、URL、SHA-384 校验和、许可证，各后端共享）
conformance/ & testdata/    # 跨绑定共享语义契约（conformance/semantics.md）与 MIDI 测试夹具
bench/                      # 可复现微基准
docs/ & skills/             # 单一权威文档体系（docs/README.md）与随仓代理技能
CMakePresets.json & cmake/  # 标准构建预设（dev/debug/asan-ubsan/coverage/release/wasm）与 ConfigVersion.cmake
```

<div class="rev-strip">
  <span><strong>旧文件清理：</strong>移除 <code>MANIFEST.in</code>、冗余的 <code>setuptools</code>/<code>scikit-build</code> 构建依赖、<code>3rdparty/prestosynth</code>、<code>include/symusic/vendor/</code>、<code>include/argparse.h</code>、核心 <code>synth.h</code>、死文件 <code>unordered_dense.h</code> 与遗留脚本 <code>pre_commit.sh</code> / <code>build_docs_with_pagefind.sh</code>；FluidSynth 与 ABC 独立分包至 <code>packages/</code>。</span>
</div>

<DetailBox title="7 项统一 C++20 规范、CMake 卫生规则与 7 个已验证头文件缺陷">

| 维度 | 强制执行契约（`symusic` · `minimidi` · `pyvec` — [完整元规范与 CLI/CI](/zh/headers.html#meta-standards)） |
|---|---|
| **命名** | `PascalCase` 类型、`snake_case` 函数/成员、`class` 私有成员尾部单下划线（`tpq_`）、`kPascalCase` 常量；禁用 `get_` 前缀；统一 `is_empty()` / `is_silent()` / `is_sorted()`（`.empty()` 仅限标准序列容器）。 |
| **头文件** | `include/symusic/` 仅依赖 C++20 标准库（头用 `<iosfwd>`，`.cpp` 用 `<ostream>`）；重型 `*_impl.h` 与 `shift_time` 留在仓内私有 `src/`，`EventColumns<E>` 与 `events_from_columns` 保持纯头文件内联；头文件禁用 `using namespace`；严格按需包含。 |
| **所有权** | 默认 `ValueStorage`（`std::vector`）；非拥有视图用 `std::span` / `std::string_view`，路径显式用 `const std::filesystem::path&`，选项用聚合 `*Options` 结构体（禁用布尔链）。 |
| **异常体系** | 7 类受控异常（`invalid_argument`、`ParseError`、`overflow_error`、`out_of_range`、`filesystem_error`、`runtime_error` 及隐式 `bad_alloc`）；禁用 `range_error` / `length_error` / `ios_base::failure`。 |
| **安全纪律** | `[[nodiscard]]`、`const` 正确性、`noexcept`、`std::uninitialized_copy` + `std::launder`，零 union/`reinterpret_cast` 类型双关，宽整数入参收窄校验。 |
| **整数别名** | 独立库 `minimidi` 与 `pyvec` 使用标准 `std::uint*_t` / `std::int*_t`；`symusic` 内部保留 `u8..f64` 并移除 `using size_t` 污染。 |
| **工具链与 CI** | 三仓共享 `.clang-format` / `.clang-tidy`；`-std=c++20 -pedantic-errors -Wall -Wextra -Wpedantic`；`clice` + `ruff` + `mypy`/`pyright` + CMake 纯标准库头编译测试 + AddressSanitizer (ASan) + UndefinedBehaviorSanitizer (UBSan) + 4 项静态下游接入测试（`submodule`、`FetchContent`、干净前缀 `find_package`、宿主自带 `fmt`）。 |

- **C++20 与 CMake 卫生规则**：三仓统一保留 C++20（公开头保留 `std::span`）。纯 MIT 静态核心 `symusic`、`minimidi` 与 `pyvec` 统一要求 CMake `3.21+`（`PROJECT_IS_TOP_LEVEL`；仅可选包 `packages/symusic-fluidsynth/` 内置 FluidSynth 构建需要 `3.25+`），核心精简为 7 个 `SYMUSIC_{BUILD,INSTALL,PYTHON}_*` 选项并配套 `CMakePresets.json`（[完整 CMake 表](/zh/headers.html#cmake-options)），导出 `VERSION` 与 `ConfigVersion.cmake`，核心 `project()` 移除 `LANGUAGES C`，不再向 `INTERFACE` 泄漏链接时优化选项，并须先把重型 `*_impl.h` / MIDI / `{fmt}`（在单翻译单元 `src/repr.cpp` 内以 `FMT_HEADER_ONLY` 私有编译，确保静态 `libsymusic.a` 安装零外部 `fmt` 链接依赖，并由静态 `consumer_find_package` 调用 `score.to_string()` 实测）移入 `src/` 再标为 `PRIVATE`。
- **7 个已验证 `07/pr6-api` 头文件缺陷全部修复**：
  1. `Track::end()` / `ops::end()` 由 `std::numeric_limits<f32>::min()` 改为 `lowest()`（修复全负浮点时间戳）。
  2. 修正概念拼写 `HashDuration` → `HasDuration`。
  3. 删除 `repr.h` 全局 `fmt::formatter<std::shared_ptr<T>>` 特化（消除宿主 ODR 冲突）。
  4. `checked_event_field` 改用 `std::in_range` 替代 `f64` 范围比较。
  5. 文件读取接口接通 `MidiReadOptions`（修复旧 `read_score()` 丢失 `overflow` 选项）。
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
  summary="封装只读 tpq()（ticks per quarter，每四分音符 tick 数），移除 *_inplace / trim / parse<F> / dumps<F>，标量时间入参统一收宽 i64 / f64 并校验范围。"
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
// time_input_t<T>: Tick 为 i64，Quarter/Second 为 f64（收窄前校验范围）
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

    // 区分内存编解码（from_*/to_*）与文件读写（read_*/write_*），不做大一统 from_file/to_file
    // 核心内置 MIDI 挂在 Score 上（GPL ABC 与 Synth 后端分别独立打包于 packages/*）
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
    explicit BasicTrack(std::string name, i64 program = 0, bool is_drum = false);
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
auto score = Score<>::read_midi("piece.mid", {.overflow = ByteOverflow::Clamp});
auto tempo = Tempo<>::from_qpm(0, 120.0);
auto window = score.clip(0, 1920, {.tail = ClipMode::Cut});
const Tick::unit orig[] = {0, 960, 1920};
const Tick::unit target[] = {0, 1200, 1920};
auto resampled = window.adjust_time(orig, target).resample(480);
// 可选配套分包（packages/symusic-fluidsynth/，经冻结 v1 c_score_abi.h 拷贝快照传入）
symusic::fluidsynth::FluidSynth synth("gm.sf3", {
    .sample_rate = 44100,
    .interpolation = symusic::fluidsynth::Interpolation::Highest,
});
auto snap = to_c_score(resampled);
AudioBuffer audio = synth.render(*snap.get(), {.sample_frames = 44100 * 30});
write_wav("out.wav", audio); // 核心纯 MIT WAV 写出
```

</template>
</SideBySide>

```cpp
// 给 std::vector / std::span 提供的自由函数（取代旧 ops::clip / read_file / serialize）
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
  summary="构造参数收原生 i64 / f64（收窄前校验范围），删掉 Tempo 双参构造与宏注入方法。"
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
template<TType T>
struct TimeStamp {
    using ttype = T;
    using unit  = typename T::unit;
    bool operator==(const TimeStamp&) const = default;
}; // 空标签基类，确保数值事件保持 std::is_standard_layout 且 C++20 默认 == 合法编译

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
         i64 pitch, i64 velocity = 64); // 收窄前校验范围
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
    Tempo() = default; // 无双参构造
    [[nodiscard]] static Tempo from_qpm(time_input_t<T> time, f64 qpm);
    [[nodiscard]] static Tempo from_mspq(time_input_t<T> time, i64 mspq);
    [[nodiscard]] static i32 qpm_to_mspq(f64 qpm);
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq); // 内联 constexpr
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

// 封闭单位与事件概念：编译期拒绝自定义派生类（绝不拖到链接期报错）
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
    std::pair<u8, u8>  pitch_range     = {0, 128}; // 半开区间 [low, high)
    bool               encode_velocity = false;
};

template<TType T = Tick>
struct Pedal : TimeStamp<T> { // 仅由 Track::pedals() 返回，不存储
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
    ControlChange(time_input_t<T> time, i64 number, i64 value); // 均校验 0..127
    [[nodiscard]] std::string to_string() const;
    bool operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};
    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator); // numerator 1..255; denominator 为 1..128 的 2 的幂
    [[nodiscard]] std::string to_string() const;
    bool operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};
    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value); // 校验 -8192..8191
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
    [[nodiscard]] std::size_t size() const noexcept;
    template<std::size_t I> [[nodiscard]] auto& column() noexcept;
    template<std::size_t I> [[nodiscard]] const auto& column() const noexcept;
    void for_each(auto&& visit);
    void for_each(auto&& visit) const;
    [[nodiscard]] vec<E> to_events() const; // 全行校验后构造
};
template<ColumnEvent E, typename... T>
[[nodiscard]] vec<E> events_from_columns(std::span<const T>... columns);

// 0.7 C++20 RAII 桥接（位于 include/symusic/c_score.h，包装冻结 v1 纯 C99 include/symusic/c_score_abi.h）
class OwnedCScore { // 只移资源获取即初始化（Resource Acquisition Is Initialization, RAII）拥有者；跨线程与 PyCapsule 移交安全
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
    const SymusicCScore*               get() const && = delete; // 编译期拦截 to_c_score(s).get() 悬垂
    [[nodiscard]] SymusicCScore        release_ownership() && noexcept;
};
template<TType T>
[[nodiscard]] OwnedCScore to_c_score(const Score<T>&);                 // 线性拷贝快照（10 万音符 ~0.03 ms）
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore&);       // 借读：要求 ttype == T（不匹配抛 invalid_argument）；绝不调用 release()
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(OwnedCScore&&);              // 接管：要求 ttype == T（不匹配抛 invalid_argument）；RAII 恰好释放一次（抛异常亦同）

class TrackPianoroll { // (mode, pitch, time)；可拷贝、可移动值类型
public:
    TrackPianoroll(std::size_t mode_dim, std::size_t pitch_dim, std::size_t time_dim);
    TrackPianoroll(const TrackPianoroll&)            = default;
    TrackPianoroll& operator=(const TrackPianoroll&) = default;
    TrackPianoroll(TrackPianoroll&& other) noexcept;            // 移动后清零源维度
    TrackPianoroll& operator=(TrackPianoroll&& other) noexcept; // 自移动安全；清零源维度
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
    [[nodiscard]] vec<pianoroll_t> take() && noexcept; // O(1) 移出并清零维度
};

class ScorePianoroll { // (mode, track, pitch, time)；可拷贝、可移动值类型
public:
    ScorePianoroll(std::size_t mode_dim, std::size_t track_dim, std::size_t pitch_dim, std::size_t time_dim);
    ScorePianoroll(const ScorePianoroll&)            = default;
    ScorePianoroll& operator=(const ScorePianoroll&) = default;
    ScorePianoroll(ScorePianoroll&& other) noexcept;            // 移动后清零源维度
    ScorePianoroll& operator=(ScorePianoroll&& other) noexcept; // 自移动安全；清零源维度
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
  oldLabel="0.6 synth.h (硬链 prestosynth)"
  newLabel="0.7 audio.h (纯 MIT WAV 与 RenderOptions)"
  summary="核心保持 100% 纯 MIT，仅保留无依赖 WAV（默认 16-bit Pulse-Code Modulation, PCM）与共享 RenderOptions；FluidSynth 迁至独立分包 packages/symusic-fluidsynth/ 经冻结 v1 c_score_abi.h 拷贝快照渲染（0.6 prestosynth 移除）。"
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
// 纯 MIT 核心（include/symusic/audio.h）：零 dlopen、零 Threads、零 LGPL
struct RenderOptions {
    AudioChannels         channels      = AudioChannels::Stereo;
    std::optional<size_t> sample_frames = {}; // 精确帧长
    f64                   tail_seconds  = 1.0;
};

struct AudioBuffer {
    vec<f32> samples;          // 交错采样 (frames * channels)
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

// 具体合成后端独立打包与演进（不纳入核心 0.7 稳定承诺），经冻结 v1 c_score_abi.h 拷贝快照消费：
//   packages/symusic-fluidsynth/  (LGPL-2.1-or-later)
// 第三方独立渲染器可直接对接冻结 v1 c_score_abi.h。
```

</template>
</SideBySide>

<DetailBox title="仓内 packages/ 分包隔离、SoundFont 清单与稳定承诺边界">

- **100% 纯 MIT 静态核心**：核心 `symusic` 彻底移除 `dlopen`、`Threads`、FluidSynth、旧版 `prestosynth` 与 `abcmidi`，根 CMake 仅保留 7 个规范入参，默认 Python wheel 缩至 ~1–2 MB。
- **仓内独立分包 `packages/`（不纳入核心 0.7 稳定承诺）**：`packages/symusic-fluidsynth/`（LGPL-2.1-or-later，承接 PR #132 与 `fluidsynth.wasm` 接缝，`>=0.7,<0.8`）与 `packages/symusic-abc/`（GPL-2.0-or-later，Python 零 `/tmp` 管道短命子进程 / JS WASI `.wasm`，`>=0.7,<0.8`，固定双函数 Python 桥接协议）各自独立维护 `LICENSE` / `pyproject.toml` / `CMakeLists.txt`，通过冻结 `v1` `c_score_abi.h` 拷贝快照或 MIDI 字节与核心交换数据；0.6 `prestosynth` 在 0.7 中从 `symusic` 移除。
- **零 `/tmp`、不改不 fork 上游的 `packages/symusic-abc/`（子进程隔离 + 管道 IPC + `memfs` 覆层）**：原版 `3rdparty/abcmidi` 中 `abc2midi` 含 388 个、`midi2abc` 含 143 个可变静态/全局符号，散布 19 处硬 `exit()` 且依赖进程退出回收内存，同时与纯 MIT 核心存在 GPL-2.0-or-later 许可边界，因此每次转换仍使用**短命独立子进程**（保证干净 `.bss`/`.data`、防崩溃/死循环杀宿主、真多线程并行与 GPL 隔离）。为摆脱容器/沙箱与部分 Windows 环境下 `/tmp`/`%TEMP%` 不可靠的问题且不魔改上游，复用现有 `*_wrapper.c` + `abcmidi_compat.h` 编译期前置覆层（跨编译器等价于 `-include`/`/FI`），仅重映射 `abcmidi` 实际用到的 11 个 stdio 调用（`fopen`/`fclose`/`fseek`/`ftell`/`feof`/`getc`/`putc`/`fgets`/`fscanf`/`fprintf`/`printf`）以及 `main` 与 `exit` 至子进程内内存虚拟文件系统（`memfs`），父子进程经匿名 `stdin`/`stdout` 管道纯内存传输：`from_abc(text)` 与 `read_abc(stream)` 禁止一切宿主文件 include（仅 `read_abc(path)` 允许打包 `path.parent` 内的规范相对路径并拦截 `..`、绝对路径与 symlink 逃逸）；诊断严格走 `stderr`；二进制 `stdout` 携带显式 `output_closed` 帧头（仅在 `abcmidi` 正常 `fclose` 且核心 `minimidi` 校验出含 `EndOfTrack` 的完整 SMF 时才将 `exit(1)` 恢复为 `ABCConversionWarning`）；Windows 入口先以 `_setmode(..., _O_BINARY)` 切换二进制模式，并对文件数、总输入、输出、`stderr` 与超时设硬上限。
- **`assets/soundfonts.json`**：C++ Core 不引入 `libcurl` 与 HTTPS / Transport Layer Security (TLS，传输层安全协议)；一份声明式 JSON 清单（ID、URL、SHA-384 校验和、许可证）供所有 SoundFont 合成后端共享。

</DetailBox>

</template>
</TabGroup>
