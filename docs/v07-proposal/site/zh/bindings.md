---
title: 语言绑定
---

<TrackBanner
  track="Bindings"
  version="Python & 扩展 ABI 0.7 · 多端 0.8+"
  versionTone="blue"
  title="语言绑定"
  summary="Python 0.7 独用 anchorvec 在 C++ 核心上保持元素引用稳定，并同步提供跨语言零依赖 C99 交换协议（c_score_abi.h）；0.8+ 的 JavaScript / TypeScript (JS/TS) 与 Go 均在宿主侧原生持有 Score / Track 与事件，仅将 MIDI / ABC 读写与 FluidSynth 合成经 Node-API (N-API)、WebAssembly (WASM) 或 C99 Application Binary Interface (ABI) / cgo（Go 调用 C 接口机制）交给 C++。"
/>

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
from symusic import EventList, Note, Synthesizer, Tick, download_soundfont, write_wav

cols = track.notes.to_numpy()
rebuilt = EventList.from_numpy(Note, **cols, ttype=Tick)
synth = Synthesizer(download_soundfont(), sample_rate=48000)
audio = synth.render(score)  # (frames, 2)
soundtrack = synth.render(score, sample_frames=30 * 48000)
write_wav("out.wav", audio, 48000)  # FLAC/MP3 直接交 soundfile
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
| 格式读写与流 | `Score(path)`、`from_file()`、`dump_*()`、`dumps_*()` | 内存编解码 `from_midi`/`to_midi`、`from_abc`/`to_abc` 与文件/流读写 `read_midi`/`write_midi`、`read_abc`/`write_abc` 分离（流无需 `format=`、由调用方关闭、循环处理 short write） |
| 延音踏板 | 存储 `track.pedals` 列表 | 单一真相在 `track.controls` 中的 Control Change 64 (`CC64`)；`track.pedals() -> tuple[Pedal, ...]` 按需派生闭合区间（重复踩下合并、未闭合丢弃；`clip` 按时间戳筛选控制器） |
| 第三方 C99 交换协议 | 无（此前须强绑 C++ ABI） | **0.7 实现** Arrow/DLPack 风格 `PyCapsule("symusic_c_score")`：`score.__symusic_c_score__()` + `Score.from_capsule(obj)` + `symusic.get_include()`（零依赖 `c_score_abi.h`） |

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
| `include/symusic/c_score_abi.h` | **0.7** | **不需要**（复制单头或 `symusic.get_include()`） | **零拷贝结构体数组（Array of Structures, AoS）数据格式层（名词）**：只定义与 C++/Go/Rust/GPU 字节级对齐的 `SymusicCScore`（`SymusicCNote` 12 B、其余数值事件 8 B，仅变长文本用 Arrow 偏移）与无状态领域公式；第三方扩展零耦合传 `Score`，不做 AoS ↔ 数组结构体（Structure of Arrays, SoA）转置 |
| `bindings/c/include/symusic_c.h` | **0.8+** | **需要**（链接 `libsymusic_c`） | **引擎函数层（动词）**：`#include <symusic/c_score_abi.h>`，直接收发 `SymusicCScore` 调用 MIDI/ABC 与 FluidSynth（供 Go `cgo` / Rust / C，唯一不透明句柄只有 `symusic_synthesizer_t`） |

### 为什么选 AoS 而不是 SoA？（真·零拷贝）

| 路径 | AoS（0.7 方案） | 若用 SoA |
|---|---|---|
| **C++ `std::vector` / Go `[]Note` 导出** | 直接传底层数组指针（**0 拷贝、0 转置**） | 拆成 4 条数组反复分配与转置 |
| **Python `anchorvec` (`Flat` 态) → GPU** | 引用计数写时复制（Copy-on-Write, CoW）钉住 `Flat` 缓冲，**0 拷贝**一次 `cudaMemcpy` 上卡；仅 `Paged`/`Mixed` 态线性拷贝一次 | 必须先在 CPU 转置 4 条数组再 4 次直接内存访问（Direct Memory Access, DMA）传输 |
| **Rust / MusicXML → `Score.from_capsule`** | 单块 12 B 连续内存顺序扫描校验并导入，**无转置** | 拆 4 份再拼回 12 B 结构体 |
| **变长文本 (`lyrics` / `markers`) 与 NumPy** | 仅变长 UTF-8 用 Arrow 偏移避免 N 次堆分配；NumPy 分析继续走 `to_numpy()` | 全部事件都被迫按列拆分 |

### 六端数据载体与算法复用

| 宿主 / 扩展语言 | `SymusicCScore` 载体 | 配套函数与算法复用 |
|---|---|---|
| **C++**（0.7） | `into_c_score(Score&&)`（拥有型 `OwnedCScore`）/ `borrow_c_score(const Score&)`（作用域视图 `CScoreView`，右值 `= delete`）/ `score_from_c_score` | `find_package(symusic)` 直接调用全部 C++20 核心 API |
| **Python**（0.7） | `PyCapsule("symusic_c_score")` → `"used_symusic_c_score"`（`Flat` 态 `AnchorVec::FlatPin` CoW 零拷贝导出 / `Score.from_capsule()`） | `import symusic` 直接复用 `to()`/`clip()`/`pedals()`/`pianoroll()`（0.8+ 可选导出 `symusic._C_API`） |
| **Go**（0.8+） | `cgo` 经 `runtime.Pinner` 钉住 `[]Note` 切片后零拷贝同步传给 `libsymusic_c` | 原生 Go `Score` 方法 + 重型编解码/合成调 `libsymusic_c` |
| **Node / Bun**（0.8+） | `napi_external` 包装 `SymusicCScore*`（`fromCScore` / `exportCScore`） | 原生 TS `Score` 方法（0.8+ 可选导出 `SymusicCApiV1`） |
| **Rust**（0.7 / 0.8+） | 零依赖 `#[repr(C)]` 镜像 crate `symusic-abi`（同 12 B / 8 B 布局） | 一套 crate 同时喂给 Python/Go/Node/C++；独立使用时可链 `libsymusic_c`（0.8+） |
| **浏览器 JS / WASM**（0.8+） | 同构 `TypedArray` 列式对象（`toColumns()` / `Score.fromColumns()`） | 原生 TS `Score`/`Track`/`Event` 类，无需原始 C 指针 |

### 防悬垂与生命周期安全契约

| 边界 | 结构性防悬垂机制 |
|---|---|
| **Arrow 风格可值移动 `SymusicCScore`** | `release(self)` **只释放 `private_data` 内部缓冲**（绝不 `free(self)`）并把 `release` / `private_data` 置 `NULL`，不依赖 `&self`。C/C++/Go 栈上结构体与 Python `PyCapsule` 移出（`local = *ptr; ptr->release = NULL;` + 改名 `"used_symusic_c_score"`，外壳由 capsule 析构释放）语义完全一致；重复消费抛 `ValueError`。 |
| **C++ 编译期防逃逸** | `into_c_score(Score&&)` 返回只移资源获取即初始化（Resource Acquisition Is Initialization, RAII）对象 `OwnedCScore`（完全自包含，可 `.release_ownership()` 移交 C / `PyCapsule`）；`borrow_c_score(const Score&)` 返回不可拷贝/不可移动的 `CScoreView`，**`= delete` 右值临时对象且不提供 `release_ownership()`**，编译期杜绝借用指针逃逸。 |
| **Python `AnchorVec::FlatPin`（ARM64 并发安全）** | `Flat` 缓冲内置原子 `export_pins`：`try_share_flat()` 零分配 `relaxed` 加 1，`release()` 执行 `memory_order_release` 减 1 并丢弃 `shared_ptr`（**不含任何 `PyObject*`，释放无需 GIL**）；所有非 `const` 写入与 `share()`/`share_begin()` 升级前均检查 `export_pins.load(memory_order_acquire) != 0` 并先 CoW 分离，确保导出缓冲 100% 不可变。`Track::name`、`lyrics`、`markers` 与 `tracks` 描述符数组统一拷入 `private_data`，不借用可变 `std::string`。 |
| **Go `cgo`（通过 `cgocheck=2`）** | `libsymusic_c` 严格同步借用 `const SymusicCScore*`，返回后绝不留指针；Go 端用 `runtime.Pinner`（`defer Unpin()`）钉住各切片底层数组并将 `SymusicCTrack[]` 描述符放在 C 内存（`defer C.free`），零拷贝且不触发嵌套指针 panic。 |
| **消费端防御校验** | `Score.from_capsule` / `score_from_c_score` 校验 `struct_size`、`abi_version == 1`、`flags == 0`、`tpq >= 1`、`ttype <= 2`、`count > 0` 非空指针、单调 `utf8_offsets` 及全部字段域；校验失败也经 RAII 必调一次 `release()`，不泄漏也不重复释放。 |

### 第三方扩展互通示例（0.7）

```python
import symusic, symusic_musicxml, symusic_gpu

score = symusic_musicxml.read_musicxml(
    "bach.mxl"
)  # 内部经 symusic.Score.from_capsule(cap) 校验构造
sec = score.to(symusic.Second)  # 直接复用宿主 C++ 速度表转换，不重复造轮子
audio = symusic_gpu.render(
    sec, soundfont="gm.sf3"
)  # Flat 态经 __symusic_c_score__() 零拷贝直传 GPU
```

<DetailBox title="查看完整零依赖单头：include/symusic/c_score_abi.h（0.7，AoS 零拷贝，符合仓库 clang-format）">

```c
#ifndef SYMUSIC_C_SCORE_ABI_H
#define SYMUSIC_C_SCORE_ABI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SYMUSIC_C_ABI_VERSION 1u
#define SYMUSIC_TTYPE_TICK 0u
#define SYMUSIC_TTYPE_QUARTER 1u
#define SYMUSIC_TTYPE_SECOND 2u

/* 4 字节时间标量：Tick 读 .tick，Quarter / Second 读 .value */
typedef union {
    int32_t tick;
    float   value;
} SymusicCTime;

/* 零拷贝 AoS 事件结构体：与 C++20 标准布局事件、AnchorVec Flat 缓冲及 Go 切片字节级对齐 */
typedef struct {
    SymusicCTime time;
    SymusicCTime duration;
    int8_t       pitch;
    int8_t       velocity;
    uint8_t      _pad[2];
} SymusicCNote; /* 12 字节 */

typedef struct {
    SymusicCTime time;
    uint8_t      number;
    uint8_t      value;
    uint8_t      _pad[2];
} SymusicCControl; /* 8 字节 */

typedef struct {
    SymusicCTime time;
    int32_t      value;
} SymusicCPitchBend; /* 8 字节 */

typedef struct {
    SymusicCTime time;
    int32_t      mspq;
} SymusicCTempo; /* 8 字节 */

typedef struct {
    SymusicCTime time;
    uint8_t      numerator;
    uint8_t      denominator;
    uint8_t      _pad[2];
} SymusicCTimeSignature; /* 8 字节 */

typedef struct {
    SymusicCTime time;
    int8_t       fifths;
    uint8_t      minor; /* 0 或 1 */
    uint8_t      _pad[2];
} SymusicCKeySignature; /* 8 字节 */

/* 变长 UTF-8 文本：仅此一处用 Arrow 风格偏移数组，避免每条字符串独立堆分配。
 * utf8_offsets 含 (count + 1) 项（count == 0 时可为 NULL）；
 * 第 i 条为 utf8_data[utf8_offsets[i]..utf8_offsets[i + 1]]。 */
typedef struct {
    size_t              count;
    const SymusicCTime* time;
    const uint8_t*      utf8_data;
    const size_t*       utf8_offsets;
} SymusicCTexts;

typedef struct {
    const char*              name;
    size_t                   name_len; /* UTF-8，显式长度 */
    uint8_t                  program;  /* 0..127 */
    uint8_t                  is_drum;  /* 0 或 1 */
    const SymusicCNote*      notes;
    size_t                   note_count;
    const SymusicCControl*   controls;
    size_t                   control_count;
    const SymusicCPitchBend* pitch_bends;
    size_t                   pitch_bend_count;
    SymusicCTexts            lyrics;
} SymusicCTrack;

typedef struct SymusicCScore {
    size_t                       struct_size; /* sizeof(SymusicCScore)，向前兼容 */
    uint32_t                     abi_version; /* SYMUSIC_C_ABI_VERSION (1) */
    uint32_t                     flags;       /* v1 固定为 0 */
    int32_t                      tpq;         /* >= 1 */
    uint8_t                      ttype;       /* SYMUSIC_TTYPE_{TICK,QUARTER,SECOND} */
    const SymusicCTrack*         tracks;
    size_t                       track_count;
    const SymusicCTempo*         tempos;
    size_t                       tempo_count;
    const SymusicCTimeSignature* time_signatures;
    size_t                       time_signature_count;
    const SymusicCKeySignature*  key_signatures;
    size_t                       key_signature_count;
    SymusicCTexts                markers;
    /* 只释放 private_data（绝不 free(self)）并置 release = NULL；支持按值移动 */
    void (*release)(struct SymusicCScore* self);
    void* private_data;
} SymusicCScore;

/* 纯 C99 无状态领域小函数（零链接，不依赖 <math.h> / -lm） */
static inline int symusic_is_valid_midi7(int64_t v) { return v >= 0 && v <= 127; }

static inline int symusic_is_valid_pitch_bend(int64_t v) { return v >= -8192 && v <= 8191; }

static inline int symusic_is_valid_key_fifths(int64_t fifths) {
    return fifths >= -7 && fifths <= 7;
}

static inline int symusic_is_valid_time_sig(int64_t num, int64_t den) {
    return num >= 1 && num <= 255 && den >= 1 && den <= 128 && (den & (den - 1)) == 0;
}

static inline int symusic_note_is_silent_tick(int32_t duration, int8_t velocity) {
    return duration == 0 || velocity == 0;
}

static inline int symusic_note_is_silent_f32(float duration, int8_t velocity) {
    return duration == 0.0f || velocity == 0;
}

static inline uint8_t symusic_key_tonic(int8_t fifths, uint8_t minor) {
    int r = (7 * (int)fifths + 9 * (minor ? 1 : 0)) % 12;
    return (uint8_t)(r < 0 ? r + 12 : r);
}

static inline double symusic_mspq_to_qpm(int32_t mspq) { return 60000000.0 / (double)mspq; }

/* 严格按远离零半舍五入（位级等价 std::round）；非法或越出 1..INT32_MAX 返回 0 */
static inline int32_t symusic_qpm_to_mspq(double qpm) {
    double  raw;
    int64_t trunc_val;
    if (!(qpm > 0.0)) return 0;
    raw = 60000000.0 / qpm;
    if (!(raw >= 0.5 && raw < 2147483647.5)) return 0;
    trunc_val = (int64_t)raw;
    return (int32_t)(trunc_val + ((raw - (double)trunc_val) >= 0.5 ? 1 : 0));
}

#ifdef __cplusplus
}
#endif
#endif /* SYMUSIC_C_SCORE_ABI_H */
```

</DetailBox>

</template>

<template #multi>

### 四端对象模型与 C++ 边界对比

| 维度 | C++20 (`0.7`) | Python (`0.7`) | JS / TS · WASM (`0.8+`) | Go `cgo` · C99 ABI (`0.8+`) |
|---|---|---|---|---|
| **选型原因** | 权威值语义核心 | 循环慢 + 确定性引用计数 → `anchorvec` | `Array.push` 传引用 + JS 引擎快 + 无 C++ 垃圾回收（Garbage Collection, GC）终结器 | 无 `[]` 重载 + 单次 `cgo` 切栈贵 |
| **存储与释放** | `std::vector` · RAII（Resource Acquisition Is Initialization） | `anchorvec` · 引用计数 + Stable ABI (`abi3`) | 原生 TS 类与数组（GC；仅 `Synthesizer` 需 `dispose()`） | 原生 Go 结构体与 `[]Note`（GC；仅 `Synthesizer` 需 `Close()`） |
| **元素读写** | `tracks[1].notes[2].pitch += 1` (`Note&`) | `tracks[1].notes[2].pitch += 1`（`sort()` 后有效） | `tracks[1].notes[2].pitch += 1`（`sort()` 后有效）；`toColumns()` | `Tracks[1].Notes[2].Pitch += 1`（`12 B` 连续切片） |
| **C++ 边界** | 全量核心 | `nanobind` 全量绑定 | N-API / WASM 仅做 MIDI/ABC 读写与合成（`EventColumns`） | `cgo` / C99 仅做 MIDI/ABC 读写与合成（`SymusicCScore`） |
| **异步渲染** | 同步 + `std::stop_token` | 释放 Global Interpreter Lock (GIL) | Native: `napi_create_async_work`；WASM: Worker + `AbortSignal` | 块边界原子轮询 `const uint8_t* cancel_flag` |
| **错误处理** | C++ 异常 | Python 标准异常子类 | JS `Error` + `err.code`（`PARSE`/`RANGE`/`Synthesizer DISPOSED`/`ABORT_ERR`） | `int32_t` 状态码 + `symusic_error_t*`（不用 Thread-Local Storage, TLS） |

### JS / TS 示例（Node · Bun · WASM，0.8+）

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

// 2. MIDI 文件读写与 FluidSynth 合成（由宿主读字节：Node/Bun 用 fs，浏览器用 fetch）
const sm = await init();
const loaded = sm.fromMidi(await readFile("piece.mid"), { strict: false });
loaded.tracks[0].notes[0].pitch += 1;
await writeFile("out.mid", sm.toMidi(loaded));

using synth = new sm.Synthesizer(await readFile(await downloadSoundfont()), { sampleRate: rate });
const audio = await synth.render(score, { sampleFrames: 30 * rate }); // 精确 30 s
await writeFile("music.wav", audio.toWav());
```

<DetailBox title="JS 打包加载、稳定错误码与 Wasm 3.0 GC 细节">

- **打包与加载**：单一纯 ECMAScript Modules (ESM) 包 `symusic`，通过 `optionalDependencies` 分发预编译 N-API `.node`（含 `linux-x64-musl` / `linux-arm64-musl`）并附 MIT WASM 回退。`Score`/`Track`/事件同步可用；`await init({ backend: "auto" | "native" | "wasm" })` 按需加载引擎（同进程支持双后端并存，`sm.capabilities` 报告能力）；浮点时间通过 `Math.fround` 对齐 `f32`。
- **稳定错误码**：`TYPE`（`TypeError`）、`RANGE` / `OVERFLOW`（`RangeError`）、`PARSE`（`SyntaxError`）、`IO` / `UNSUPPORTED` / 合成器 `DISPOSED`（`Error`）、`ABORT_ERR`（`DOMException`）。
- **Wasm 3.0 GC 与线性内存**：C++20 核心运行在线性内存里，WasmGC 的 `struct`/`array` 堆不可被 C++ 指针寻址，也没有终结器释放 `shared_ptr` 引用计数。TS 与 Go 侧原生实现的 `Score`/`Track` 简单操作在持续集成（Continuous Integration, CI）中由共享 `conformance/` 测试集锁死与 C++ Core 一致。
- **列式数组互通**：JS `toColumns()` / `EventList.fromColumns(...)` 对称 Python 的 `to_numpy()` / `from_numpy()`。

</DetailBox>

### C99 引擎函数库与 Go `cgo` 边界（`bindings/c/`，0.8+）

与 0.7 的数据头文件 `c_score_abi.h` 分层配合：`libsymusic_c` 直接收发 `SymusicCScore`（不设多余的 `symusic_score_t*` 不透明句柄，唯一句柄仅 `symusic_synthesizer_t`），专供 Go `cgo` / Rust / C 调用 MIDI/ABC 编解码与 FluidSynth 合成，并可通过 Python `PyCapsule("symusic._C_API")` / Node `napi_external` 导出同一张 `const SymusicCApiV1*` 函数表。全入口拦截 C++ 异常，字符串与路径按 `(const char*, size_t)` UTF-8 传递并拒绝内嵌 NUL。

<DetailBox title="查看完整 C99 引擎库声明：bindings/c/include/symusic_c.h（0.8+，符合仓库 clang-format）">

```c
#include <symusic/c_score_abi.h>

/* Synthesizer 是唯一不透明句柄；Score 全程直接按 SymusicCScore 传值/交换 */
typedef struct symusic_synthesizer symusic_synthesizer_t;

/* 固定 int32_t 状态码（与 C++ 异常分类一一对应） */
#define SYMUSIC_OK 0
#define SYMUSIC_INVALID_ARGUMENT 1
#define SYMUSIC_PARSE_ERROR 2
#define SYMUSIC_OVERFLOW 3
#define SYMUSIC_OUT_OF_RANGE 4
#define SYMUSIC_IO_ERROR 5
#define SYMUSIC_CANCELLED 6
#define SYMUSIC_RUNTIME_ERROR 7
#define SYMUSIC_BAD_ALLOC 8
#define SYMUSIC_UNKNOWN_ERROR 9

typedef struct {
    int32_t     code;
    int32_t     sys_errno;   /* 仅 IO_ERROR 时非 0 */
    const char* message;     /* UTF-8，由 symusic_error_clear 释放 */
    uint64_t    byte_offset; /* 可选解析字节偏移 */
} symusic_error_t;

typedef struct {
    size_t  size;   /* 调用方填 sizeof(*opts)；新版库对旧版缺失字段填默认值 */
    uint8_t strict; /* 1: 拒绝 >127 通道数据字节；0: 截断到 127 */
} symusic_midi_read_options_t;

typedef struct {
    size_t      size;          /* 调用方填 sizeof(*settings) */
    int32_t     sample_rate;   /* 8000..96000 Hz，默认 44100 */
    int32_t     polyphony;     /* 1..65535，默认 256 */
    double      gain;          /* 0.0..10.0，默认 0.2 */
    int32_t     interpolation; /* FluidSynth 2.6 fluid_interp 编码，默认 4 */
    uint8_t     reverb;
    uint8_t     chorus;
    int32_t     cpu_cores;    /* 1..256，默认 1 */
    const char* library_path; /* 可选 UTF-8 绝对路径；NULL 走同目录 -> 系统库 */
    size_t      library_path_len;
} symusic_synth_settings_t;

typedef struct {
    size_t         size;
    uint8_t        channels; /* 1 (Mono) 或 2 (Stereo) */
    uint8_t        has_frames;
    size_t         sample_frames;
    double         tail_seconds;
    const uint8_t* cancel_flag; /* 可选；渲染块边界原子轮询 */
} symusic_render_options_t;

typedef struct {
    float*   samples; /* 交错帧 (sample_frames * channels) */
    size_t   sample_frames;
    uint32_t channels; /* 1 或 2 */
    int32_t  sample_rate;
} symusic_audio_buffer_t;

uint32_t symusic_abi_version(void);
int32_t  symusic_has_feature(const char* name, size_t name_len);
void     symusic_error_clear(symusic_error_t* err);

/* MIDI / ABC 编解码：直接收发 SymusicCScore（调用方用 out_score->release 释放） */
int32_t symusic_from_midi(
    const uint8_t*                     data,
    size_t                             len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
int32_t symusic_read_midi(
    const char*                        path,
    size_t                             path_len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
int32_t symusic_to_midi(
    const SymusicCScore* score, uint8_t** out_data, size_t* out_len, symusic_error_t* err
);
int32_t symusic_write_midi(
    const SymusicCScore* score, const char* path, size_t path_len, symusic_error_t* err
);
int32_t symusic_from_abc(
    const char* text, size_t len, uint8_t strict, SymusicCScore* out_score, symusic_error_t* err
);
int32_t symusic_to_abc(
    const SymusicCScore* score, char** out_text, size_t* out_len, symusic_error_t* err
);

/* FluidSynth 合成与无依赖 WAV 编码 */
int32_t symusic_synthesizer_new(
    const char*                     sf_path,
    size_t                          sf_path_len,
    const symusic_synth_settings_t* settings,
    symusic_synthesizer_t**         out_synth,
    symusic_error_t*                err
);
int32_t symusic_synthesizer_from_bytes(
    const uint8_t*                  sf_data,
    size_t                          sf_len,
    const symusic_synth_settings_t* settings,
    symusic_synthesizer_t**         out_synth,
    symusic_error_t*                err
);
int32_t symusic_synthesizer_render(
    const symusic_synthesizer_t*    synth,
    const SymusicCScore*            score,
    const symusic_render_options_t* opts,
    symusic_audio_buffer_t*         out_audio,
    symusic_error_t*                err
);
int32_t symusic_to_wav(
    const symusic_audio_buffer_t* audio,
    uint8_t                       encoding,
    uint8_t**                     out_data,
    size_t*                       out_len,
    symusic_error_t*              err
);

void symusic_synthesizer_free(symusic_synthesizer_t* synth);
void symusic_audio_free(symusic_audio_buffer_t* audio);
void symusic_bytes_free(uint8_t* ptr);
void symusic_string_free(char* ptr);
```

</DetailBox>

</template>
</TabGroup>
