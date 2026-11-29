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
  <span><strong>100% 纯 MIT 静态核心与 <code>packages/</code> 分包：</strong>所有语言的核心 <code>symusic</code> 发行包均零 GPL、零 LGPL、零 <code>dlopen</code>、零 <code>Threads</code>；FluidSynth（<code>packages/symusic-fluidsynth/</code> LGPL）与 ABC（<code>packages/symusic-abc/</code> GPL）经 <code>c_score_abi.h</code> 或 MIDI 字节独立打包，按需 <code>pip install "symusic[fluidsynth|abc]"</code>，且<strong>不在核心 0.7 稳定承诺内</strong>（0.6 内置 <code>prestosynth</code> 从 <code>symusic</code> 移除）。</span>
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
| **核心 Python API** | `0.7 → 1.x` 兼容 | 主包 `symusic` 无 `FutureWarning` 的代码持续可用；5 条 0.6 旧写法在 0.7 告警，0.8 清理以确保 1.0 洁净（拼写错误的 `ent_time()` 在 0.7 直接删除） |
| **核心 C++20 源码** | `0.7 → 1.x` 可编译 | 限 `include/symusic/`（不含 `detail/`）；纯静态库 `symusic::symusic`（无 DLL 导出宏）；不承诺 C++ 二进制 ABI 稳定 |
| **C99 交换协议** | **0.7 永久冻结 `v1`** | 简单拷贝快照 `c_score_abi.h`（`SYMUSIC_C_ABI_VERSION == 1`、真实类型指针 `const SymusicCNote*`、借用/拥有状态、`release()`、`Score.from_c_score()`）；0.7.x / 1.x 永不改 `v1` 布局（未来扩展发 `v2` 并经 `max_version` 协商） |
| **独立分包 `packages/*`** | **1.0 前独立演进** | `symusic-fluidsynth`（LGPL）与 `symusic-abc`（GPL，零 `/tmp` `memfs` 子进程与双函数桥接协议）均双向锁 `>=0.7,<0.8`；`[all]` 为显式混合许可便捷包 |
| **JS / Wasm 与完整 CLI（`0.8+`）** | **0.8 开放设计** | **不随 0.7 冻结**；0.7 冻结 `semantics.md`、C ABI `v1` 与 0.7 Skill/Version CLI |
| **跨语言规则** | 纳入正式契约 | 舍入、排序键、`beats`/`downbeats`、`clip`、MIDI 往返与宽度检查、含 CC64 延音的渲染时长与 WAV/渲染规则在各端保持一致 |
| **Pickle（`SYMZ v2`）** | 仅同版本兼容 | `bindings/python/` 私有 `zpp_bits`（已从 C++ 核心移除；刻意丢弃别名身份），带版本头与完整字段校验；跨版本/跨工具交换请使用 MIDI |

<DetailBox title="四波零冲突推进路线、0.7.0 冻结门禁与单一权威文档矩阵">

| 阶段 | 交付范围 |
|---|---|
| **Wave 1** | 合并核心 PR 栈 `#129–#134`（核心安全、ABC 子进程、核心重构、FluidSynth、绑定重写、0.7 API），并在打 `v0.2.0` / `v0.10.0` 标签前用真实下游验证未发布版 `pyvec v0.2` 与 `minimidi v0.10`（单头文件：`MidiFileReader`/`MidiFileWriter` + Arena `MidiFile`）。 |
| **Wave 2** | 锁定 `pyvec v0.2.0` 与 `minimidi v0.10.0`；将 FluidSynth（`>=0.7,<0.8`，`try/except ImportError` stub）与 ABC（`>=0.7,<0.8`，零 `/tmp` `memfs` 子进程 + 宿主文件隔离 + `output_closed` 门禁 + Windows `_O_BINARY`）打包为 `packages/{symusic-fluidsynth,symusic-abc}/`（未安装抛 `ImportError`，移除 0.6 `prestosynth`）；实现 0.7 纯 MIT 静态核心 Python 与 C++20 提案接口（`EventList[Note[Tick]]`、封闭 `TType` 与 `TimeEvent`、原生宽 `i64`/`f64` 校验入参、`overflow="raise" \| "clamp"` / `ByteOverflow`、冻结 `v1` 拷贝快照 `c_score_abi.h` 与 `c_score.h`、纯头文件 `EventColumns<E>`、私有 `zpp_bits` `SYMZ v2` pickle、`py.typed`、`AudioBuffer`/`RenderOptions`/`Synthesizer` `Protocol`、含 CC64 延音的渲染时域、7 处头文件缺陷修复、5 条 0.6 过渡告警在 stub 中用 `typing_extensions.deprecated` 并直接删去 `ent_time()`）。 |
| **Wave 3** | 将 MIDI 线层解析、`{fmt}` 与类外 `*_impl.h` 方法体移入 `src/`（`include/symusic/` 保留纯标准库完整类声明、`minimidi` 与 `fmt` 改 `PRIVATE`、删 `vendor/`、`zpp_bits` 仅留 `bindings/python/`），落地极简 7 入参纯 MIT 静态核心 CMake 与 `CMakePresets.json`，CMake `3.21+` 4 级依赖与 GCC/Clang/MSVC 静态库消费测试。 |
| **Wave 4** | 无行为变更迁移目录至 `bindings/python/` 与 `packages/`；内置 0.7 极简 `click` Skill CLI（`symusic skill show\|path\|install [--target ...] [--global] [--force]`、`version [--json]` 冻结 `schemaVersion: 1`），移除 `pySmartDL` 与快刷进度条；通过 `clice`/`ruff`/`mypy`/`pyright` 与 CMake 纯标准库头编译测试接入 `prek` 和 CI，落地 `assets/soundfonts.json`、`conformance/semantics.md` 与 `docs/README.md`。 |
| **0.7.0 发版前冻结门禁** | **在 Wave 4 之后执行**：关闭 RFC `#136`；通过 base/extras wheel 的 `mypy` 与 `pyright` 检查（`ty` 观察运行）；通过独立纯标准库头编译与 GCC/Clang/MSVC 静态库 `find_package` 消费测试；通过完整 C++ Catch2 / Python pytest 语义与冻结 `v1` C ABI 测试（溢出、对齐、UTF-8、`to_c_score(s).get()`、`symusic_c_score_move`、精确 `struct_size`、`PyCapsule` 外壳/arena 释放计数）；完成 0.6→0.7 公开 API 自动 diff 迁移覆盖校验。 |
| **0.8+ 开放设计** | 消费 0.7 冻结 `v1` `c_score_abi.h` 的 C99 算法库（`bindings/c/`）与 Go (`bindings/go`)、跨语言 `conformance/` 测试夹具、Node.js/Bun/浏览器共用的 TypeScript/Wasm 包（不在 0.7 冻结）、PyPI 与 npm（`@symusic/all`）完整命令行、Python `symusic.midi` 包装层、MusicXML (`symusic::musicxml`)、可选的 FluidSynth Wasm 渲染器、自由线程 Python `3.13t`/`3.14t`。 |

| 职责（`tessera-order` 单一权威规则） | 唯一归属文档 |
|---|---|
| 公开 API 与跨绑定语义不变量 | `conformance/semantics.md` |
| 模块边界与存储设计 | `docs/design/architecture.md` |
| 基准数据与失败实验记录 | `docs/design/evidence.md` |
| 构建、持续集成（Continuous Integration, CI）、Sanitizer 与消费测试 | `docs/development/ci.md` & `RELEASING.md` |
| 计划内债务与后续事项 | `ROADMAP.md` |
| 代理路由与审查守则 | `AGENTS.md` (`CLAUDE.md -> AGENTS.md`) & `.agentic-review.md` |

</DetailBox>
