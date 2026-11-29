---
title: 总览
---

<TrackBanner
  version="0.7 → 1.0"
  versionTone="green"
  title="symusic 0.7 设计提案"
  summary="1.0 前最后一次破坏性重构：公开 C++20 头文件改为纯标准库，Python 容器独立为 anchorvec，Standard MIDI File (SMF) 解析改为零分配 minimidi，并为 0.8+ 多语言绑定与命令行工具（CLI）预留清晰边界。"
/>

<SystemSvg />

<div class="rev-strip">
  <span><strong>依赖与许可隔离：</strong>FluidSynth 2.6+（Lesser General Public License, LGPL）运行时动态加载；<code>abcmidi</code>（GNU General Public License v2, GPLv2）走外部子进程；Go 经 <code>cgo</code>（Go 调用 C 接口）接入 C99 二进制接口（Application Binary Interface, ABI）；公开头文件移除第三方依赖以消除 One Definition Rule (ODR，单一定义规则) 冲突。</span>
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
| **Python API** | `0.7 → 1.x` 兼容 | 无 `FutureWarning` 的代码持续可用；4 组（5 条）旧写法在 0.7 告警，0.8 移除 |
| **C++20 源码** | `0.7 → 1.x` 可编译 | 限 `include/symusic/`（不含 `detail/`）；不承诺 C++ 二进制 ABI 稳定 |
| **C99 交换协议** | `0.7 → 1.x` 兼容 | 零依赖 `c_score_abi.h`（`SymusicCScore` v1 + `PyCapsule("symusic_c_score")`），供第三方 C/C++/Rust/CUDA 扩展零耦合互通 |
| **跨语言规则** | 纳入正式契约 | 舍入、排序键、`clip`、MIDI 往返与渲染规则在各端保持一致 |
| **数据交换** | 跨版本用 MIDI | Python `pickle` 私有二进制快照（`SYMZ v3` 格式，取代旧版 `zpp_bits`）仅限同版本读写 |

<DetailBox title="四波零冲突推进路线（Pull Request #129–#134）与单一权威文档矩阵">

| 阶段 | 交付范围 |
|---|---|
| **Wave 1** | 合并核心 PR 栈 `#129–#134`（核心安全、ABC 子进程、核心重构、FluidSynth、绑定重写、0.7 API），并在打 `v0.1.0` / `v0.10.0` 标签前用真实下游验证未发布版 `anchorvec` 与 `minimidi`（Tier-1 + Tier-2）。 |
| **Wave 2** | 锁定 `anchorvec v0.1.0` 与 `minimidi v0.10.0`；补齐全部 0.7 Python 与 C++20 终稿接口（`EventList[Note[Tick]]`、单参 `Score<T>` / `Track<T>`、`from_*`/`read_*` 拆分、跨语言 `c_score_abi.h` 与内联公式/`PyCapsule`、`SYMZ v3`、`RenderOptions`、7 处头文件缺陷修复、4 组过渡告警）。 |
| **Wave 3** | 将 MIDI 线层解析、`{fmt}` 与 `*_impl.h` 移入 `src/`（`minimidi` 与 `fmt` 改 `PRIVATE`、纯标准库 `include/symusic/`、删 `vendor/` 与 `zpp_bits`），拆分 `SYMUSIC_ENABLE_SYNTH` / `SYMUSIC_BUILD_FLUIDSYNTH`，CMake `3.21+` 4 级依赖与 4 项下游消费测试。 |
| **Wave 4** | 无行为变更迁移目录至 `bindings/python/` 与 `extras/`；落地 `assets/soundfonts.json`、`conformance/semantics.md`（配共享测试夹具）与 `docs/README.md`。 |
| **0.8+ 延后项** | Node/Bun/WebAssembly (WASM) JS 包与 CLI、C99 算法库（`bindings/c/` + 可选 `SymusicCApiV1` 函数表）与 Go (`bindings/go`)、Python `symusic.midi` 包装层、MusicXML (`symusic::musicxml`)、浏览器 `fluidsynth.wasm`、自由线程（无 Global Interpreter Lock, GIL）Python `3.13t`/`3.14t`。 |

| 职责（`tessera-order` 单一权威规则） | 唯一归属文档 |
|---|---|
| 公开 API 与跨绑定语义不变量 | `conformance/semantics.md` |
| 模块边界与存储设计 | `docs/design/architecture.md` |
| 基准数据与失败实验记录 | `docs/design/evidence.md` |
| 构建、持续集成（Continuous Integration, CI）、Sanitizer 与消费测试 | `docs/development/ci.md` & `RELEASING.md` |
| 计划内债务与后续事项 | `ROADMAP.md` |
| 代理路由与审查守则 | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
