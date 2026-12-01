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
| **`f32` 存储 vs `f64` 中间运算** | `Second` 在 60 s / 3600 s 间距为 `3.8 µs` / `244 µs`（`0.18` / `11.7` 帧 @ 48 kHz）。速度表运算使用 `f64`。渲染直接用 `f64` 将 `Tick` 时间映射到采样帧，不经过 `f32` 秒。MIDI 解析用 `u64` 累加。 |
| **`to()` / `resample()`** | 音符起止两端分别映射再求差，最后应用 `min_duration`；转 `Tick` 远离零四舍五入；`resample(tpq)`（`tpq` = ticks per quarter，每四分音符 tick 数）一步直达。各单位的时间 `0` 均映射到 `0`，其余时间从零点向外积分速度表。首条速度前默认 `120 QPM`（quarters per minute，每分钟四分音符数）；改 `Second` 乐谱速度不移动秒坐标。 |
| **`adjust_time(orig, target)`** | 等长 `>= 2`、严格递增有限锚点；音符起止均在区间内才保留；`target[0]` 继承起始速度与拍调号。 |
| **稳定排序键** | `Note = (time, duration, pitch, velocity)` · **`ControlChange = time`**（保留同 tick Control Change 64 (CC64) 延音 / Bank Select / Registered Parameter Number (RPN) 顺序）· `Track = (is_drum, program, name, note_count)`，其中字符串在 C++ / Python / JS 统一按 Unicode 码点序比较。 |
| **`beats()` / `downbeats()`** | 半开区间 `[start, end())` 全程 `f64` 四分音符计算（Python 返回 1-D `np.ndarray`，C++ 返回 `vec<unit>`）；浮点单位（`Quarter`/`Second`）在生效拍号查找、同刻拍号去重、拍号切换吸附与上界判定均采用 `1e-4` 四分音符容差（`Tick` 精确 `0` 容差）；同刻分组将每条 `TimeSignature` 与组内首条比较，容差不累积；首条拍号前默认 `4/4`（同时间取末条）；`num % 3 == 0 && num != 3` 走复拍子（步长 `12 / den`、`num / 3` 拍/小节），否则单拍子（`4 / den`、`num` 拍/小节）；遇新拍号吸附到 `t_ts` 并重置小节相位。 |
| **起止边界与判空** | `start()` / `end()` 忽略空轨，无事件返回 `0`；`Track::end` 和 `ops::end` 对负浮点时间戳使用 `std::numeric_limits<f32>::lowest()`；`Score.is_empty()` 忽略空轨；`Note.is_silent()` 为 `duration == 0 \|\| velocity == 0`。 |

</template>

<template #midi>

<MidiSynthSvg />

| 环节 | 0.7 契约 |
|---|---|
| **MIDI 导出 (`to_midi`)** | 校验 `tpq 1..32767`、`mspq`（microseconds per quarter，每四分音符微秒数）`<= 16,777,215`、无负时间（`ValueError`），以及 `Note.end()` `i32` 溢出、delta 与 Meta/SysEx VLQ `>= 2^28`、`ntrks > 65535`（`uint16`）与单轨 `MTrk > UINT32_MAX`（`OverflowError`）；跳过 `is_silent()` 音符、文本为空的歌词和标记，以及无可导出事件的轨道（可导出事件包括非静默音符、控制器、弯音或非空歌词；空乐谱写出含 `EndOfTrack` 的元信息轨 Track 0）。鼓轨用通道 `9`，非空旋律轨轮转 `0..8, 10..15` 超 15 轨回绕不抛错；同 tick 确定性顺序（元信息轨：`TimeSig → KeySig → Tempo → Marker`；乐器轨：`Name (t=0) → Lyric → BankSelect → PC → CC → PitchBend → NoteOff → NoteOn`）。 |
| **MIDI 导入与往返** | 按 `(channel, pitch)` 先进先出（First-In First-Out, FIFO）跨 Program Change 配对；按 `(channel, program)` 拆轨（Bank Select 不拆轨）。只有控制器或弯音而无音符的组仍生成轨道。同一 MIDI 轨拆出的轨道按 `(channel, program)` 升序排列，均沿用其轨名（`FF 03`）；MIDI 轨保持文件顺序。遵循标准 MIDI 1.0 语义：紧邻 `Program Change` 同 tick 到达的 `CC0`/`CC32` 归属目标 `(channel, program)` 组；无论前面是否有 `FF 20` MIDI 通道前缀，歌词均按 MIDI 轨收集，且不影响通道控制状态。轨道结束时，歌词归到首个音符出现最早的 `(channel, program)` 组（无音符则归到首个 `Program Change` 组，否则归到 `(0, 0)`）。解码后文本为空的歌词与标记在导入时跳过。从 `CC64 >= 64` 按下起至 `CC64 < 64` 抬起为止，该通道收到的所有 `CC64`（含抬起）均归到接收按下事件的组，即使期间发生 Program Change。其余控制器和弯音跟随通道当前组；各 MIDI 轨的速度、拍号、调号和标记（`FF 06`）进入乐谱对应列表，并按时间稳定排序。其余 Meta 事件及所有 SysEx 事件丢弃。有效 UTF-8（含开头的 `U+FEFF`）原样保留；无效 UTF-8 按 **WHATWG 最大子串规则**替换为 `U+FFFD`。delta 后的首字节决定消息格式：大于 127 为状态字节，否则开始一条 running-status 消息。`overflow` 仅适用于其余通道数据字节；非法元事件（`SetTempo(0)`、`TimeSig(0)`/`dd>=8`、非法 `KeySig`）、**SMF Format 2 与 SMPTE 无论 `overflow` 取值均抛 `ParseError`**。排序后的往返结果保留源乐谱，但移除静默音符以及文本为空的歌词和标记，前提是各轨至少有一个可导出事件、无同音高外长内短嵌套重叠，且同 tick Bank Select 位于非 Bank Select 控制器之前。 |
| **通用 `Synthesizer` / `RenderOptions` 契约** | 适用于全部后端：支持任意 `Score` 时间单位（`f64` 速度表换算），输出 `f32` `(sample_frames, channels)`（默认立体声；单声道取左右均值），跳过 `is_silent()` 音符，拒绝负时间（`ValueError`）。`sample_frames = N` 时精确输出 `N` 帧：第 `N` 帧及之后的事件不发声，仍在响的音符在第 `N` 帧直接截断，忽略 `tail_seconds`，空乐谱输出 `N` 帧静音。不传 `sample_frames` 时由后端决定长度，并在其最后一个调度事件之后再渲染 `tail_seconds`。每次从全新合成器状态开始，因此只要 `score` 未被修改，同一合成器即可安全并发渲染；`clip` 后渲染不等价于切全曲音频；跨平台输出不保证逐位一致。 |
| **后端专属渲染契约（`packages/*`）** | **`FluidSynth`（`packages/symusic-fluidsynth/`，LGPL）**：每轨独占合成通道（`<= 256` 条含音符轨道），完整调度音符、控制器（`CC64`、`Program Change` 前的 Bank Select）与弯音并复用 MIDI 导出的乐器轨同刻顺序（`BankSelect → PC → CC → PitchBend → NoteOff → NoteOn`）；旋律轨按 `CC0` 选库并依 `(bank, program) → (0, program) → (0, 0)` 回退，鼓轨锁死打击乐库 `128`（回退 `(128, 0)`）；默认块长 `B = 64` 帧（`1.33 ms @ 48 kHz`，`on = B * ceil(frame / B)`，`off = max(B * ceil(end / B), on + B)`）；未抬 `CC64` 在 `tail_seconds` 内衰减。 |
| **WAV 编码** | 校验声道数 (`1\|2`)、采样率 (`>0`)、无 NaN/Inf；`pcm16`（16-bit PCM，默认）截断 `[-1, 1]` 后**提升至 `f64` 缩放**（`double(clamp) * 32767.0`）再**按远离零半舍五入**到 `i16`；`float32` 原样小端写出；超 4 GiB 抛 `OverflowError`。 |

</template>

<template #domains>

| 规则 | 0.7 跨绑定契约 |
|---|---|
| **数值输入（`Tick` 与音乐整数）** | C++ 采用原生宽 `i64` 入参（收窄前运行时校验范围，隐式转换告警遵循 `-Wconversion` 惯例）；Python 在**全部**整数字段接受 `__index__` 整数并拒绝浮点与 `bool`；JS 接受整数值 `number`。`Tick` 超 `i32` 抛 `OverflowError`，音乐整数超范围统一抛 `ValueError`。 |
| **数值输入（`Quarter` / `Second`）** | 接收有限 `f64`（Python 拒绝 `bool`）并舍入为存储 `f32`（JS 用 `Math.fround`）；拒绝 `NaN` / `±Inf`（`ValueError`），有限值超出 `f32` 抛 `OverflowError`。 |
| **平移（`shift_*`）** | `shift_time` 对每个唯一可达事件句柄仅平移一次；`shift_pitch` / `shift_velocity` 对每个唯一可达 `Note`（含鼓轨）仅平移一次；任意越界或溢出均原子回滚。 |
| **钢琴卷帘（仅 `Tick`）** | `Track` 轴序 `(mode, pitch, time)`、`Score` 轴序 `(mode, track, pitch, time)`；半开音域 `pitch_range = [low, high)`。先对**全部**音符校验负时间/负时长（`ValueError`），时间长度按音域内 `velocity > 0` 音符的 **`last_note_end + 1`** 计（忽略晚到非音符事件；无符合音符时为 `1` 帧全零）。跳过 `velocity == 0` 音符，零时长音符标记 `onset` 与 `offset`；重叠按列表顺序覆盖（`encode_velocity` 写力度否则写 `1`）；体量溢出抛 `OverflowError`。 |
| **拷贝、别名与 `SYMZ v2`** | 计数/渲染/MIDI/C ABI 按槽位执行（MIDI 与 C ABI 主动丢弃别名）；`shift_*` 按唯一句柄一次；`sort()` 按唯一底层容器一次；`filtered()`/`filter()` 共享选中句柄；`copy.deepcopy()`/`score.copy()` 脱离源且保留内部别名；`clip`/`adjust_time`/`to`/`resample` 返回全新无共享值；`SYMZ v2` pickle（`bindings/python/` 私有 `zpp_bits`）仅承诺同版本兼容；头部记录模式版本 `2`，`__setstate__` 对其他模式版本抛出 `ValueError`。 |

</template>
</TabGroup>
