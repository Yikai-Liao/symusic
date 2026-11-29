---
title: 总览
---

<TrackBanner
  version="0.7 → 1.0"
  versionTone="green"
  title="symusic 0.7 设计提案"
  summary="1.0 前最后一次破坏性重构：公开 C++20 头文件改为纯标准库，重写后的 pyvec v0.2 隔离于 Python 绑定，Standard MIDI File (SMF) 解析改为零分配 minimidi，并统一三仓工程/CMake/CI 规范，为 0.8+ 多语言绑定与命令行工具（CLI）预留清晰边界。"
/>

<div class="rev-strip">
  <span><strong>头文件与规范直达：</strong><a href="/zh/headers.html">头文件、目录、CMake 与工程规范 →</a>（<a href="/zh/headers.html#meta-standards">统一元规范与 CLI/CI</a> · <a href="/zh/headers.html#cmake-options">三仓 CMake 入参</a> · <a href="/zh/headers.html#layout-symusic">仓库目录变更</a> · <a href="/zh/headers.html#symusic-score">C++ 头文件</a> · <a href="/zh/headers.html#symusic-c-abi">C99 ABI</a>）</span>
</div>

<SystemSvg />

<div class="rev-strip">
  <span><strong>100% 纯 MIT 核心与 <code>packages/</code> 分包：</strong>所有语言的核心 <code>symusic</code> 发行包均零 GPL、零 LGPL、零 <code>dlopen</code>、零 <code>Threads</code>；合成器后端（<code>packages/symusic-fluidsynth/</code> LGPL、<code>packages/prestosynth/</code> MIT）与 ABC（<code>packages/symusic-abc/</code> GPL）经 <code>c_score_abi.h</code> 独立打包，按需 <code>pip install "symusic[fluidsynth|prestosynth|abc]"</code>，且<strong>不在核心 0.7 稳定承诺内</strong>。</span>
</div>

## 五个模块

<ModuleIndex />

## 不变的前提与兼容承诺

<div class="rev-strip">
  <span><strong>32-bit 事件存储不变：</strong><code>Note&lt;Tick&gt;</code> 维持 12 字节，仅参数入口扩至 <code>int64_t</code> / <code>double</code>，速度表换算用 <code>double</code>。</span>
  <span><strong>模型范围不变：</strong>仅处理 MIDI 1.0 演奏事件，不包含小节、声部、连音线等记谱排版。</span>
</div>

| 接口面 | 兼容承诺 | 说明 |
|---|---|---|
| **核心 Python API** | `0.7 → 1.x` 兼容 | 主包 `symusic` 无 `FutureWarning` 的代码持续可用；4 组（5 条）旧写法在 0.7 告警，0.8 移除 |
| **核心 C++20 源码** | `0.7 → 1.x` 可编译 | 限 `include/symusic/`（不含 `detail/`）；不承诺 C++ 二进制 ABI 稳定 |
| **C99 交换协议** | `0.7 → 1.x` 兼容 | 零依赖 `c_score_abi.h`（`SymusicCScore` v1 + `Score.from_c_score()` / `PyCapsule("symusic_c_score")`），供 `packages/*` 与第三方扩展零耦合互通 |
| **独立分包 `packages/*`** | **不纳入核心稳定承诺** | `symusic-fluidsynth`（LGPL）、`prestosynth`（MIT）、`symusic-abc`（GPL）各自独立演进，1.0 前允许破坏性变更 |
| **跨语言规则** | 纳入正式契约 | 舍入、排序键、`clip`、MIDI 往返与 WAV/渲染规则在各端保持一致 |
| **数据交换** | 跨版本用 MIDI | Python `pickle` 私有二进制快照（`SYMZ v3` 格式，取代旧版 `zpp_bits`）仅限同版本读写 |

<DetailBox title="四波零冲突推进路线（Pull Request #129–#134）与单一权威文档矩阵">

| 阶段 | 交付范围 |
|---|---|
| **Wave 1** | 合并核心 PR 栈 `#129–#134`（核心安全、ABC 子进程、核心重构、FluidSynth、绑定重写、0.7 API），并在打 `v0.2.0` / `v0.10.0` 标签前用真实下游验证未发布版 `pyvec v0.2` 与 `minimidi v0.10`（单头文件：`MidiFileReader`/`MidiFileWriter` + Arena `MidiFile`）。 |
| **Wave 2** | 锁定 `pyvec v0.2.0` 与 `minimidi v0.10.0`；将合成器后端与 ABC 分别独立打包至 `packages/{symusic-fluidsynth,prestosynth,symusic-abc}/`（`from symusic import FluidSynth, PrestoSynth` 与 `Score.*_abc` 懒加载，走 `c_score_abi.h`）；补齐全部 0.7 纯 MIT 核心 Python 与 C++20 终稿接口（`EventList[Note[Tick]]`、单参 `Score<T>` / `Track<T>`、`from_*`/`read_*`、`c_score_abi.h` + `Score.from_c_score`、`SYMZ v3`、`AudioBuffer`/`RenderOptions`/`Synthesizer` `Protocol`、7 处头文件缺陷修复、4 组过渡告警）。 |
| **Wave 3** | 将 MIDI 线层解析、`{fmt}` 与 `*_impl.h` 移入 `src/`（`minimidi` 与 `fmt` 改 `PRIVATE`、纯标准库 `include/symusic/`、删 `vendor/` 与 `zpp_bits`），落地极简 7 入参纯 MIT 核心 CMake（`SYMUSIC_BUILD_*` / `SYMUSIC_INSTALL` / `SYMUSIC_PYTHON_STUB`）与 `CMakePresets.json`，CMake `3.21+` 4 级依赖与 4 项下游消费测试。 |
| **Wave 4** | 无行为变更迁移目录至 `bindings/python/` 与 `packages/`；落地 `tools/check.py` + `prek` + CI 自动化门禁、`assets/soundfonts.json`、`conformance/semantics.md`（配共享测试夹具）与 `docs/README.md`。 |
| **0.8+ 延后项** | Node.js、Bun 和浏览器共用的 TypeScript/Wasm 包及 Node.js、Bun 的 CLI、C99 算法库（`bindings/c/` + 可选 `SymusicCApiV1` 函数表）与 Go (`bindings/go`)、Python `symusic.midi` 包装层、MusicXML (`symusic::musicxml`)、可选的 FluidSynth Wasm 渲染器、自由线程（无 Global Interpreter Lock, GIL）Python `3.13t`/`3.14t`。 |

| 职责（`tessera-order` 单一权威规则） | 唯一归属文档 |
|---|---|
| 公开 API 与跨绑定语义不变量 | `conformance/semantics.md` |
| 模块边界与存储设计 | `docs/design/architecture.md` |
| 基准数据与失败实验记录 | `docs/design/evidence.md` |
| 构建、持续集成（Continuous Integration, CI）、Sanitizer 与消费测试 | `docs/development/ci.md` & `RELEASING.md` |
| 计划内债务与后续事项 | `ROADMAP.md` |
| 代理路由与审查守则 | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
