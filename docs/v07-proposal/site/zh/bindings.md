---
title: 语言绑定
---

<TrackBanner
  track="Bindings"
  version="Python & 扩展 ABI 0.7 · 多端 0.8+"
  versionTone="blue"
  title="语言绑定"
  summary="Python 0.7 独用 pyvec v0.2 在 C++ 核心上保持元素引用稳定，同步提供跨语言零依赖 C99 交换协议（c_score_abi.h + Score.from_c_score），并通过 PEP 562 顶层懒导入对接仓内独立分包 packages/*（FluidSynth、PrestoSynth、ABC）；0.8+ 的 JavaScript / TypeScript (JS/TS) 与 Go 均在宿主侧原生持有 Score / Track 与事件，仅将 MIDI 读写经 Node-API (N-API)、WebAssembly (WASM) 或纯 MIT C99 Application Binary Interface (ABI) / cgo 交给 C++。"
/>

<div class="rev-strip">
  <span><strong>头文件直达：</strong><a href="/zh/headers.html#symusic-c-abi">0.7 <code>include/symusic/c_score_abi.h</code></a> · <a href="/zh/headers.html#symusic-c-engine">0.8+ <code>bindings/c/include/symusic_c.h</code></a> · <a href="/zh/headers.html#pyvec-hpp"><code>pyvec.hpp</code></a> · <a href="/zh/headers.html#meta-standards">统一工程元规范</a></span>
</div>

<TabGroup
  :tabs="[
    { id: 'py-diff', label: 'Python 0.6 ↔ 0.7 代码对比' },
    { id: 'py-ref',  label: 'Python 类型 · 引用 · 拷贝' },
    { id: 'ext-abi', label: '0.7 扩展交换协议' },
    { id: 'multi',   label: '0.8+ 多语言绑定' }
  ]"
>

<template #py-diff>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="拆分内存编解码（from_midi / to_midi）与按格式文件读写（read_midi / write_midi，不再设大一统 from_file / to_file）；默认 strict=True；resample()（参数为每四分音符 tick 数 tpq）单步量化。"
>
<template #old>

```python
from symusic import Score, TimeUnit

score = Score("piece.mid")
dirty = Score.from_file("raw.mid", fmt="midi", sanitize_data=True)
sec = Score.from_other(score, TimeUnit.second)
resampled = sec.resample(tpq=480, min_dur=1)

if not resampled.empty():
    beats = resampled.get_beats(start_time=0)
    print(resampled.tpq, resampled.note_num())
    resampled.dump_midi("out.mid")
```

</template>
<template #new>

```python
from symusic import Score, Second

score = Score.read_midi("piece.mid")
dirty = Score.read_midi("raw.mid", strict=False)
sec: Score[Second] = score.to(Second)
resampled = sec.resample(480, min_duration=1)

if not resampled.is_empty():
    beats = resampled.beats(start=0)
    print(resampled.tpq, resampled.note_count())
    resampled.write_midi("out.mid")
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="直接传普通 list 构造；Note 默认 velocity=64；KeySignature 改为 fifths + minor；Tempo 支持 quarters per minute (qpm) 或 microseconds per quarter (mspq)。"
>
<template #old>

```python
from symusic import Score, Track, Note, Tempo, KeySignature, TextMeta
from symusic.core import NoteTickList

score = Score.from_tpq(960)
score.tempos.append(Tempo(0, mspq=500_000))
score.key_signatures.append(KeySignature(0, 0, 0))
score.markers.append(TextMeta(0, "Intro"))

notes = NoteTickList([Note(0, 480, 60, 64), Note(480, 480, 64, 80)])
track = Track.empty("tick")
track.notes = notes
score.tracks.append(track)
```

</template>
<template #new>

```python
from symusic import KeySignature, Note, Score, Second, Tempo, TextEvent, Tick, Track

score: Score[Tick] = Score(
    tpq=960,
    tempos=[Tempo(0, 120.0)],
    key_signatures=[KeySignature(0, 0, minor=False)],
    markers=[TextEvent(0, "Intro")],
    tracks=[Track("Piano", notes=[Note(0, 480, 60), Note(480, 480, 64, 80)])],
)
intro = Note(0.0, 0.5, 60, ttype=Second)
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="移除 inplace=；sort / shift_* 原地返回 None；clip 吸收 trim。"
>
<template #old>

```python
transposed = score.shift_pitch(2, inplace=False)
score.sort(inplace=True)
w1 = track.clip(0, 1920, clip_end=True)
w2 = track.trim(960, 2880, start_mode="truncate", end_mode="truncate")
w2.shift_time(-960, inplace=True)
track.notes.filter(lambda n: n.velocity >= 40, inplace=True)
```

</template>
<template #new>

```python
transposed = score.copy()
transposed.shift_pitch(2)  # 原地修改，返回 None
score.sort()  # 稳定排序，返回 None
w1 = track.clip(0, 1920, tail="drop")
w2 = track.clip(960, 2880, head="cut", tail="cut")
w2.shift_time(-960)
track.notes = track.notes.filtered(lambda n: n.velocity >= 40)
```

</template>
</SideBySide>

<SideBySide
  oldLabel="0.6"
  newLabel="0.7"
  summary="统一 EventList.from_numpy；单函数 download_soundfont()；render() 输出 (frames, channels)。"
>
<template #old>

```python
import symusic
from symusic import BuiltInSF3, Note, Synthesizer

arr = track.notes.numpy()
rebuilt = Note.from_numpy(arr["time"], arr["duration"], arr["pitch"], arr["velocity"])
sf_path = BuiltInSF3.MuseScoreGeneral().path(download=True)
synth = Synthesizer(sf_path=sf_path, sample_rate=48000, quality=4)
audio = synth.render(score, True)  # (2, frames)
symusic.dump_wav("out.wav", audio, 48000)
```

</template>
<template #new>

```python
from symusic import EventList, FluidSynth, Note, Tick, download_soundfont, write_wav

# 按需安装：pip install "symusic[fluidsynth]"（LGPL；或 "symusic[prestosynth]" 装 MIT 版 PrestoSynth）
cols = track.notes.to_numpy()
rebuilt = EventList.from_numpy(Note, **cols, ttype=Tick)
synth = FluidSynth(download_soundfont(), sample_rate=48000, interpolation="highest")
audio = synth.render(score)  # (frames, 2)，经 __symusic_c_score__() 零拷贝
soundtrack = synth.render(score, sample_frames=30 * 48000)
write_wav("out.wav", audio, 48000)  # 纯 MIT 内置 WAV；FLAC/MP3 直接交 soundfile
```

</template>
</SideBySide>

</template>

<template #py-ref>

| 项目 | 0.6 | 0.7 |
|---|---|---|
| 导入路径 | `symusic.core` / `factory` / `types` / `soundfont` | 统一从顶层 `symusic` 导入（`_core` / `_soundfont` 私有） |
| `ttype` | 字符串 `"tick"`、`TimeUnit.tick` | 类型标记 `Tick` / `Quarter` / `Second`（`Score[Second]()` 抛 `TypeError`） |
| 列表容器 | 24 个具体类（`NoteTickList` 等） | 泛型 `EventList[Note[Tick]]` + `TrackList[Tick]`（不与普通 `list` 相等） |
| 对象模型 | 可继承、无弱引用 | 全部 `@final`（无 `__dict__`）；`Score` / `Track` 支持 `weakref`；`Tempo.__match_args__ == ("time", "qpm")`；`isinstance(x, Score[Tick])` 抛 `TypeError`（改用 `isinstance(x, Score) and x.ttype is Tick`） |
| 格式读写与流 | `Score(path)`、`from_file()`、`dump_*()`、`dumps_*()` | 内存编解码 `from_midi`/`to_midi` 与文件/流读写 `read_midi`/`write_midi` 分离（流无需 `format=`、由调用方关闭、循环处理 short write）。`from_abc`/`read_abc`/`to_abc`/`write_abc` 保留为薄委托，懒加载独立打包的 GPL-2.0-or-later `symusic-abc`（`pip install "symusic[abc]"`），主包 wheel 100% 不含 GPL |
| 延音踏板 | 存储 `track.pedals` 列表 | 单一真相在 `track.controls` 中的 Control Change 64 (`CC64`)；`track.pedals() -> tuple[Pedal, ...]` 按需派生闭合区间（重复踩下合并、未闭合丢弃；`clip` 按时间戳筛选控制器） |
| 第三方 C99 交换协议 | 无（此前须强绑 C++ ABI） | **0.7 实现** Arrow/DLPack 风格 `PyCapsule("symusic_c_score")`：`score.__symusic_c_score__(*, max_version=None)` + `Score.from_c_score(obj)`（兼容协议对象或裸 Capsule）+ `symusic.get_include()`（零依赖 `c_score_abi.h`） |

<RefCopySvg />

<DetailBox title="NumPy 列 dtype、异常映射与 Global Interpreter Lock (GIL) / 回调重入规则">

| 字段 | NumPy `dtype` | 说明 |
|---|---|---|
| `time`、`duration` | `int32`（`Tick`）/ `float32`（`Quarter`/`Second`） | 独立拷贝快照 |
| `pitch`、`velocity`、`fifths` | 有符号 `int8` | 保证 `0..127` 做 `np.diff` 音程不溢出 |
| `number`、`value`（CC）、`numerator`、`denominator` | `uint8` | `TextEvent` 调 `to_numpy()` 抛 `TypeError` |
| `value`（弯音）、`mspq`（每四分音符微秒数） | `int32` | `KeySignature.minor` 导出为 `bool` |

| 失败场景 | Python 异常 |
|---|---|
| 类型错 / `Tick` 传浮点或布尔 / 列表 `ttype` 不匹配 | `TypeError` |
| 字段越界 / NaN / Inf / 回调内修改容器结构 | `ValueError` |
| 畸形 MIDI / ABC 或 `strict=True` 遇 `>127` 数据字节 | `symusic.ParseError`（`ValueError` 子类） |
| 时间或 WAV 算术溢出 / 列表下标越界 | `OverflowError` / `IndexError` |
| 文件 I/O / 协作取消 / 外部工具失败或缺少 FluidSynth | `OSError`（按 `errno`）/ `symusic.CancelledError` / `RuntimeError` |

- **并发与 Global Interpreter Lock (GIL，全局解释器锁)**：面向标准 GIL CPython；`render()` 在 GIL 下快照事件后释放 GIL 合成；`sort(key=...)` / `filtered(fn)` 回调内修改原容器结构抛 `ValueError` 且保持原顺序。

</DetailBox>

</template>

<template #ext-abi>

### 两套 C99 头文件的关系（一句话区分）

| 头文件 | 版本 | 需要链接库？ | 定位与职责 |
|---|---|---|---|
| `include/symusic/c_score_abi.h` | **0.7** | **不需要**（复制单头或 `symusic.get_include()`） | **零拷贝打包字节视图结构体数组（Array of Structures, AoS）数据格式层（名词）**：只定义与 C++/Go/Rust/GPU 字节级对齐的 `SymusicCScore`（`SymusicCNote` 12 B、其余数值事件 8 B，数值数组统一为 `const void*` 字节视图 + `symusic_c_*_at()` `memcpy` 访问器消除严格别名 UB，仅变长文本用 Arrow 偏移）与无状态领域公式；第三方扩展零耦合传 `Score`，不做 AoS ↔ 数组结构体（Structure of Arrays, SoA）转置 |
| `bindings/c/include/symusic_c.h` | **0.8+** | **需要**（链接 `libsymusic_c`） | **纯 MIT 引擎函数层（动词）**：`#include <symusic/c_score_abi.h>`，直接收发 `SymusicCScore` 调用 MIDI 编解码与无依赖 WAV 编码（零不透明句柄，供 Go `cgo` / Rust / C）；可选合成器包（`packages/symusic-fluidsynth/`）自带独立 C99 头文件直接接收 `const SymusicCScore*` |

<div style="display:flex;flex-wrap:wrap;gap:10px;align-items:center;padding:12px 16px;margin:14px 0 18px;border:1px solid var(--vp-c-divider);border-radius:10px;background:var(--vp-c-bg-soft);">
  <span style="font-size:13px;font-weight:600;color:var(--vp-c-text-1);">直达完整 C99 头文件：</span>
  <a href="/zh/headers.html#symusic-c-abi" style="font-size:13px;font-weight:600;"><code>include/symusic/c_score_abi.h</code>（0.7）→</a>
  <a href="/zh/headers.html#symusic-c-engine" style="font-size:13px;font-weight:600;"><code>bindings/c/include/symusic_c.h</code>（0.8+）→</a>
</div>

### 为什么选 AoS 而不是 SoA？（真·零拷贝）

| 路径 | AoS（0.7 方案） | 若用 SoA |
|---|---|---|
| **C++ `std::vector` / Go `[]Note` 导出** | 直接传底层数组指针（**0 拷贝、0 转置**） | 拆成 4 条数组反复分配与转置 |
| **Python `pyvec` (`Flat` 态) → GPU** | 引用计数写时复制（Copy-on-Write, CoW）钉住 `Flat` 缓冲，**0 拷贝**一次 `cudaMemcpy` 上卡；仅 `Paged`/`Mixed` 态线性拷贝一次 | 必须先在 CPU 转置 4 条数组再 4 次直接内存访问（Direct Memory Access, DMA）传输 |
| **Rust / MusicXML → `Score.from_c_score`** | 单块 12 B 连续内存顺序扫描校验并导入，**无转置**（跨 wheel 安全线性拷贝，约 `0.03 ms / 10 万音符`） | 拆 4 份再拼回 12 B 结构体 |
| **变长文本 (`lyrics` / `markers`) 与 NumPy** | 仅变长 UTF-8 用 Arrow 偏移避免 N 次堆分配；NumPy 分析继续走 `to_numpy()` | 全部事件都被迫按列拆分 |

### 六端数据载体与算法复用

| 宿主 / 扩展语言 | `SymusicCScore` 载体 | 配套函数与算法复用 |
|---|---|---|
| **C++**（0.7） | `into_c_score(Score&&)`（拥有型 `OwnedCScore`）/ `borrow_c_score(const Score&)`（作用域视图 `CScoreView`，右值 `= delete`）/ `score_from_c_score`（借用 + 消费双重载） | `find_package(symusic)` 直接调用全部纯 MIT C++20 核心 API |
| **Python**（0.7） | `score.__symusic_c_score__(*, max_version=None)` → `PyCapsule("symusic_c_score")` → `"used_symusic_c_score"`（`Flat` 态 `PyVec::FlatPin` CoW 零拷贝导出 / `Score.from_c_score(obj)` 鸭子类型 + 原始 capsule 双兼容） | `import symusic` 直接复用 `to()`/`clip()`/`pedals()`/`pianoroll()`，配套 `packages/{symusic-fluidsynth,prestosynth}` 零拷贝消费 |
| **Go**（0.8+） | `cgo` 经 `runtime.Pinner` 钉住 `[]Note` 切片后零拷贝同步传给 `libsymusic_c` | 原生 Go `Score` 方法 + 重型 MIDI/WAV 编解码调 `libsymusic_c` |
| **Node / Bun**（0.8+） | `napi_external` 包装 `SymusicCScore*`（`fromCScore` / `exportCScore`） | 原生 TS `Score` 方法（可选 WASI `.wasm` 版 `packages/symusic-abc/` 零额外运行时） |
| **Rust**（0.7 / 0.8+） | 零依赖 `#[repr(C)]` 镜像 crate `symusic-abi`（同 12 B / 8 B 布局） | 一套 crate 同时喂给 Python/Go/Node/C++；独立使用时可链 `libsymusic_c`（0.8+） |
| **浏览器 JS / WASM**（0.8+） | 同构 `TypedArray` 列式对象（`toColumns()` / `Score.fromColumns()`） | 原生 TS `Score`/`Track`/`Event` 类，无需原始 C 指针 |

### 防悬垂与生命周期安全契约

| 边界 | 结构性防悬垂机制 |
|---|---|
| **Arrow / DLPack 风格可值移动 `SymusicCScore` 与安全接管边界** | `release(self)` **只释放 `private_data` 内部缓冲**（绝不 `free(self)`）并把 `release` / `private_data` 置 `NULL`，不依赖 `&self`。Python `PyCapsule` 交接时，消费端须**先校验 capsule 名称（`"symusic_c_score"`）与头部固定前缀（`struct_size >= sizeof(SymusicCScore)` 与 `abi_version == 1`），通过后再移交所有权**（`local = *ptr; ptr->release = NULL;` + 改名 `"used_symusic_c_score"`）：前缀或版本不兼容时保留未消费 capsule 由生产端析构器清理，接管之后若事件数据校验失败则由消费端 RAII 恰好释放一次（capsule 析构器只释放外层壳）；重复消费抛 `ValueError`。 |
| **C++ 编译期防逃逸与借用不可变** | `into_c_score(Score&&)` 返回只移资源获取即初始化（Resource Acquisition Is Initialization, RAII）对象 `OwnedCScore`（完全自包含，可 `.release_ownership()` 移交 C / `PyCapsule`）；`borrow_c_score(const Score& s)` 返回不可拷贝/不可移动的 `CScoreView`，**`= delete` 右值临时对象且不提供 `release_ownership()`**，编译期杜绝借用指针逃逸；前置条件：`CScoreView` 存续期间 `s` 须存活且**不得修改或触发重分配**（如 `reserve`）。 |
| **Python `PyVec::FlatPin`（ARM64 并发安全）** | `Flat` 缓冲内置原子 `export_pins`：`try_share_flat()` 零分配 `relaxed` 加 1 钉住 `Flat` 数值数组（`Paged`/`Mixed` 态数组线性拷贝入 `private_data`），`release()` 执行 `memory_order_release` 减 1 并丢弃 `shared_ptr`（**不含任何 `PyObject*`，释放无需 GIL**）；所有非 `const` 容器写入与 `share()`/`share_begin()` 升级前均检查 `export_pins.load(memory_order_acquire) != 0` 并先 CoW 分离，确保导出快照 100% 不可变（**C++ 前置条件**：直接调用 `try_share_flat()` 时不得存在活跃的可写 `T&` 元素借用）。`Track::name`、`lyrics`、`markers` 与 `tracks` 描述符数组统一拷入 `private_data`，不借用可变 `std::string`。 |
| **Go `cgo`（通过 `cgocheck=2`）** | `libsymusic_c` 严格同步借用 `const SymusicCScore*`，返回后绝不留指针；Go 端用 `runtime.Pinner`（`defer Unpin()`）钉住各切片底层数组并将 `SymusicCTrack[]` 描述符放在 C 内存（`defer C.free`），零拷贝且不触发嵌套指针 panic。 |
| **防御校验、单位精确匹配与 `release()` 归属规则** | 校验 `struct_size`、`abi_version == 1`、`flags == 0`、`tpq >= 1`、`ttype <= 2`、`count > 0` 非空指针、单调 `utf8_offsets` 及全部字段域，经 `symusic_c_*_at()` 线性拷入自有 `std::vector` / `Flat` `PyVec`（避免跨分配器 `delete` 未定义行为）。**单位匹配**：C++ `score_from_c_score<T>` 要求 `c.ttype == T`（不匹配抛 `std::invalid_argument`，需换算时先按原单位导入再调 `to<T>()`）。**`release()` 归属**：借读 `score_from_c_score(const SymusicCScore&)` **无论成功失败都绝不调用 `release()`**（由原拥有者释放）；接管 `score_from_c_score(OwnedCScore&&)` 与 Python `Score.from_c_score(obj)`（通过前缀与版本识别接管后）由 RAII **恰好释放一次**（后续校验抛错亦同）。 |

### 第三方扩展与配套合成包互通示例（0.7）

```python
import symusic
from symusic import FluidSynth  # pip install "symusic[fluidsynth]"（PEP 562 延迟导入）
import symusic_musicxml

# 1. 第三方解析器实现 __symusic_c_score__()；Score.from_c_score 同时支持鸭子类型与原始 PyCapsule
score = symusic.Score.from_c_score(symusic_musicxml.read_musicxml("bach.mxl"))
sec = score.to(symusic.Second)  # 直接复用宿主纯 MIT C++ 速度表转换

# 2. 独立 LGPL FluidSynth 包通过 __symusic_c_score__() + PyVec::FlatPin 零拷贝消费
synth = FluidSynth(soundfont="gm.sf3", sample_rate=48000, cpu_cores=4)
audio = synth.render(sec)
```

> 完整无折叠的 `include/symusic/c_score_abi.h` 与 C++ RAII 包装声明见 [头文件与规范：c_score_abi.h](/zh/headers.html#symusic-c-abi)。

</template>

<template #multi>

### 四端对象模型与 C++ 边界对比

| 维度 | C++20 (`0.7`) | Python (`0.7`) | JS / TS · WASM (`0.8+`) | Go `cgo` · C99 ABI (`0.8+`) |
|---|---|---|---|---|
| **选型原因** | 100% 纯 MIT 权威值语义核心 | 循环慢 + 确定性引用计数 → `pyvec v0.2` | `Array.push` 传引用 + JS 引擎快 + 无 C++ 垃圾回收（Garbage Collection, GC）终结器 | 无 `[]` 重载 + 单次 `cgo` 切栈贵 |
| **存储与释放** | `std::vector` · RAII（Resource Acquisition Is Initialization） | `pyvec v0.2` · 引用计数 + Stable ABI (`abi3`) | 原生 TS 类与数组（GC；仅可选合成包需 `dispose()`） | 原生 Go 结构体与 `[]Note`（GC；核心零不透明句柄） |
| **元素读写** | `tracks[1].notes[2].pitch += 1` (`Note&`) | `tracks[1].notes[2].pitch += 1`（`sort()` 后有效） | `tracks[1].notes[2].pitch += 1`（`sort()` 后有效）；`toColumns()` | `Tracks[1].Notes[2].Pitch += 1`（`12 B` 连续切片） |
| **纯 MIT 核心 C++ 边界** | 全量核心（零 GPL/LGPL/`dlopen`） | `nanobind` 全量绑定；可选 `packages/*` 延迟导入 | N-API / WASM 仅做 MIDI/WAV 编解码（`EventColumns`）；`packages/symusic-abc` 可用 WASI `.wasm` | `cgo` / C99 仅做 MIDI/WAV 编解码（`SymusicCScore`）；合成包自带 C99 头 |
| **异步渲染（配套包）** | 同步 + `std::stop_token` | 释放 Global Interpreter Lock (GIL) | Native: `napi_create_async_work`；WASM: Worker + `AbortSignal` | 块边界原子轮询 `const uint8_t* cancel_flag` |
| **错误处理** | C++ 异常 | Python 标准异常子类 | JS `Error` + `err.code`（`PARSE`/`RANGE`/`DISPOSED`/`ABORT_ERR`） | `int32_t` 状态码 + `symusic_error_t*`（不用 Thread-Local Storage, TLS） |

### JS / TS 示例（Node · Bun · WASM，0.8+）

```ts
import { readFile, writeFile } from "node:fs/promises";
import { Score, init } from "symusic";
import { downloadSoundfont } from "symusic/node";
import { FluidSynth } from "@symusic/fluidsynth"; // 可选独立 LGPL 包

// 1. 纯 TS 同步构造与原地修改（无需 await init()，无需 Score.free()）
const rate = 48000;
const score = new Score({
  ttype: "second",
  tempos: [{ time: 0, qpm: 120 }], // quarters per minute
  tracks: [{ name: "Piano", program: 0, notes: [{ time: 0, duration: 0.4, pitch: 60, velocity: 80 }] }],
});
score.tracks[0].notes[0].pitch += 2; // 原生 JS 引用，sort() 后不失效

// 2. 纯 MIT MIDI 编解码（由宿主读字节：Node/Bun 用 fs，浏览器用 fetch）
const sm = await init();
const loaded = sm.fromMidi(await readFile("piece.mid"), { strict: false });
loaded.tracks[0].notes[0].pitch += 1;
await writeFile("out.mid", sm.toMidi(loaded));

// 3. 可选独立合成包（同样排除在核心 0.7 稳定承诺之外）
using synth = new FluidSynth(await readFile(await downloadSoundfont()), { sampleRate: rate });
const audio = await synth.render(score, { sampleFrames: 30 * rate }); // 精确 30 s
await writeFile("music.wav", sm.toWav(audio));
```

<DetailBox title="JS 打包加载、稳定错误码与 Wasm 3.0 GC 细节">

- **打包与加载**：纯 MIT 单一 ECMAScript Modules (ESM) 核心包 `symusic`，通过 `optionalDependencies` 分发预编译 N-API `.node`（含 `linux-x64-musl` / `linux-arm64-musl`）并附 MIT WASM 回退。`Score`/`Track`/事件同步可用；`await init({ backend: "auto" | "native" | "wasm" })` 按需加载引擎（同进程支持双后端并存，`sm.capabilities` 报告能力）；浮点时间通过 `Math.fround` 对齐 `f32`。`packages/symusic-abc/` 在 Node / 浏览器侧可直接复用 188 KB 的 WebAssembly System Interface (WASI) `.wasm`（零额外运行时）。
- **稳定错误码**：`TYPE`（`TypeError`）、`RANGE` / `OVERFLOW`（`RangeError`）、`PARSE`（`SyntaxError`）、`IO` / `UNSUPPORTED` / 合成器 `DISPOSED`（`Error`）、`ABORT_ERR`（`DOMException`）。
- **Wasm 3.0 GC 与线性内存**：C++20 核心运行在线性内存里，WasmGC 的 `struct`/`array` 堆不可被 C++ 指针寻址，也没有终结器释放 `shared_ptr` 引用计数。TS 与 Go 侧原生实现的 `Score`/`Track` 简单操作在持续集成（Continuous Integration, CI）中由共享 `conformance/` 测试集锁死与 C++ Core 一致。
- **列式数组互通**：JS `toColumns()` / `EventList.fromColumns(...)` 对称 Python 的 `to_numpy()` / `from_numpy()`。

</DetailBox>

### 纯 MIT C99 引擎库与 Go `cgo` 边界（`bindings/c/`，0.8+）

与 0.7 的数据头文件 `c_score_abi.h` 分层配合：纯 MIT 的 `libsymusic_c` 直接收发 `SymusicCScore` 完成 MIDI 编解码与无依赖 WAV 编码，**全程零不透明句柄**；独立合成包（如 `packages/symusic-fluidsynth/`）自带 C99 头文件直接接收 `const SymusicCScore*`。全入口拦截 C++ 异常，字符串与路径按 `(const char*, size_t)` UTF-8 传递并拒绝内嵌 NUL。

> 完整无折叠的 `bindings/c/include/symusic_c.h` 声明见 [头文件与规范：symusic_c.h](/zh/headers.html#symusic-c-engine)。

</template>
</TabGroup>
