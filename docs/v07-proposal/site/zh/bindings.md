---
title: 语言绑定
---

<TrackBanner
  track="Bindings"
  version="Python & 扩展 ABI 0.7 · 多端 0.8+"
  versionTone="blue"
  title="语言绑定"
  summary="Python 0.7 通过 pyvec v0.2 保持元素引用稳定，通过 c_score_abi.h 和 Score.from_c_score 交换乐谱，并按 PEP 562 延迟加载合成与 ABC 配套包。0.8+ 的 Node.js、Bun 和浏览器共用 TypeScript 乐谱对象和 Wasm MIDI 编解码器。Go 使用自己的乐谱对象，通过 cgo 调用 C99 引擎。"
/>

<div class="rev-strip">
  <span><strong>头文件直达：</strong><a href="/zh/headers.html#symusic-c-abi">0.7 <code>include/symusic/c_score_abi.h</code> 与 <code>c_score.h</code></a> · <a href="/zh/headers.html#symusic-c-engine">0.8+ <code>bindings/c/include/symusic_c.h</code></a> · <a href="/zh/headers.html#pyvec-hpp"><code>pyvec.hpp</code></a> · <a href="/zh/headers.html#meta-standards">统一工程元规范</a></span>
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
  summary="拆分内存编解码（from_midi / to_midi、from_abc / to_abc）与按格式文件和流读写（read_midi / write_midi 用于二进制流，read_abc / write_abc 用于 UTF-8 文本流，不再设大一统 from_file / to_file）；默认 overflow=&quot;raise&quot;；resample()（参数为每四分音符 tick 数 tpq）单步量化。"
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
dirty = Score.read_midi("raw.mid", overflow="clamp")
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

# 按需安装：pip install "symusic[fluidsynth]"（LGPL-2.1-or-later）
cols = track.notes.to_numpy()
rebuilt = EventList.from_numpy(Note, **cols, ttype=Tick)
synth = FluidSynth(download_soundfont(), sample_rate=48000, interpolation="highest")
audio = synth.render(score)  # (frames, 2)，经 __symusic_c_score__() 拷贝快照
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
| 格式读写与流 | `Score(path)`、`from_file()`、`dump_*()`、`dumps_*()` | 内存编解码 `from_midi`/`to_midi` 与文件/流读写 `read_midi`/`write_midi` 分离（路径或二进制流，`overflow="raise" \| "clamp"` 仅适用于 MIDI；调用方关闭、处理 short write）。内存编解码 `from_abc`/`to_abc` 与文件和流读写 `read_abc`/`write_abc` 分离（路径（以严格 UTF-8 解码和编码）或 **UTF-8 文本流**，无 `overflow` 参数；`from_abc` / `read_abc` 的仅关键字参数 `tune: int \| None = None` 取 `None` 时读取首曲，传整数时按 `X:` 的十进制值选曲（忽略前导零），`bool` 或非整数抛 `TypeError`，找不到曲目抛 `ValueError`；`from_abc` 与 `read_abc(stream)` 禁用一切宿主文件 include，`read_abc(path)` 只打包主文件自身的 `%%abc-include` / `%%MIDI ptstress` 指令指定的文件，且规范化后的相对路径须位于 `path.parent` 内），经固定双函数桥接协议（`symusic_abc.abc_to_midi(abc_text, *, tune=None, base_dir=None)` / `midi_to_abc(midi_bytes)`）懒加载独立打包的 GPL-2.0-or-later `symusic-abc`（`pip install "symusic[abc]"`，`>=0.7,<0.8`，基于原版 `abcmidi` 编译期 `memfs` 覆层与匿名管道短命子进程实现零 `/tmp` 转换，配 `exit(1)` 完整性检查（`output_closed == 1`，且桥接层确认存在 `MThd` 头、声明的所有 `MTrk` 块均存在并以 `EndOfTrack` 结尾、无尾随字节）、Windows `_O_BINARY`、Python 对文件数和总输入字节数的限制与子进程超时，以及 `memfs` 对虚拟输出和 `stderr` 字节数的限制，未安装抛 `ImportError`），主包 wheel 纯 MIT。缺失或未打包的辅助文件会产生 `abcmidi` 诊断。 |
| 延音踏板 | 存储 `track.pedals` 列表 | 单一真相在 `track.controls` 中的 Control Change 64 (`CC64`)；`track.pedals() -> tuple[Pedal, ...]` 按需派生闭合区间（重复踩下合并、未闭合丢弃；`clip` 按时间戳筛选控制器） |
| 第三方 C99 交换协议 | 无（此前须强绑 C++ ABI） | **0.7 永久冻结 `v1` 拷贝快照**（`SYMUSIC_C_ABI_VERSION == 1`）Arrow/DLPack 风格 `PyCapsule("symusic_c_score")`：`score.__symusic_c_score__()` + `Score.from_c_score(obj)`（兼容协议对象或裸 Capsule）+ `symusic.get_include()`（零依赖 `c_score_abi.h`） |

<RefCopySvg />

<DetailBox title="NumPy 列 dtype、异常映射与 Global Interpreter Lock (GIL) / 回调重入规则">

| 字段 | NumPy `dtype` | 说明 |
|---|---|---|
| `time`、`duration`、`beats()` / `downbeats()` | `int32`（`Tick`）/ `float32`（`Quarter`/`Second`） | 独立 1-D 拷贝快照（`beats()` / `downbeats()` 返回 1-D `np.ndarray`） |
| `pitch`、`velocity`、`fifths` | 有符号 `int8` | 保证 `0..127` 做 `np.diff` 音程不溢出 |
| `number`、`value`（CC）、`numerator`、`denominator` | `uint8` | `TextEvent` 调 `to_numpy()` 抛 `TypeError` |
| `value`（弯音）、`mspq`（每四分音符微秒数） | `int32` | `KeySignature.minor` 导出为 `bool` |

| 失败场景 | Python 异常 |
|---|---|
| 类型错 / 整数字段传浮点、任意数值字段传布尔 / 列表 `ttype` 不匹配 | `TypeError` |
| 字段越界 / NaN / Inf / 回调内修改容器结构 | `ValueError` |
| 畸形 MIDI / ABC、SMF Format 2 / SMPTE 或 MIDI `overflow="raise"` 遇 `>127` 字节 | `symusic.ParseError`（`ValueError` 子类） |
| 缺少可选配套包（`symusic[fluidsynth]`、`[abc]`） | `ImportError`（附安装提示） |
| 时间或 WAV 算术溢出 / 列表下标越界 | `OverflowError` / `IndexError` |
| 文件 I/O / 外部工具失败或缺少 FluidSynth 共享库 | `OSError`（按 `errno`）/ `RuntimeError` |

- **类型标注与并发**：已安装 wheel 包含 PEP 561 `py.typed` 并通过 `mypy` 与 `pyright` 检查（`ty` 观察运行至 1.0 后）；`.pyi` stub 中的 PEP 702 弃用标记采用 typeshed 内置的 `typing_extensions.deprecated`（不给 Python 3.10–3.12 增加运行时依赖）。可选 `FluidSynth` 不进入 `__all__`，在 `symusic/__init__.pyi` 通过 `try: from symusic_fluidsynth import FluidSynth as FluidSynth / except ImportError: pass` 导出类型（安装 `[fluidsynth]` 后三家全精确推导；未安装时写 `from symusic import FluidSynth` 在 `pyright` 报错、`mypy`/`ty` 降级为 `Any`/`Unknown`，运行时抛 `ImportError`）。面向标准 GIL CPython；`render()` 在 GIL 下快照事件后释放 GIL 合成；`sort(key=...)` / `filtered(fn)` 回调内修改原容器结构抛 `ValueError` 且保持原顺序。`SYMZ v2` pickle 将 `zpp_bits` 留在 `bindings/python/` 内部（仅承诺同版本兼容、刻意丢弃别名身份；头部记录模式版本 `2`，`__setstate__` 对其他模式版本抛出 `ValueError`）。

</DetailBox>

</template>

<template #ext-abi>

### 两套 C99 头文件的关系（一句话区分）

| 头文件 | 版本 | 需要链接库？ | 定位与职责 |
|---|---|---|---|
| `include/symusic/c_score_abi.h` | **0.7**（**永久冻结 `v1`**） | **不需要**（复制单头或 `symusic.get_include()`） | **简单拷贝型结构体数组（Array of Structures, AoS）快照（名词）**：在 0.7 永久冻结为 ABI `v1`（`SYMUSIC_C_ABI_VERSION == 1`）；以真实类型指针定义 `SymusicCScore`（`const SymusicCNote*` 12 B、其余数值事件 8 B，仅变长文本用 Arrow 偏移）分配在同一块自包含内存池并由 `release(self)` 释放，明确借用/拥有状态，外加无状态领域公式。零 C++ ABI 耦合、零 `const void*` + `memcpy` 访问器样板、零 `PyVec` CoW 钉住；不兼容的布局会使用新的 capsule 名称 |
| `bindings/c/include/symusic_c.h` | **0.8+** | **需要**（链接 `libsymusic_c`） | **纯 MIT 引擎函数层（动词）**：`#include <symusic/c_score_abi.h>`，直接收发 `SymusicCScore` 调用 MIDI 编解码与无依赖 WAV 编码（零不透明句柄，供 Go `cgo` / Rust / C）；可选合成器包（`packages/symusic-fluidsynth/`）自带独立 C99 头文件直接接收 `const SymusicCScore*` |

### 为什么用简单拷贝型 AoS 快照？

| 路径 | 拷贝型 AoS 快照（0.7 方案） | 若做零拷贝借用 / SoA |
|---|---|---|
| **Python / C++ → FluidSynth** | 单次线性拷贝进真实 `SymusicCNote*` 数组；彻底免疫后续 Python 修改或 `del score`；与音频渲染相比，单次线性拷贝的开销很小，可接受 | 需要 `const void*` + 7 个 `memcpy` 访问器、原子 `PyVec::FlatPin` CoW 栅栏与 `CScoreView` 悬垂雷区 |
| **仓外扩展 → `Score.from_c_score`** | 单块 12 B 连续内存顺序扫描校验并导入，**无转置**（零跨分配器 UB） | SoA 拆 4 份再拼回 12 B 结构体 |
| **变长文本 (`lyrics` / `markers`) 与 NumPy** | 仅变长 UTF-8 用 Arrow 偏移避免 N 次堆分配；NumPy 分析继续走 `to_numpy()` | 全部事件都被迫按列拆分 |

### 各宿主如何交换乐谱

| 宿主 / 扩展语言 | `SymusicCScore` 载体 | 配套函数与算法复用 |
|---|---|---|
| **C++**（0.7） | `to_c_score(const Score<T>&)`（拥有型 `OwnedCScore`）/ `score_from_c_score`（借用 + 消费双重载） | `find_package(symusic)` 直接调用全部纯 MIT 静态 C++20 核心 API |
| **Python**（0.7） | `score.__symusic_c_score__()` → `PyCapsule("symusic_c_score")` → `"used_symusic_c_score"`（线性拷贝快照 / `Score.from_c_score(obj)` 鸭子类型 + 原始 capsule 双兼容） | `import symusic` 直接复用 `to()`/`clip()`/`pedals()`/`pianoroll()`，配套 `packages/symusic-fluidsynth` 零耦合消费（0.8+ 可选暴露 `symusic._C_API`） |
| **Go**（0.8+） | `cgo` 同步向 `libsymusic_c` 传递 `SymusicCScore` | 原生 Go `Score` 方法 + 重型 MIDI/WAV 编解码调 `libsymusic_c` |
| **JavaScript**（Node.js、Bun、浏览器，0.8+） | `Score` 对象和类型化事件列（`toColumns()` / `EventList.fromColumns()`） | TypeScript 编辑乐谱。调用 Wasm 时，绑定把快照写入消费模块的线性内存。 |
| **Rust**（0.8+） | 按目标平台编译的 `#[repr(C)]` 镜像 crate | 原生程序链接 `libsymusic_c`。 |
| **Wasm C/C++ 扩展**（0.8+） | `const SymusicCScore*` 在同一块线性内存中读取事件记录 | 跨独立内存或 Worker 时传递事件数据，由接收端重建描述符。拥有所有权的导出对象由生产端释放。 |

### 所有权与生命周期安全契约

| 边界 | 结构性安全机制 |
|---|---|
| **永久冻结 `v1` 布局、借用/拥有状态、`symusic_c_score_move` 与 `PyCapsule` 外壳/arena 分工** | `c_score_abi.h` 在 0.7 **永久冻结为 ABI `v1`**（0.7.x / 1.x 不改 `v1`；不兼容的布局会使用新的 capsule 名称）。合法结构必处于**拥有型快照（`release != NULL`）**或**同步借用视图（`release == NULL && private_data == NULL`）**之一；半填充状态 `release == NULL && private_data != NULL` 被校验拒绝。`release(self)` **只释放 `private_data` 内部缓冲**（绝不 `free(self)`），随后与 `symusic_c_score_move` 一样将 `*self` 零初始化；已释放的快照无法通过校验（`struct_size == 0`）。释放不依赖 `&self`。所有权转移统一走 `symusic_c_score_move(&dst, &src)`（以零初始化结构体 `{0}`/`{}` 赋值清零 `*src`，绝不对函数指针做 `memset`）。Python `PyCapsule` 交接时，**capsule 析构器**永远负责释放堆上分配的 `SymusicCScore` 外壳本身（且若 `ptr->release != NULL` 先调 `ptr->release(ptr)`）；消费端须**先校验 capsule 名称（`"symusic_c_score"`）、精确 `struct_size == sizeof(SymusicCScore)` 、`abi_version == 1` 与 `release != NULL`，通过后再调用 `symusic_c_score_move(&local, ptr)` 并改名 `"used_symusic_c_score"`**，只接管 `private_data` + `release` 而**绝不 `free(ptr)`**；头部校验失败时保持 capsule 未消费，由生产端析构器处理；重复消费抛 `ValueError`。 |
| **C++ 编译期防逃逸** | `include/symusic/c_score.h` 在纯 C99 `c_score_abi.h` 之上提供极简 C++20 RAII 桥接：`to_c_score(const Score<T>&)` 返回只移 `OwnedCScore`（提供 `from_raw(SymusicCScore&&)`、`explicit operator bool()` 与 `.release_ownership() &&`）。`OwnedCScore::get()` 限定为 **`const &` 且删除 `const &&`**，编译期拦死 `to_c_score(s).get()` 悬垂指针；不设 `CScoreView` 或借用活 `std::vector` 指针。 |
| **Python 与 C++ 快照隔离** | 每次导出把 `Score` 拷贝进 `private_data` 单块自包含内存池（`release()` 释放无需任何 `PyObject*` 与 GIL）。导出后 Python/C++ 继续修改、`sort()` 或 `del score` 绝不影响在途渲染或消费端。 |
| **防御校验、对齐、UTF-8、溢出检查与 `release()` 归属规则** | 校验精确 `struct_size == sizeof(SymusicCScore)`、`abi_version == 1`、`flags == 0`、`tpq >= 1`、`ttype <= 2`、所有权状态（`!(release == NULL && private_data != NULL)`）、`count > 0` 非空指针（且 `name_len > 0` 时 `name != NULL`）、**每个非空类型指针的自然对齐**、**`track.name` 与 `lyrics`/`markers` 的合法 UTF-8**、`is_drum <= 1`、`minor <= 1`、**`symusic_c_mul_overflow` 乘积溢出与 `text.count < SIZE_MAX` / `(text.count + 1) * sizeof(size_t)` 溢出**、`text.count > 0` 时 `utf8_offsets[0] == 0` 且单调递增，以及全部字段域，直接按真实类型指针（`const SymusicCNote*` 等）与无 union `symusic_c_time_to_*()` 线性拷入自有 `std::vector` / `Flat` `PyVec`（避免跨分配器 `delete` 未定义行为）。**单位匹配**：C++ `score_from_c_score<T>` 要求 `c.ttype == T`（不匹配抛 `std::invalid_argument`，需换算时先按原单位导入再调 `to<T>()`）。**`release()` 归属**：借读 `score_from_c_score(const SymusicCScore&)` **无论成功失败都绝不调用 `release()`**（由原拥有者释放）；接管 `score_from_c_score(OwnedCScore&&)` 与 Python `Score.from_c_score(obj)`（通过头部校验接管后）由 RAII **恰好释放一次**（后续校验抛错亦同）。 |

### 仓外第三方扩展互通示例（0.7）

```python
import symusic, symusic_musicxml, symusic_gpu

# 1. 薄格式插件直接返回 symusic.Score（内部走 Score.from_c_score）
score = symusic_musicxml.read_musicxml("bach.mxl")

# 2. 或任意实现 __symusic_c_score__() 的第三方对象经鸭子类型转换
score2 = symusic.Score.from_c_score(third_party_mxl_score)

# 3. 复用宿主纯 MIT C++ 算法，再经 __symusic_c_score__() 导出自包含 C99 快照至渲染器
sec = score.to(symusic.Second)
audio = symusic_gpu.render(sec, soundfont="gm.sf3")
```

<div class="rev-strip">
  <span><strong>完整 C99 头文件（无折叠）：</strong><a href="/zh/headers.html#symusic-c-abi">查看完整 <code>include/symusic/c_score_abi.h</code> 与 C++ RAII 桥接 →</a></span>
</div>

</template>

<template #multi>

<div class="rev-strip">
  <span><strong>0.8+ 开放设计：</strong>下方的 TypeScript/Wasm JS 门面与 Go 绑定属于 <strong>0.8+ 开放方向，不随 0.7 冻结</strong>（0.7 冻结 <code>semantics.md</code>、永久冻结 <code>v1</code> 的 <code>c_score_abi.h</code> 与 0.7 CLI）。</span>
</div>

### 四端对象模型与 C++ 边界对比

| 维度 | C++20 (`0.7`) | Python (`0.7`) | JS / TS · WASM（`0.8+`，开放设计） | Go `cgo` · C99 ABI (`0.8+`) |
|---|---|---|---|---|
| **选型原因** | 纯 MIT 权威值语义核心 | 循环慢 + 确定性引用计数 → `pyvec v0.2` | `Array.push` 传引用 + JS 引擎快 + 无 C++ 垃圾回收（Garbage Collection, GC）终结器 | 无 `[]` 重载 + 单次 `cgo` 切栈贵 |
| **存储与释放** | `std::vector` · RAII（Resource Acquisition Is Initialization） | `pyvec v0.2` · 引用计数 + Stable ABI (`abi3`) | 原生 TS 类与数组（GC；`PcmBuffer` 规避浏览器 Web Audio `AudioBuffer` 重名；仅合成器需 `dispose()`） | 原生 Go 结构体与 `[]Note`（GC；核心零不透明句柄） |
| **元素读写** | `tracks[1].notes[2].pitch += 1` (`Note&`) | `tracks[1].notes[2].pitch += 1`（`sort()` 后有效） | `tracks[1].notes[2].pitch += 1`（`sort()` 后有效）；`toColumns()` | `Tracks[1].Notes[2].Pitch += 1`（`12 B` 连续切片） |
| **纯 MIT 核心 C++ 边界** | 全量核心（零 GPL/LGPL/`dlopen`） | `nanobind` 全量绑定；可选 `packages/*` 延迟导入 | 主包内置 Wasm MIDI 编解码器。ABC 和 FluidSynth 由可选 Wasm 包提供。 | `cgo` / C99 仅做 MIDI/WAV 编解码（`SymusicCScore`）；合成包自带 C99 头 |
| **渲染并发（配套包）** | 同步（每次调用全新状态） | 释放 GIL（在 GIL 下快照） | 三个宿主均使用常驻渲染 Worker（`AbortSignal` 属 0.8 开放设计） | 基于 pinned slice 同步调用 `cgo` |
| **错误处理** | C++ 异常 | Python 标准异常子类 | JS `Error` + `err.code`（`PARSE`/`RANGE`/`DISPOSED`） | `int32_t` 状态码 + `symusic_error_t*`（不用 Thread-Local Storage, TLS） |

### Node.js 和 Bun 的 TypeScript 示例（0.8+）

安装 `symusic` 和 `@symusic/fluidsynth` 即可运行本例中的 MIDI 读写和音频渲染。

```ts
import { readFile, writeFile } from "node:fs/promises";
import { Score, init } from "symusic";
import { downloadSoundfont } from "symusic/node";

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
const loaded = sm.fromMidi(await readFile("piece.mid"), { overflow: "clamp" });
loaded.tracks[0].notes[0].pitch += 1;
await writeFile("out.mid", sm.toMidi(loaded));

// 3. 使用配套包中的 FluidSynth Wasm 渲染音频
using synth = new sm.Synthesizer(await readFile(await downloadSoundfont()), { sampleRate: rate });
const audio = await synth.render(score, { sampleFrames: 30 * rate }); // 精确 30 s
await writeFile("music.wav", audio.toWav());
```

<DetailBox title="JavaScript 包、数值类型与错误码">

- **包与加载方式（0.8 开放设计）。** ESM 主包 `symusic` 内置 MIT 许可的 MIDI Wasm 模块，供 Node.js、Bun 和浏览器共用。TypeScript 乐谱对象支持同步操作。面向打包器/CSP/离线的显式插件注册与 Wasm loader 注入（`init({ wasm, fluidsynth, abc })`）留作 0.8 开放议题。
- **稳定错误判定**：`err.code` 为 `"TYPE"`（`TypeError`）、`"RANGE"` / `"OVERFLOW"`（`RangeError`）、`"PARSE"`（`SyntaxError`）、`"IO"` / `"UNSUPPORTED"` / 合成器 `"DISPOSED"`（`Error`）；取消抛标准 `DOMException` 并按 `err.name === "AbortError"` 判定（绝不给只读数字属性 `DOMException.code` 赋字符串）。
- **Wasm 内存与无符号规范化。** C 代码可以借用同一块线性内存中的乐谱。内存增长后，从当前 `memory.buffer` 重建类型化视图。独立模块和渲染 Worker 接收事件数据，在各自的内存中重建描述符。Wasm 导出函数的无符号返回值须显式按 `>>> 0` / `BigInt.asUintN(64, v)` 规范化。
- **整数精度与 `PcmBuffer`。** JS `number` 可以精确表示全部 `i32` 刻和 `u32` 字段值。写入类型化数组或调用 Wasm 前，先按字段范围校验输入。完整的 64 位整数和视频帧换算的乘积使用 `bigint`。`Quarter` 和 `Second` 按 `f32` 舍入。渲染结果命名为 `PcmBuffer`，规避浏览器 Web Audio 全局 `AudioBuffer` 重名冲突。
- **列式数组互通**：JS `toColumns()` / `fromColumns(...)` 对称 Python 的 `to_numpy()` / `from_numpy()`（`EventList` 与普通 `Array` + 独立函数方案留待 0.8 定稿）。

</DetailBox>

### 纯 MIT C99 引擎库与 Go `cgo` 边界（`bindings/c/`，0.8+）

与 0.7 的数据头文件 `c_score_abi.h` 分层配合：纯 MIT 的 `libsymusic_c` 直接收发 `SymusicCScore` 完成 MIDI 编解码与无依赖 WAV 编码，**全程零不透明句柄**（供 Go `cgo`、Rust、C 调用，并可在 Python 中经 `PyCapsule("symusic._C_API")` 可选暴露 `const SymusicCApiV1*` 函数表）；独立合成包（如 `packages/symusic-fluidsynth/`）自带 C99 头文件直接接收 `const SymusicCScore*`。全入口拦截 C++ 异常，禁用 C `enum`，字符串与路径按 `(const char*, size_t)` UTF-8 传递并拒绝内嵌 NUL。

<div class="rev-strip">
  <span><strong>完整 C99 引擎头文件（无折叠）：</strong><a href="/zh/headers.html#symusic-c-engine">查看完整 <code>bindings/c/include/symusic_c.h</code> →</a></span>
</div>

</template>
</TabGroup>
