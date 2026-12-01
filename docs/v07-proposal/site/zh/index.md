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
  <span><strong>纯 MIT 静态核心与 <code>packages/</code> 分包：</strong>所有语言的核心 <code>symusic</code> 发行包均零 GPL、零 LGPL、零 <code>dlopen</code>、零 <code>Threads</code>；FluidSynth（<code>packages/symusic-fluidsynth/</code> LGPL）与 ABC（<code>packages/symusic-abc/</code> GPL）经 <code>c_score_abi.h</code> 或 MIDI 字节独立打包，按需 <code>pip install "symusic[fluidsynth|abc]"</code>，且<strong>不在核心 0.7 稳定承诺内</strong>（0.6 内置 <code>prestosynth</code> 从 <code>symusic</code> 移除）。</span>
</div>

## 五个模块

<ModuleIndex />

## 不变的前提与兼容承诺

<div class="rev-strip">
  <span><strong>32-bit 事件存储不变：</strong><code>Note&lt;Tick&gt;</code> 维持 12 字节，仅参数入口扩至 <code>int64_t</code> / <code>double</code>，速度表换算用 <code>double</code>。</span>
  <span><strong>模型范围不变：</strong>仅处理 MIDI 1.0 演奏事件，不包含小节、声部、连音线等记谱排版。</span>
</div>

| 接口面 | 兼容承诺（0.7.0 冻结后生效） | 说明 |
|---|---|---|
| **核心 Python API** | `0.7 → 1.x` 兼容 | 主包 `symusic` 无 `FutureWarning` 的代码持续可用；5 条 0.6 旧写法在 0.7 告警，在 1.0 之前的 0.8 移除（拼写错误的 `ent_time()` 在 0.7 直接删除） |
| **核心 C++20 源码** | `0.7 → 1.x` 可编译 | 限 `include/symusic/`（不含 `detail/`）；纯静态库 `symusic::symusic`（无 DLL 导出宏）；不承诺 C++ 二进制 ABI 稳定 |
| **C99 交换协议** | **0.7 永久冻结 `v1`** | 简单拷贝快照 `c_score_abi.h`（`SYMUSIC_C_ABI_VERSION == 1`、真实类型指针 `const SymusicCNote*`、借用/拥有状态、`release()`、`Score.from_c_score()`）；0.7.x / 1.x 永不改 `v1` 布局（`__symusic_c_score__()` 无参调用始终返回 `v1`，不兼容的布局使用新 capsule 名称） |
| **独立分包 `packages/*`** | **1.0 前独立演进** | `symusic-fluidsynth`（LGPL）与 `symusic-abc`（GPL，零 `/tmp` `memfs` 子进程与双函数桥接协议）各自从 `0.1.0` 起独立版本（核心 extras 锁 `>=0.1,<0.2`，分包要求 `symusic>=0.7,<0.8`）；`[all]` 为显式混合许可便捷包 |
| **JS / Wasm 与完整 CLI（`0.8+`）** | **0.8 开放设计** | JavaScript 绑定遵循 0.7 冻结的 `semantics.md` 和 C ABI `v1`。0.7 的 Skill/Version CLI 同样冻结 |
| **跨语言规则** | 纳入正式契约 | 舍入、排序键、`beats`/`downbeats`、`clip`、MIDI 往返与宽度检查与 WAV/渲染规则在各端保持一致 |
| **Pickle（`SYMZ v2`）** | 仅同版本兼容 | `bindings/python/` 私有 `zpp_bits`（已从 C++ 核心移除；刻意丢弃别名身份），头部记录模式版本 `2`，`__setstate__` 对其他模式版本抛出 `ValueError`，并完整校验字段；跨版本/跨工具交换请使用 MIDI |

<DetailBox title="文档归属矩阵">

| 职责（`tessera-order` 单一权威规则） | 唯一归属文档 |
|---|---|
| 公开 API 与跨绑定语义不变量 | `conformance/semantics.md` |
| 模块边界与存储设计 | `docs/design/architecture.md` |
| 基准数据与失败实验记录 | `docs/design/evidence.md` |
| 构建、持续集成（Continuous Integration, CI）、Sanitizer 与消费测试 | `docs/development/ci.md` & `RELEASING.md` |
| 计划内债务与后续事项 | `ROADMAP.md` |
| 代理路由与审查守则 | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
