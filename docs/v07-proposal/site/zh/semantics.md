---
title: 共享规则
---

<TrackBanner
  track="Shared Rules"
  version="全绑定一致"
  versionTone="blue"
  title="跨语言共享规则"
  summary="时间换算、clip、数值校验、钢琴卷帘、MIDI 往返与 FluidSynth 渲染规则在 C++、Python、JavaScript / WebAssembly (WASM)、C99 / Go 中完全一致。"
/>

<TabGroup
  :tabs="[
    { id: 'time',    label: '时间精度 · 换算 · clip' },
    { id: 'midi',    label: 'MIDI 往返 · 音色回退 · 渲染' },
    { id: 'domains', label: '数值 · 钢琴卷帘与拷贝' }
  ]"
>

<template #time>

<ClipTimeline />

| 规则 | 0.7 契约 |
|---|---|
| **`clip(start, end, head, tail)`** | 半开区间 `[start, end)`（默认 `head="drop"`, `tail="keep"`）；擦边音符丢弃；`start == end` 全空；`start > end` 抛 `ValueError`。保留所有轨；Tempo / TimeSignature / KeySignature 覆盖 `[t0, t1)` 并在 `t0` 补入生效状态（同时间取末条）；控制器按 `[start, end)` 筛选。 |
| **`f32` 存储 vs `f64` 中间运算** | `Second` 在 60 s / 3600 s 间距为 `3.8 µs` / `244 µs`（`0.18` / `11.7` 帧 @ 48 kHz）。速度表与 `render()` 全程 `f64` 计算，MIDI 解析用 `u64` 累加。 |
| **`to()` / `resample()`** | 音符起止两端分别映射再求差，最后应用 `min_duration`；转 `Tick` 远离零四舍五入；`resample(tpq)`（`tpq` = ticks per quarter，每四分音符 tick 数）一步直达。首条速度前默认 `120 QPM`（quarters per minute，每分钟四分音符数）；改 `Second` 乐谱速度不移动秒坐标。 |
| **`adjust_time(orig, target)`** | 等长 `>= 2`、严格递增有限锚点；音符起止均在区间内才保留；`target[0]` 继承起始速度与拍调号。 |
| **稳定排序键** | `Note = (time, duration, pitch, velocity)` · **`ControlChange = time`**（保留同 tick Control Change 64 (CC64) 延音 / Bank Select / Registered Parameter Number (RPN) 顺序）· `Track = (is_drum, program, name, note_count)`。 |
| **起止边界与判空** | `start()` / `end()` 忽略空轨，无事件返回 `0`；`Score.is_empty()` 忽略空轨；`Note.is_silent()` 为 `duration == 0 \|\| velocity == 0`。 |

</template>

<template #midi>

<MidiSynthSvg />

| 环节 | 0.7 契约 |
|---|---|
| **MIDI 导出 (`to_midi`)** | 校验 `tpq 1..32767`、`mspq`（microseconds per quarter，每四分音符微秒数）`<= 16,777,215`、无负时间；跳过 `is_silent()` 音符与空轨。鼓轨用通道 `9`，非空旋律轨轮转 `0..8, 10..15` 超 15 轨回绕不抛错；内部拷贝后稳定排序。 |
| **MIDI 导入与往返** | 按 `(channel, pitch)` 先进先出（First-In First-Out, FIFO）跨 Program Change 配对；按 `(channel, program)` 拆轨并保留纯控制器轨（Bank Select 不拆轨）。某通道首个音符（或带显式 `FF 20` MIDI Channel Prefix 的歌词）之前到达的控制器/Bank Select 会先暂存，若后续出现初始 `Program Change` 则归属到该 `(channel, program)` 轨（无论后续有无音符，确保 `Track(program=40, controls=[CC0=8 at 0])` 精确往返）；无通道前缀的 SMF `FF 05` 歌词走轨级归属且**绝不**隐式刷新其他通道的暂存控制器；跨 Program Change 的 `CC64` 延音释放既有行为保持不变；Society of Motion Picture and Television Engineers (SMPTE) 时间码抛 `ParseError`。精确往返充要条件：各轨非空且无同音高外长内短嵌套重叠。 |
| **通用 `Synthesizer` / `RenderOptions` 契约** | 适用于全部后端：支持任意 `Score` 时间单位（`f64` 速度表换算），输出 `f32` `(sample_frames, channels)`（默认立体声；单声道取左右均值），跳过 `is_silent()` 音符，拒绝负时间（`ValueError`）。默认 `ceil((end_sec + tail_seconds) * sample_rate)` 帧；`sample_frames = N` 精确输出 `N` 帧（忽略 `tail_seconds`）。每次从全新状态开始，支持 `stop_token` / `AbortSignal`；`clip` 后渲染不等价于切全曲音频；跨平台 Pulse-Code Modulation (PCM) 按容差比对。 |
| **后端专属渲染契约（`packages/*`）** | **`FluidSynth`（`packages/symusic-fluidsynth/`，LGPL）**：每轨独占合成通道（`<= 256` 条含音符轨道），完整调度音符、控制器（`CC64`、`Program Change` 前的 Bank Select）与弯音；旋律轨按 `CC0` 选库并依 `(bank, program) → (0, program) → (0, 0)` 回退，鼓轨锁死打击乐库 `128`（回退 `(128, 0)`）；默认块长 `B = 64` 帧（`1.33 ms @ 48 kHz`，`on = B * ceil(frame / B)`，`off = max(B * ceil(end / B), on + B)`）；未抬 `CC64` 在 `tail_seconds` 内衰减。**`PrestoSynth`（`packages/prestosynth/`，MIT）**：轻量高速纯音符与音色选择渲染器（不调度任意 CC、`CC64` 延音或弯音）。 |
| **WAV 编码** | 校验声道数 (`1\|2`)、采样率 (`>0`)、无 NaN/Inf；`pcm16`（16-bit PCM，默认）截断 `[-1, 1]` 乘 `32767` 就近舍入；`float32` 原样小端写出；超 4 GiB 抛 `OverflowError`。 |

</template>

<template #domains>

| 规则 | 0.7 跨绑定契约 |
|---|---|
| **数值输入（`Tick`）** | C++ 接受 `i64` 输入，Python 接受实现 `__index__` 的整数，并拒绝浮点数和布尔值。JS 接受整数值的 `number`，`1` 和 `1.0` 是同一个值。三者都要求结果在 `i32` 范围内。JS 在缩窄类型前校验，小数报 `TYPE`，超范围的整数报 `OVERFLOW`。 |
| **数值输入（`Quarter` / `Second`）** | 接收有限 `f64` 并舍入为存储 `f32`（JS 用 `Math.fround`）；拒绝 `NaN` / `±Inf`（`ValueError`），有限值超出 `f32` 抛 `OverflowError`。 |
| **平移（`shift_*`）** | `shift_time` 对每个可达事件仅平移一次；`shift_pitch` / `shift_velocity` 对每个可达 `Note`（含鼓轨）仅平移一次；任意越界或溢出均原子回滚。 |
| **钢琴卷帘（仅 `Tick`）** | `Track` 轴序 `(mode, pitch, time)`、`Score` 轴序 `(mode, track, pitch, time)`；半开音域 `pitch_range = [low, high)`，时间长度 `end() + 1`。跳过 `velocity == 0` 音符，零时长音符标记 `onset` 与 `offset`；重叠按列表顺序覆盖（`encode_velocity` 写力度否则写 `1`）；体量溢出抛 `OverflowError`。 |
| **拷贝与引用语义** | 深拷贝（Python `copy()`、JS `clone()`、C++ 拷贝构造、Go 值拷贝）完全独立；返回型变换（`clip` / `adjust_time` / `to` / `resample`）总是构造新对象。引用语义绑定（Python `pyvec v0.2`、JS 原生对象引用）在 `sort`/`insert`/`del` 后保持元素身份；值语义绑定（C++、Go、C Application Binary Interface (ABI)）按值拷贝。 |

</template>
</TabGroup>
