---
title: 头文件与规范
---

<TrackBanner
  track="直达参考 · 三仓统一"
  version="0.7 核心纯 MIT · packages/* 0.x"
  versionTone="green"
  title="头文件、目录结构、CMake 与工程元规范"
  summary="无需层层展开的直达浏览器：完整收录 symusic、pyvec v0.2 与 minimidi v0.10 全部变更头文件、三仓目录结构、极简标准化 CMake 选项与预设，以及由统一 CLI 和持续集成（Continuous Integration, CI）自动强制执行的工程元规范。"
/>

<HeaderExplorer
  initial="meta-standards"
  :groups="[
    {
      title: '治理与构建',
      items: [
        { id: 'meta-standards', label: '工程元规范与 CLI/CI', path: 'symusic · minimidi · pyvec — 统一工程元规范', badge: '三仓', tone: 'blue', summary: '统一命名、架构、文件布局、注释与文档、Conventional Commits 与 Pull Request (PR) 规则，以及 clice/ruff/mypy/pyright/CMake CI 自动拦截矩阵。' },
        { id: 'cmake-options',  label: 'CMake 选项与预设', path: 'CMakeLists.txt · CMakePresets.json · pyproject.toml', badge: '3.21+', tone: 'green', summary: '纯 MIT 静态核心 symusic 在 0.7 有 6 个选项，统一 MINIMIDI_* 与 PYVEC_* 语法，清理 0.6 废弃开关与四级 PRIVATE 依赖解析。' },
        { id: 'layout-symusic', label: 'symusic/ 目录', path: 'symusic/（0.6 → 0.7 目录重组）', badge: '0.7', tone: 'green', summary: '纯 MIT 静态核心布局：纯标准库 include/symusic/、仓内私有 src/*_impl.h、多语言 bindings/ 与独立打包的 packages/*。' },
        { id: 'layout-minimidi',label: 'minimidi/ 目录', path: 'minimidi/（v0.10）', badge: 'v0.10', tone: 'green', summary: '独立 C++20 Standard MIDI File (SMF) 库，由 symusic::symusic 以 PRIVATE 方式链接。' },
        { id: 'layout-pyvec',   label: 'pyvec/ 目录', path: 'pyvec/（v0.2 · 单头文件 C++20）', badge: 'v0.2', tone: 'purple', summary: '零依赖 C++20 单头文件库（PyVec<T> + make_pinned<T>），严格隔离在 bindings/python/ 内。' }
      ]
    },
    {
      title: 'symusic (include/symusic/)',
      items: [
        { id: 'symusic-mtype', label: 'mtype.h · time_unit.h', path: 'include/symusic/mtype.h 与 time_unit.h', badge: '0.7', tone: 'green', summary: '别名（u8..f64、vec）、Tick/Quarter/Second 单位、封闭 C++20 概念、ParseError、ByteOverflow/枚举与选项结构体。' },
        { id: 'symusic-event', label: 'event.h', path: 'include/symusic/event.h', badge: '0.7', tone: 'green', summary: '空标签基类 TimeStamp<T> + 全 8 个事件显式首字段 time（标准布局）、原生宽 i64/f64 范围校验入参。' },
        { id: 'symusic-track', label: 'track.h', path: 'include/symusic/track.h', badge: '0.7', tone: 'green', summary: '公开单参数 using Track<T = Tick>（ValueStorage）、按需派生 CC64 pedals()、严格命令查询分离（Command-Query Separation, CQS）。' },
        { id: 'symusic-score', label: 'score.h', path: 'include/symusic/score.h', badge: '0.7', tone: 'green', summary: '公开单参数 Score<T = Tick>、只读 tpq()、from_midi/read_midi/to_midi/write_midi 与 clip/adjust_time/to/resample/pianoroll。' },
        { id: 'symusic-ops',   label: 'ops.h · conversion.h', path: 'include/symusic/ops.h 与 conversion.h', badge: '0.7', tone: 'green', summary: '面向 ValueStorage 的自由辅助函数：sort_tracks、sort_events、is_sorted、convert_time 与批量 convert_times。' },
        { id: 'symusic-soa',   label: 'soa.h · pianoroll.h', path: 'include/symusic/soa.h 与 pianoroll.h', badge: '0.7', tone: 'green', summary: '纯头文件内联 EventColumns<E> + events_from_columns（取代 8 个 *Arr 结构体），以及可拷贝 vec<u8> 支撑的 TrackPianoroll / ScorePianoroll（O(1) take()）。' },
        { id: 'symusic-audio', label: 'audio.h', path: 'include/symusic/audio.h', badge: '0.7 MIT', tone: 'green', summary: '零依赖纯 MIT 的 AudioBuffer、RenderOptions 与 to_wav()/write_wav()，供配套合成包共享（FluidSynth 位于 packages/symusic-fluidsynth/）。' },
        { id: 'symusic-c-abi', label: 'c_score_abi.h · c_score.h', path: 'include/symusic/c_score_abi.h（永久冻结 v1 纯 C99 ABI）与 c_score.h（C++20 RAII）', badge: 'v1 ABI', tone: 'blue', summary: '永久冻结 v1 纯 C99 拷贝型结构体数组（AoS）快照（真实类型指针、借用/拥有状态）+ 无状态内联函数（c_score_abi.h），配极简 C++20 RAII 桥接（OwnedCScore / to_c_score）与 Python Score.from_c_score。' }
      ]
    },
    {
      title: 'bindings/c/ (0.8+)',
      items: [
        { id: 'symusic-c-engine', label: 'symusic_c.h', path: 'bindings/c/include/symusic_c.h', badge: '0.8+', tone: 'amber', summary: '纯 MIT C99 MIDI/WAV 引擎函数库，全程直接收发 SymusicCScore 且零不透明句柄（供 Go cgo / Rust / C 调用）。' }
      ]
    },
    {
      title: 'pyvec 与 minimidi (0.7)',
      items: [
        { id: 'pyvec-hpp',     label: 'pyvec/pyvec.hpp', path: 'pyvec/include/pyvec/pyvec.hpp', badge: 'v0.2', tone: 'purple', summary: '零依赖 C++20 单头文件（Slice、PyVec<T>、make_pinned<T>）。' },
        { id: 'minimidi-hpp',  label: 'minimidi/minimidi.hpp', path: 'minimidi/include/minimidi/minimidi.hpp', badge: 'v0.10', tone: 'green', summary: '零依赖纯 C++20 单头文件：对称 MidiFile/MidiFileReader/MidiFileWriter + MidiTrack/MidiTrackReader/MidiTrackWriter，统一 Event（4B ChannelMessage + 零拷贝 Meta/SysEx），以及 24B 单块 Arena MidiFile 与原始负载回放。' }
      ]
    }
  ]"
>

<template #meta-standards>

### 1. 三仓统一命名元规范（`symusic` · `minimidi` · `pyvec`）

| 实体 | 可强制执行的规则 | 示例与禁用项 |
|---|---|---|
| **C++ 类型、概念、枚举与枚举值** | `PascalCase` | `TimeSignature`、`TimeEvent`、`ClipMode::Cut`、`PyVec`、`MidiFile`；禁止全小写类型（废除 `pycontainer::pyvec`） |
| **C++ 函数、变量与公开字段** | `snake_case` | `shift_time`、`min_duration`、`note_count`；禁止 `get_` 前缀、`*_inplace`、随意缩写（`dur`、`vel`、`num`），仅保留 MIDI 行业单位（`tpq`、`qpm`、`mspq`）与 `ttype` |
| **私有 `class` 成员变量** | `snake_case_`（尾部下划线） | `tpq_`、`ext_owners_`；禁止前导 `_[A-Z]` 与双下划线 `__`（C++ 保留标识符） |
| **常量（`constexpr` / `static const`）** | `kPascalCase` | `kDefaultTpq`、`kPageCap`、`kSortDoc` |
| **模板参数** | `PascalCase`；固定 `T` 时间单位、`E` 事件、`S` 存储策略 | `template<TType T>`、`template<TimeEvent E>`、`template<TType T, StoragePolicy S>` |
| **布尔谓词** | 领域类型统一 `is_*`（`is_empty`、`is_silent`、`is_sorted`） | 序列容器（`std::vector`、`pyvec::PyVec`）保留 `.empty()`；各语言绑定按宿主习惯映射（JS `isEmpty()`、Go `IsEmpty()`） |
| **动词与 I/O** | `void` 原地修改；`[[nodiscard]] const` 返回新值；内存用 `from_*`/`to_*`，文件与流用 `read_*`/`write_*` | 禁止 `inplace=` 开关与流式 `return *this` 链式调用；用聚合 `*Options` 结构体取代位置 `bool` 标志 |
| **宏** | `<REPO>_UPPER_CASE`（`SYMUSIC_*`、`MINIMIDI_*`、`PYVEC_*`） | 仅限平台/编译器条件宏（如 `SYMUSIC_COLD`）；禁止代码生成宏（`REPEAT_ON`、X-macro） |
| **命名空间与文件** | `<repo>`、`<repo>::detail`；`snake_case.h/.cpp`（`symusic`）、`snake_case.hpp`（`minimidi`、`pyvec`） | C++ 统一 `#pragma once`；ISO C99 统一 `#ifndef SYMUSIC_*_H`；头文件禁用 `using namespace`；严格 4 组排序 `#include` |
| **C99 ABI 与测试** | 数据结构体 `SymusicC*`、函数 `symusic_*`、宏常量 `SYMUSIC_*`；测试 `test_<subject>_<case>` | ABI 禁用 C `enum`；定长 `<stdint.h>` 与 `(ptr, len)` 显式长度字符串；回归样本以 issue 命名 |

### 2. 架构、注释与文档元规范

- **架构铁律**：单向依赖有向无环图（Directed Acyclic Graph, DAG：`bindings/*` → 纯 MIT `symusic::symusic` → `PRIVATE` `minimidi`/`{fmt}`；配套 `packages/*` 仅走冻结 `v1` `c_score_abi.h` / MIDI）；每条规则单一权威实现；边界校验；严格命令查询分离（Command-Query Separation, CQS）+ 强异常安全；值类型拥有、视图类型借用（绝不持久存储 `span`/`string_view`）；固定 8 类错误体系（`invalid_argument`、`ParseError`、`overflow_error`、`out_of_range`、`filesystem_error`、`runtime_error`、`std::logic_error`（仅在对已消费的 `minimidi::MidiFileWriter` 调用方法时抛出）及隐式 `bad_alloc`；禁用 `range_error`、`length_error`、`ios_base::failure`）；零可变全局状态、零 RTTI/`dynamic_cast`、核心头文件禁 `<iostream>`。
- **注释规范**：全英文；先写接口注释（隐藏了什么、契约、单位、异常）；行内注释只解释不变量、单位、所有权与对齐/别名假设，绝不复述签名、记录编辑历史或保留注释掉的死代码；每条 `TODO` 必须引用 `ROADMAP.md`。Python 文档字符串全部留在绑定处（`kNameDoc`）并生成 `_core.pyi`。
- **文档规范（`tessera-order` 单一归属原则）**：每条事实只在一份权威文档定义（`conformance/semantics.md`、`docs/design/architecture.md`、`docs/design/evidence.md`、`docs/development/conventions.md`、`docs/development/ci.md`、`ROADMAP.md`、`AGENTS.md`）。`skills/symusic/` 只用纯 CommonMark 与 GitHub 表格（禁止 Sphinx/MyST 指令），且所有示例在 CI 中实际执行。

### 3. 提交标题、提交正文与 Pull Request (PR) 元规范

- **标题（Commit 与 PR）**：Conventional Commits `<type>(<scope>): <summary>` — 英文祈使句、全小写、无末尾句号、长度 `<= 64` 字符；破坏性变更在 `:` 前加 `!` 并附 `BREAKING CHANGE:` 页脚。
- **允许的 `type`**：`feat`、`fix`、`perf`、`refactor`、`docs`、`test`、`ci`、`build`、`style`、`chore`、`revert`。
- **三仓 `scope` 白名单**：`symusic`（`core`、`io`、`synth`、`pianoroll`、`abi`、`python`、`js`、`go`、`c`、`cli`、`typing`、`cmake`、`docs`、`deps`、`ci`）；`minimidi`（`stream`、`dom`、`writer`、`wire`、`cmake`、`bench`、`docs`、`ci`）；`pyvec`（`flat`、`paged`、`pool`、`cmake`、`bench`、`docs`、`ci`）。
- **PR 与正文纪律**：绝不把行为改动（`feat`/`fix`）、结构重构（`refactor`）与性能优化（`perf`）混在同一个 PR 中；正文按 72 列折行解释 *why*；PR 正文必须包含改动摘要、实际运行的验证命令、热路径改动的 `bench/ab.py` A/B 对比表以及适用的 AI 工具披露。

### 4. 自动化工具链与 CI/CD 检查矩阵

直接复用现有标准工具链（`clice`、`ruff`、`mypy`、`pyright`、Catch2 与 CMake 编译测试），不跨三仓重复维护自定义正则脚本：

| 检查维度 | 本地 CLI / `prek` 钩子 | CI/CD 必过门禁 |
|---|---|---|
| **代码格式与 C++20 静态检查** | `prek run`（`clice format`、`ruff format --check`）+ `clice lint`（`.clang-tidy` 含 `readability-identifier-naming`、`modernize-use-nodiscard`、`bugprone-exception-escape`） | 三仓全量必过 |
| **头文件纯标准库审计** | 独立 CMake 编译测试目标（**不链接** `fmt`/`minimidi`/`pyvec`/`zpp_bits`，以 `-std=c++20 -pedantic-errors -Wall -Wextra -Werror` 包含全部 `include/symusic/*.h`） | `header-audit`（Linux / macOS / Windows） |
| **C99 ABI（永久冻结 `v1`）** | CMake 编译与运行测试：`gcc -std=c99 -pedantic-errors -Wall -Wextra -Werror`（不链 `-lm`）验证 `c_score_abi.h`、对齐、UTF-8、`symusic_c_score_move` 与 `release()` 往返 | `c-abi` 必过 |
| **CMake 静态消费端矩阵** | `cmake --preset dev && ctest --preset dev` | GCC/Clang/MSVC 静态 `consumer_submodule`、`consumer_fetchcontent`、干净 `consumer_find_package`、`consumer_host_fmt`、WASM、CMake `3.21` 下限 |
| **Sanitizer** | `cmake --preset asan-ubsan && cmake --build --preset asan-ubsan -j2 && ctest --preset asan-ubsan` | 三仓必跑 AddressSanitizer (ASan) + UndefinedBehaviorSanitizer (UBSan) |
| **Python 类型检查与文档门禁** | `ruff check`、`pytest tests/typecheck`（`mypy` 与 `pyright`；`ty` 观察运行）+ `pytest tests/test_docs_examples.py` + `sphinx -W` | `python-typing` 与 `docs`（`sphinx -W` + `linkcheck`） |
| **提交与 PR 标题 + 语义测试** | Conventional Commits（`<type>(<scope>): <summary>`，`<= 64` 字符） | `pr-title` Action + C++ Catch2 / Python pytest 语义测试集 |

</template>

<template #cmake-options>

### 纯 MIT 核心 `symusic` CMake 选项（`SYMUSIC_*`，CMake `3.21+`）

0.7 的核心共有 6 个选项；`SYMUSIC_BUILD_C_API` 在 0.8 加入。

所有构建目标默认 `OFF`，确保下游 `add_subdirectory` / `FetchContent` 只编译纯 MIT `symusic::symusic`（零 `dlopen`、零 `Threads`、零 GPL/LGPL）。`packages/` 下的配套包拥有各自独立前缀的 `CMakeLists.txt` 选项（例如 `packages/symusic-fluidsynth/` 内的 `SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED` 才需要 CMake `3.25+`）。

| 选项 | 类型 | 默认值 | 用途 |
|---|---|---|---|
| `SYMUSIC_BUILD_PYTHON` | `BOOL` | `OFF`（`pyproject.toml` 设为 `ON`） | 构建 `symusic._core` nanobind 扩展（`bindings/python/`，内部消费 `pyvec v0.2`） |
| `SYMUSIC_BUILD_C_API` | `BOOL` | `OFF` *(0.8+)* | 构建纯 MIT `libsymusic_c` C99 MIDI/WAV 引擎库（`bindings/c/`） |
| `SYMUSIC_BUILD_TESTS` | `BOOL` | `OFF` | 构建 C++20 Catch2 测试集（`tests/cpp/`） |
| `SYMUSIC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | 构建 C++20 微基准测试（`bench/`） |
| `SYMUSIC_BUILD_EXAMPLES` | `BOOL` | `OFF` | 构建 C++20 示例程序（`examples/cpp/`） |
| `SYMUSIC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}`（`pyproject.toml` 为 `OFF`） | 生成 `install()` 规则与 `symusicConfig.cmake`（`symusic::symusic`） |
| `SYMUSIC_PYTHON_STUB` | `FILEPATH` | `""` | 交叉编译 wheel 时传入宿主预生成的 `_core.pyi` |

### `minimidi`（`MINIMIDI_*`）与 `pyvec`（`PYVEC_*`）CMake 选项（CMake `3.21+`）

| 仓库 | 选项 | 类型 | 默认值 | 用途 |
|---|---|---|---|---|
| `minimidi` | `MINIMIDI_BUILD_TESTS` / `MINIMIDI_BUILD_BENCHMARKS` | `BOOL` | `OFF` | 构建畸形 SMF 语料测试 / 吞吐基准 |
| `minimidi` | `MINIMIDI_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | 安装头文件与 `minimidiConfig.cmake`（`minimidi::minimidi`） |
| `pyvec` | `PYVEC_BUILD_TESTS` / `PYVEC_BUILD_BENCHMARKS` | `BOOL` | `OFF` | 构建 C++20 循环引用 / 异常安全 / `is_flat` 测试与基准 |
| `pyvec` | `PYVEC_INSTALL` | `BOOL` | `${PROJECT_IS_TOP_LEVEL}` | 安装 `<pyvec/pyvec.hpp>` 与 `pyvecConfig.cmake`（`pyvec::pyvec`） |

### 0.6 废弃开关 → 标准 CMake 变量与 `CMakePresets.json`

| 0.6 废弃开关 | 0.7 标准替代方案 |
|---|---|
| `SYMUSIC_ENABLE_LTO` | 标准 `CMAKE_INTERPROCEDURAL_OPTIMIZATION`（仅作用于核心目标，绝不泄漏到 `INTERFACE`；`release` 预设） |
| `SYMUSIC_FAST_BUILD` | `CMakePresets.json` `dev` 预设（`RelWithDebInfo`，IPO `OFF`） |
| `SYMUSIC_SANITIZE` / `SYMUSIC_ENABLE_COVERAGE` | `CMakePresets.json` `asan-ubsan` 与 `coverage` 预设 |
| `SYMUSIC_TIME_BUILD_RULES` | 标准 `-DCMAKE_CXX_COMPILER_LAUNCHER="cmake;-E;time" -DCMAKE_CXX_LINKER_LAUNCHER="cmake;-E;time"`（Makefile 与 Ninja 生成器） |
| `SYMUSIC_WARN_ON_LEAKS` | 0.7 删除，同时删去绑定里的 `nb::set_leak_warnings(false)`，保留 nanobind 默认的退出泄漏报告（误报已在上游修复） |
| 0.6.1 之前旧别名（`BUILD_SYMUSIC_*`、`ENABLE_LTO`、`MEM_LEAK_WARNING`） | 0.7 彻底删除 |
| 静态核心与标准 CMake 变量 | 纯静态库 `symusic::symusic`（无 DLL 导出宏）；遵循 `CMAKE_BUILD_TYPE`、`CMAKE_INTERPROCEDURAL_OPTIMIZATION`、`CMAKE_INSTALL_PREFIX`、`FETCHCONTENT_FULLY_DISCONNECTED` |

### 根 `pyproject.toml`（纯 MIT 约 1–2 MB 默认 Wheel）

```toml
[project]
dependencies = ["numpy", "platformdirs", "click"]  # MIT/BSD；无 rich/pySmartDL；仅在 _cli 延迟导入

[project.scripts]
symusic = "symusic._cli:main"  # 0.7 AI-Native Skill CLI（symusic skill ...、version）；0.8+ 增量补齐 MIDI/渲染命令

[project.optional-dependencies]
fluidsynth = ["symusic-fluidsynth>=0.7,<0.8"]  # LGPL-2.1-or-later (packages/symusic-fluidsynth/)
abc        = ["symusic-abc>=0.7,<0.8"]         # GPL-2.0-or-later  (packages/symusic-abc/，零 /tmp memfs 管道子进程)
# 显式按需安装的混合许可便捷包（MIT 核心 + LGPL FluidSynth + GPL ABC）
all        = ["symusic-fluidsynth>=0.7,<0.8", "symusic-abc>=0.7,<0.8"]

[tool.scikit-build.sdist]
exclude = ["packages/**", "3rdparty/abcmidi/**"]

[tool.scikit-build.cmake.define]
SYMUSIC_BUILD_PYTHON = "ON"
SYMUSIC_INSTALL      = "OFF"
```

</template>

<template #layout-symusic>

```text
symusic/                              # 纯 MIT 静态核心（根 LICENSE = MIT）
  include/
    symusic.h                         # 公开总头文件（仅依赖 C++20 标准库）
    symusic/
      mtype.h                         # u8..f64 别名、封闭概念、异常、ByteOverflow/枚举、*Options
      time_unit.h                     # Tick / Quarter / Second
      event.h                         # TimeStamp<T> 空标签 + 8 个标准布局事件
      track.h                         # 单参数 using Track<T = Tick> + 按需派生 pedals()
      score.h                         # 单参数 using Score<T = Tick>（只读 tpq()、MIDI I/O）
      ops.h                           # 自由函数 sort_tracks / sort_events / is_sorted
      conversion.h                    # 自由函数 convert_time / convert_times
      soa.h                           # 纯头文件内联 ColumnEvent + EventColumns<E> + events_from_columns
      pianoroll.h                     # 可拷贝 TrackPianoroll / ScorePianoroll（vec<u8>，O(1) take()）
      audio.h                         # [新增] 纯 MIT AudioBuffer、RenderOptions、to_wav/write_wav
      c_score_abi.h                   # [新增] 永久冻结 v1 纯 C99 拷贝型 AoS 快照 ABI
      c_score.h                       # [新增] 极简 C++20 RAII 桥接（OwnedCScore / to_c_score）
      detail/                         # 仅供公开声明所需的纯标准库 storage.h 内部辅助
  src/                                # 纯 MIT 静态 C++20 源码 + 仓内私有 *_impl.h
    *_impl.h                          # [迁移] 存储泛化 BasicScore/BasicTrack/ops 模板
    io/                               # [迁移] 私有 minimidi 适配器（无公开 include/symusic/io/）
    repr.cpp                          # [迁移] 私有 {fmt} 格式化实现（无公开 include/symusic/repr.h）
  bindings/                           # [新增] 多语言绑定根目录（取代顶层 py_src/ 与 python/）
    python/                           # [迁移] nanobind + pyvec v0.2 + 私有 zpp_bits SYMZ v2 pickle；PEP 562 延迟导入
    js/                               # [0.8+] 原生 TS 对象，Node.js、Bun 和浏览器共用 Wasm MIDI 编解码器
    c/                                # [0.8+] 纯 MIT C99 MIDI/WAV 引擎（bindings/c/include/symusic_c.h）
    go/                               # [0.8+] 原生 Go 结构体 + cgo 对接 bindings/c/
  packages/                           # [新增] 独立许可证/版本的配套包（排除在 symusic sdist/CMake 与 0.7 稳定承诺之外）
    symusic-fluidsynth/               # [新增] LGPL-2.1-or-later FluidSynth 2.6+ 后端（C99 + Python，经 c_score_abi.h）
    symusic-abc/                      # [新增] GPL-2.0-or-later ABC 后端（Python 零 /tmp 管道子进程 + memfs 覆层；JS 可用 WASI .wasm）
  assets/soundfonts.json              # [新增] 共享声明式 SoundFont 清单（ID、URL、SHA-384、许可证）
  conformance/ & testdata/            # [新增] 跨语言语义契约（conformance/semantics.md）与共享 MIDI 样本
  bench/                              # [迁移] 微基准测试
  docs/ & skills/                     # 单一归属文档（docs/README.md）与纯 CommonMark Agent Skill
  CMakePresets.json & cmake/          # [新增] 标准预设（dev/debug/asan-ubsan/coverage/release/wasm）+ ConfigVersion
```

**0.7 从核心与默认分发中删除**：`pySmartDL`（改用标准库 `urllib.request` + SHA-384，全面移除快速刷新进度条）、`3rdparty/prestosynth` 与核心 `include/symusic/synth.h` / `src/synth.cpp`、`include/argparse.h`、`include/symusic/io/*`、`include/symusic/repr.h`、`include/symusic/vendor/`、`src/io/zpp.cpp`（移入 `bindings/python/` 私有）、`cmake/abcmidi/`、`py_src/utils/process_runner.cpp`、`python/symusic/_abc.py`、`3rdparty/MetaMacro.h`、`3rdparty/pdqsort`、`unordered_dense.h`、`MANIFEST.in`、重复的 `setuptools`/`scikit-build`、`pre_commit.sh`、`build_docs_with_pagefind.sh`。

</template>

<template #layout-minimidi>

```text
minimidi/
  CMakeLists.txt & CMakePresets.json  # CMake 3.21+、minimidi::minimidi 目标与 dev/asan-ubsan/release 预设
  cmake/                              # minimidiConfig.cmake + ConfigVersion.cmake
  include/minimidi/
    minimidi.hpp                      # 零依赖纯 C++20 单头文件（Event、MidiFileReader/Writer、24B Arena MidiFile + 原始负载回放）
  bindings/python/                    # 可选独立 Python 绑定（pip install minimidi，零依赖 symusic）
  tests/ & bench/                     # 畸形 VLQ/SMPTE/SysEx 测试语料与流式 vs 实体化吞吐基准
  docs/ & AGENTS.md                   # 字节流格式契约、统一 C++20 规则与 Agent 索引
```

</template>

<template #layout-pyvec>

```text
pyvec/
  CMakeLists.txt & CMakePresets.json  # 根 CMake 3.21+ 入口（pyvec::pyvec）与 dev/asan-ubsan/release 预设
  LICENSE                             # MIT OR Apache-2.0 双许可
  include/pyvec/pyvec.hpp             # 零依赖 C++20 单头文件（PyVec<T>、make_pinned<T>）
  tests/                              # 自回插、跨列表环、is_flat、抛异常类型与 ASan/UBSan 测试集
  bench/                              # 共享 PR 基准套件
```

</template>

<template #symusic-mtype>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace symusic {

// 纯静态 C++20 核心库（零 DLL 导出宏）。
using i8  = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using f32 = float;
using f64 = double;
template<typename T>
using vec = std::vector<T>; // 移除旧版 `using size_t` 与 `pyvec` 全局污染

template<typename Unit>
struct TimeUnit {
    using unit = Unit;
};
struct Tick : TimeUnit<i32> {};
struct Quarter : TimeUnit<f32> {};
struct Second : TimeUnit<f32> {};

// 封闭单位概念：编译期拒绝自定义 TimeUnit 派生类（绝不拖到链接期报错）。
template<typename T>
concept TType = std::same_as<T, Tick> || std::same_as<T, Quarter> || std::same_as<T, Second>;

template<TType T>
struct TimeStamp {
    using ttype = T;
    using unit  = typename T::unit;
    bool operator==(const TimeStamp&) const = default; // 使派生事件的 = default operator== 在 C++20 下合法编译
};

// 原生宽数值入参（主流 C++ 惯例；写入存储字段前做运行时范围校验）。
template<TType T>
using time_input_t = std::conditional_t<std::same_as<T, Tick>, i64, f64>;

class ParseError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

enum class SortOrder : u8 { Ascending, Descending };
enum class ByteOverflow : u8 { Raise, Clamp };
enum class ClipMode : u8 { Keep, Drop, Cut };
enum class PianorollMode : u8 { Onset, Frame, Offset };
enum class AudioChannels : u8 { Mono = 1, Stereo = 2 };
enum class AudioEncoding : u8 { Pcm16, Float32 };

struct MidiReadOptions {
    ByteOverflow overflow = ByteOverflow::Raise; // Raise: 拒绝 >127 通道数据字节；Clamp: 截断到 127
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

} // namespace symusic
```

</template>

<template #symusic-event>

```cpp
#pragma once

#include <concepts>
#include <iosfwd>
#include <string>
#include <type_traits>

#include "symusic/mtype.h"

namespace symusic {

// 所有数值事件继承空标签 TimeStamp<T> 并以 `time` 为首字段，
// 保持 std::is_standard_layout_v 与 std::is_trivially_copyable_v 为真。
template<TType T = Tick>
struct Note : TimeStamp<T> {
    typename T::unit time{0};
    typename T::unit duration{0};
    i8               pitch{0};
    i8               velocity{64}; // MIDI 1.0 默认力度 0x40

    Note() = default;
    Note(time_input_t<T> time, time_input_t<T> duration, i64 pitch, i64 velocity = 64);

    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] bool             is_silent() const; // duration == 0 || velocity == 0
    void                           shift_pitch(i64 offset);
    void                           shift_velocity(i64 offset);
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Note&) const = default;
};

template<TType T = Tick>
struct Pedal : TimeStamp<T> { // 仅由 Track::pedals() 按需派生，绝不落盘存储
    typename T::unit time{0};
    typename T::unit duration{0};

    Pedal() = default;
    Pedal(time_input_t<T> time, time_input_t<T> duration);

    [[nodiscard]] typename T::unit end() const;
    [[nodiscard]] std::string      to_string() const;
    bool                           operator==(const Pedal&) const = default;
};

template<TType T = Tick>
struct ControlChange : TimeStamp<T> {
    typename T::unit time{0};
    u8               number{0};
    u8               value{0};

    ControlChange() = default;
    ControlChange(time_input_t<T> time, i64 number, i64 value); // 均为 0..127

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const ControlChange&) const = default;
};

template<TType T = Tick>
struct TimeSignature : TimeStamp<T> {
    typename T::unit time{0};
    u8               numerator{4};
    u8               denominator{4};

    TimeSignature() = default;
    TimeSignature(time_input_t<T> time, i64 numerator, i64 denominator);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TimeSignature&) const = default;
};

template<TType T = Tick>
struct KeySignature : TimeStamp<T> {
    typename T::unit time{0};
    i8               fifths{0}; // -7..7（取代旧 key）
    bool             minor{false};

    KeySignature() = default;
    KeySignature(time_input_t<T> time, i64 fifths, bool minor = false);

    [[nodiscard]] u8          tonic() const; // (7 * fifths + 9 * minor) mod 12 向下取模，0..11
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const KeySignature&) const = default;
};

template<TType T = Tick>
struct Tempo : TimeStamp<T> {
    typename T::unit time{0};
    i32              mspq{500000}; // 每四分音符微秒数（> 0）

    Tempo() = default; // 不提供双数字构造：Tempo<Tick>{0, 120} 编译期报错
    [[nodiscard]] static Tempo         from_qpm(time_input_t<T> time, f64 qpm);
    [[nodiscard]] static Tempo         from_mspq(time_input_t<T> time, i64 mspq);
    [[nodiscard]] static i32           qpm_to_mspq(f64 qpm);
    [[nodiscard]] static constexpr f64 mspq_to_qpm(i32 mspq) {
        if (mspq <= 0) {
            throw std::invalid_argument("mspq must be positive");
        }
        return 60000000.0 / static_cast<f64>(mspq);
    }

    [[nodiscard]] f64         qpm() const;
    void                      set_qpm(f64 qpm);
    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const Tempo&) const = default;
};

template<TType T = Tick>
struct PitchBend : TimeStamp<T> {
    typename T::unit time{0};
    i32              value{0};

    PitchBend() = default;
    PitchBend(time_input_t<T> time, i64 value); // -8192..8191

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const PitchBend&) const = default;
};

template<TType T = Tick>
struct TextEvent : TimeStamp<T> { // 原 TextMeta 改名
    typename T::unit time{0};
    std::string      text{}; // UTF-8

    TextEvent() = default;
    TextEvent(time_input_t<T> time, std::string text);

    [[nodiscard]] std::string to_string() const;
    bool                      operator==(const TextEvent&) const = default;
};

// 封闭事件概念：仅匹配 8 种具体事件模板（拒绝 TimeStamp<T> 自身与用户自定义派生类）。
template<typename E>
concept TimeEvent = requires { typename E::ttype; } && TType<typename E::ttype> && (
    std::same_as<E, Note<typename E::ttype>>
    || std::same_as<E, Pedal<typename E::ttype>>
    || std::same_as<E, ControlChange<typename E::ttype>>
    || std::same_as<E, TimeSignature<typename E::ttype>>
    || std::same_as<E, KeySignature<typename E::ttype>>
    || std::same_as<E, Tempo<typename E::ttype>>
    || std::same_as<E, PitchBend<typename E::ttype>>
    || std::same_as<E, TextEvent<typename E::ttype>>
);

template<typename T>
concept HasDuration = TimeEvent<T> && requires(T t) {
    { t.duration } -> std::convertible_to<typename T::unit>;
}; // 修正 0.6 的 HashDuration 拼写错误

template<TimeEvent E>
void shift_time(E& event, time_input_t<typename E::ttype> offset);

template<TimeEvent E>
std::ostream& operator<<(std::ostream& os, const E& event);

extern template struct Note<Tick>;
extern template struct Note<Quarter>;
extern template struct Note<Second>; // 其余 7 个事件同理

} // namespace symusic
```

</template>

<template #symusic-track>

```cpp
#pragma once

#include <concepts>
#include <span>
#include <string>

#include "symusic/detail/storage.h"
#include "symusic/event.h"
#include "symusic/pianoroll.h"

namespace symusic {

// 安装头提供纯标准库完整类模板声明，类外成员实现留在仓内私有 src/track_impl.h 并显式实例化。
namespace detail {
template<TType T, StoragePolicy S>
struct BasicTrack {
    using ttype = T;
    using unit  = typename T::unit;
    template<typename E>
    using Vec = typename S::template Vec<E>;

    std::string           name;
    u8                    program = 0; // 0..127
    bool                  is_drum = false;
    Vec<Note<T>>          notes;
    Vec<ControlChange<T>> controls;
    Vec<PitchBend<T>>     pitch_bends;
    Vec<TextEvent<T>>     lyrics; // 移除了存储态 pedals，统一由 pedals() 派生

    BasicTrack() = default;
    explicit BasicTrack(std::string name, i64 program = 0, bool is_drum = false);
    BasicTrack(
        std::string           name,
        i64                   program,
        bool                  is_drum,
        Vec<Note<T>>          notes,
        Vec<ControlChange<T>> controls,
        Vec<PitchBend<T>>     pitch_bends,
        Vec<TextEvent<T>>     lyrics
    );

    [[nodiscard]] unit          start() const;
    [[nodiscard]] unit          end() const;
    [[nodiscard]] bool          is_empty() const;
    [[nodiscard]] vec<Pedal<T>> pedals() const; // 从 controls 中的 CC64 派生
    [[nodiscard]] std::string   to_string() const;
    [[nodiscard]] std::string   summary() const;
    bool                        operator==(const BasicTrack& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicTrack clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;
    [[nodiscard]] BasicTrack adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;
    [[nodiscard]] TrackPianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;
};
} // namespace detail

// 公开单参数别名，底层使用 std::vector（ValueStorage）
template<TType T = Tick>
using Track = detail::BasicTrack<T, detail::ValueStorage>;

template<TType T>
std::ostream& operator<<(std::ostream& os, const Track<T>& track);

extern template struct detail::BasicTrack<Tick, detail::ValueStorage>;
extern template struct detail::BasicTrack<Quarter, detail::ValueStorage>;
extern template struct detail::BasicTrack<Second, detail::ValueStorage>;

} // namespace symusic
```

</template>

<template #symusic-score>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string>

#include "symusic/track.h"

namespace symusic {

// 安装头提供纯标准库完整类模板声明，类外成员实现留在仓内私有 src/score_impl.h 并显式实例化。
namespace detail {
template<TType T, StoragePolicy S>
class BasicScore {
public:
    using ttype      = T;
    using unit       = typename T::unit;
    using track_type = BasicTrack<T, S>;
    template<typename E>
    using Vec      = typename S::template Vec<E>;
    using TrackVec = typename S::template TrackVec<T>;

    TrackVec              tracks;
    Vec<TimeSignature<T>> time_signatures;
    Vec<KeySignature<T>>  key_signatures;
    Vec<Tempo<T>>         tempos;
    Vec<TextEvent<T>>     markers;

    BasicScore() = default;       // tpq() == 960
    explicit BasicScore(i64 tpq); // >= 1
    BasicScore(
        i64                   tpq,
        TrackVec              tracks,
        Vec<TimeSignature<T>> time_signatures,
        Vec<KeySignature<T>>  key_signatures,
        Vec<Tempo<T>>         tempos,
        Vec<TextEvent<T>>     markers
    );

    // 核心 MIDI：内存编解码（from_*/to_*）与文件 I/O（read_*/write_*）分清，移除 DataFormat 枚举
    [[nodiscard]] static BasicScore from_midi(
        std::span<const u8> bytes, const MidiReadOptions& opts = {}
    );
    [[nodiscard]] static BasicScore read_midi(
        const std::filesystem::path& path, const MidiReadOptions& opts = {}
    );
    [[nodiscard]] vec<u8> to_midi() const; // 要求 tpq() 在 1..32767
    void                  write_midi(const std::filesystem::path& path) const;

    [[nodiscard]] i32         tpq() const;
    [[nodiscard]] unit        start() const;
    [[nodiscard]] unit        end() const;
    [[nodiscard]] std::size_t note_count() const;
    [[nodiscard]] std::size_t track_count() const;
    [[nodiscard]] bool        is_empty() const;
    [[nodiscard]] vec<unit>   beats(time_input_t<T> start = 0) const;
    [[nodiscard]] vec<unit>   downbeats(time_input_t<T> start = 0) const;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::string summary() const;
    bool                      operator==(const BasicScore& other) const;

    void sort(SortOrder order = SortOrder::Ascending);
    void shift_time(time_input_t<T> offset);
    void shift_pitch(i64 offset);
    void shift_velocity(i64 offset);

    [[nodiscard]] BasicScore clip(
        time_input_t<T> start, time_input_t<T> end, const ClipOptions& opts = {}
    ) const;
    [[nodiscard]] BasicScore adjust_time(
        std::span<const unit> original, std::span<const unit> target
    ) const;
    template<TType To>
    [[nodiscard]] BasicScore<To, S> to(time_input_t<To> min_duration = 0) const;
    [[nodiscard]] BasicScore<Tick, S> resample(i64 tpq, i64 min_duration = 0) const;
    [[nodiscard]] ScorePianoroll pianoroll(const PianorollOptions& opts = {}) const
        requires std::same_as<T, Tick>;

private:
    i32 tpq_ = 960;
};
} // namespace detail

// 公开单参数别名，底层使用 std::vector（ValueStorage）
template<TType T = Tick>
using Score = detail::BasicScore<T, detail::ValueStorage>;

template<TType T>
std::ostream& operator<<(std::ostream& os, const Score<T>& score);

extern template class detail::BasicScore<Tick, detail::ValueStorage>;
extern template class detail::BasicScore<Quarter, detail::ValueStorage>;
extern template class detail::BasicScore<Second, detail::ValueStorage>;

extern template Score<Tick> Score<Tick>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Tick>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second> Score<Tick>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick> Score<Quarter>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Quarter>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second> Score<Quarter>::to<Second>(time_input_t<Second>) const;
extern template Score<Tick> Score<Second>::to<Tick>(time_input_t<Tick>) const;
extern template Score<Quarter> Score<Second>::to<Quarter>(time_input_t<Quarter>) const;
extern template Score<Second> Score<Second>::to<Second>(time_input_t<Second>) const;

} // namespace symusic
```

</template>

<template #symusic-ops>

```cpp
#pragma once

#include <concepts>
#include <span>

#include "symusic/score.h"

namespace symusic {

// ops.h — 面向 ValueStorage 调用方的向量/切片操作（排序键定义见 conformance/semantics.md）
template<TType T>
void sort_tracks(vec<Track<T>>& tracks, SortOrder order = SortOrder::Ascending);

template<TimeEvent E>
void sort_events(vec<E>& events, SortOrder order = SortOrder::Ascending);

template<TimeEvent E>
[[nodiscard]] bool is_sorted(std::span<const E> events, SortOrder order = SortOrder::Ascending);

// conversion.h — 不拷贝整首 Score，按速度表换算单个或批量时间戳
template<TType To, TType From>
[[nodiscard]] typename To::unit convert_time(
    time_input_t<From> time, const Score<From>& context
);

template<TType To, TType From>
[[nodiscard]] vec<typename To::unit> convert_times(
    std::span<const typename From::unit> times, const Score<From>& context
);

} // namespace symusic
```

</template>

<template #symusic-soa>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <span>
#include <string_view>
#include <tuple>

#include "symusic/event.h"

namespace symusic {

// soa.h — 纯头文件内联描述符驱动的列式视图（排除 TextEvent；KeySignature::minor 映射为 u8；
// 无需任何 extern template 声明）。
template<typename E>
concept ColumnEvent = TimeEvent<E> && !std::same_as<E, TextEvent<typename E::ttype>>;

template<ColumnEvent E>
class EventColumns {
public:
    explicit EventColumns(std::span<const E> events);
    [[nodiscard]] std::size_t size() const noexcept;
    template<std::size_t I>
    [[nodiscard]] auto& column() noexcept;
    template<std::size_t I>
    [[nodiscard]] const auto& column() const noexcept;
    void                 for_each(auto&& visit);
    void                 for_each(auto&& visit) const;
    [[nodiscard]] vec<E> to_events() const; // 构造任何事件前先全行校验
};

template<ColumnEvent E, typename... T>
[[nodiscard]] vec<E> events_from_columns(std::span<const T>... columns);

// pianoroll.h — 由 vec<pianoroll_t> (u8) 支撑的行主序值类型，支持 O(1) take() 与维度归零移动
using pianoroll_t = u8;

class TrackPianoroll { // 轴序：(mode, pitch, time)；可拷贝、可移动值类型
public:
    TrackPianoroll(std::size_t mode_dim, std::size_t pitch_dim, std::size_t time_dim);
    TrackPianoroll(const TrackPianoroll&)            = default;
    TrackPianoroll& operator=(const TrackPianoroll&) = default;
    TrackPianoroll(TrackPianoroll&& other) noexcept;            // 移动后清零源维度
    TrackPianoroll& operator=(TrackPianoroll&& other) noexcept; // 自移动安全；清零源维度
    ~TrackPianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t&                 operator()(std::size_t mode, std::size_t pitch, std::size_t time);
    [[nodiscard]] const pianoroll_t&           operator()(std::size_t mode, std::size_t pitch, std::size_t time) const;
    void set(std::size_t mode, std::size_t pitch, std::size_t start, std::size_t duration, pianoroll_t value); // 越界抛 out_of_range
    void clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t>                                  take() && noexcept;
};

class ScorePianoroll { // 轴序：(mode, track, pitch, time)；可拷贝、可移动值类型
public:
    ScorePianoroll(std::size_t mode_dim, std::size_t track_dim, std::size_t pitch_dim, std::size_t time_dim);
    ScorePianoroll(const ScorePianoroll&)            = default;
    ScorePianoroll& operator=(const ScorePianoroll&) = default;
    ScorePianoroll(ScorePianoroll&& other) noexcept;            // 移动后清零源维度
    ScorePianoroll& operator=(ScorePianoroll&& other) noexcept; // 自移动安全；清零源维度
    ~ScorePianoroll() = default;

    [[nodiscard]] pianoroll_t*                 data() noexcept;
    [[nodiscard]] const pianoroll_t*           data() const noexcept;
    [[nodiscard]] std::span<pianoroll_t>       span() noexcept;
    [[nodiscard]] std::span<const pianoroll_t> span() const noexcept;
    [[nodiscard]] pianoroll_t& operator()(std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time);
    [[nodiscard]] const pianoroll_t& operator()(
        std::size_t mode, std::size_t track, std::size_t pitch, std::size_t time
    ) const;
    void set(std::size_t mode, std::size_t track, std::size_t pitch, std::size_t start, std::size_t duration, pianoroll_t value); // 越界抛 out_of_range
    void clear() noexcept;
    [[nodiscard]] std::tuple<std::size_t, std::size_t, std::size_t, std::size_t> dims() const noexcept;
    [[nodiscard]] vec<pianoroll_t>                                               take() && noexcept;
};

} // namespace symusic
```

</template>

<template #symusic-audio>

```cpp
#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>

#include "symusic/mtype.h"

namespace symusic {

// 配套合成后端（packages/*）共享的通用单次渲染契约
struct RenderOptions {
    AudioChannels              channels      = AudioChannels::Stereo;
    std::optional<std::size_t> sample_frames = {}; // 空 => 由后端决定长度
    f64                        tail_seconds  = 1.0;
};

struct AudioBuffer {
    vec<f32>    samples; // 交错帧 (sample_frames * channels)
    std::size_t channels    = 0;
    int         sample_rate = 0;

    [[nodiscard]] std::size_t sample_frames() const;
    [[nodiscard]] vec<u8>     to_wav(AudioEncoding encoding = AudioEncoding::Pcm16) const;
};

// 零依赖纯 MIT WAV 编码器（默认 Pcm16，可选 Float32）
[[nodiscard]] vec<u8> to_wav(
    std::span<const f32> samples,
    int                  sample_rate,
    AudioChannels        channels,
    AudioEncoding        encoding = AudioEncoding::Pcm16
);
void write_wav(
    const std::filesystem::path& path,
    const AudioBuffer&           audio,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);
void write_wav(
    const std::filesystem::path& path,
    std::span<const f32>         samples,
    int                          sample_rate,
    AudioChannels                channels,
    AudioEncoding                encoding = AudioEncoding::Pcm16
);

} // namespace symusic
```

**配套合成后端**（独立打包在 `packages/` 下，双向锁 `>=0.7,<0.8`，后端选项排除在核心 0.7 稳定承诺之外）：
- `packages/symusic-fluidsynth/`（`LGPL-2.1-or-later`，`pip install "symusic[fluidsynth]"`，`from symusic import FluidSynth`）— 通过冻结 `v1` `c_score_abi.h` 消费 `SymusicCScore` 拷贝快照。（0.6 `prestosynth` 在 0.7 中从 `symusic` 移除。）

</template>

<template #symusic-c-abi>

### C99 零依赖跨语言互通单头（`include/symusic/c_score_abi.h`，0.7 永久冻结 `v1`）

```c
#ifndef SYMUSIC_C_SCORE_ABI_H
#define SYMUSIC_C_SCORE_ABI_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Frozen v1 interchange layout in symusic 0.7 (never modified across 0.7.x / 1.x;
 * an incompatible layout would ship under a new capsule name). */
#define SYMUSIC_C_ABI_VERSION 1u
#define SYMUSIC_TTYPE_TICK 0u
#define SYMUSIC_TTYPE_QUARTER 1u
#define SYMUSIC_TTYPE_SECOND 2u

/* 4-byte encoded time scalar: raw two's-complement int32_t (TICK) or IEEE-754 float32 (QUARTER / SECOND).
 * Stored as uint32_t and decoded via memcpy helpers below (zero union type-punning in C99 and C++20). */
typedef uint32_t SymusicCTimeBits;

static inline int32_t symusic_c_time_to_tick(SymusicCTimeBits bits) {
    int32_t out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

static inline float symusic_c_time_to_f32(SymusicCTimeBits bits) {
    float out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

static inline SymusicCTimeBits symusic_c_time_from_tick(int32_t tick) {
    SymusicCTimeBits out;
    memcpy(&out, &tick, sizeof(out));
    return out;
}

static inline SymusicCTimeBits symusic_c_time_from_f32(float value) {
    SymusicCTimeBits out;
    memcpy(&out, &value, sizeof(out));
    return out;
}

/* Checked size_t multiplication: returns 1 on overflow, 0 on success (writes *out). */
static inline int symusic_c_mul_overflow(size_t count, size_t elem_size, size_t* out) {
    if (elem_size != 0 && count > SIZE_MAX / elem_size) return 1;
    *out = count * elem_size;
    return 0;
}

/* Self-contained AoS event structs allocated by the producer's copying snapshot arena.
 * Consumers index typed arrays directly (track->notes[i]); `_pad` bytes are zero-initialized by the arena. */
typedef struct {
    SymusicCTimeBits time_bits;
    SymusicCTimeBits duration_bits;
    int8_t           pitch;
    int8_t           velocity;
    uint8_t          _pad[2];
} SymusicCNote; /* 12 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          number;
    uint8_t          value;
    uint8_t          _pad[2];
} SymusicCControl; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          value;
} SymusicCPitchBend; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int32_t          mspq;
} SymusicCTempo; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    uint8_t          numerator;
    uint8_t          denominator;
    uint8_t          _pad[2];
} SymusicCTimeSignature; /* 8 bytes */

typedef struct {
    SymusicCTimeBits time_bits;
    int8_t           fifths;
    uint8_t          minor; /* 0 or 1 */
    uint8_t          _pad[2];
} SymusicCKeySignature; /* 8 bytes */

/* Variable-length UTF-8 text: Arrow-style offsets avoid N per-string allocations.
 * utf8_offsets has (count + 1) entries (NULL allowed when count == 0; check count < SIZE_MAX);
 * when count > 0, utf8_offsets[0] == 0 and item i is utf8_data[utf8_offsets[i]..utf8_offsets[i + 1]]. */
typedef struct {
    size_t                  count;
    const SymusicCTimeBits* time_bits;
    const uint8_t*          utf8_data;
    const size_t*           utf8_offsets;
} SymusicCTexts;

typedef struct {
    const char*              name;
    size_t                   name_len; /* UTF-8, explicit length */
    uint8_t                  program;  /* 0..127 */
    uint8_t                  is_drum;  /* 0 or 1 */
    const SymusicCNote*      notes;
    size_t                   note_count;
    const SymusicCControl*   controls;
    size_t                   control_count;
    const SymusicCPitchBend* pitch_bends;
    size_t                   pitch_bend_count;
    SymusicCTexts            lyrics;
} SymusicCTrack;

typedef struct SymusicCScore {
    size_t                       struct_size; /* must equal sizeof(SymusicCScore) */
    uint32_t                     abi_version; /* SYMUSIC_C_ABI_VERSION (1) */
    uint32_t                     flags;       /* reserved, must be 0 */
    int32_t                      tpq;         /* >= 1 */
    uint8_t                      ttype;       /* SYMUSIC_TTYPE_{TICK,QUARTER,SECOND} */
    uint8_t                      _pad[3];
    const SymusicCTrack*         tracks;
    size_t                       track_count;
    const SymusicCTempo*         tempos;
    size_t                       tempo_count;
    const SymusicCTimeSignature* time_signatures;
    size_t                       time_signature_count;
    const SymusicCKeySignature*  key_signatures;
    size_t                       key_signature_count;
    SymusicCTexts                markers;
    /* Owned snapshot: release != NULL (frees private_data only, never free(self), then zeroes *self).
     * Borrowed synchronous view: release == NULL && private_data == NULL. */
    void (*release)(struct SymusicCScore* self);
    void* private_data;
} SymusicCScore;

/* Arrow-style ownership transfer: moves *src to *dst (caller ensures *dst holds no unreleased score)
 * and zero-initializes *src via struct assignment (ISO C99 null-pointer safe, never memset). */
static inline void symusic_c_score_move(SymusicCScore* dst, SymusicCScore* src) {
    if (dst == src) return;
    *dst = *src;
#ifdef __cplusplus
    SymusicCScore empty{};
#else
    SymusicCScore empty = {0};
#endif
    *src = empty;
}

/* Pure C99 stateless domain helpers (zero linking, no <math.h> / -lm required) */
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

/* Returns 0.0 if mspq <= 0 (symmetric with symusic_qpm_to_mspq returning 0 on invalid qpm). */
static inline double symusic_mspq_to_qpm(int32_t mspq) {
    if (mspq <= 0) return 0.0;
    return 60000000.0 / (double)mspq;
}

/* Bit-exact round half away from zero; returns 0 if qpm <= 0, NaN/Inf, or out of 1..INT32_MAX */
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

### C++20 资源获取即初始化（Resource Acquisition Is Initialization, RAII）桥接（`include/symusic/c_score.h`）

```cpp
namespace symusic {

class OwnedCScore { // 只移 RAII 所有者；可安全跨线程与交接 PyCapsule
public:
    OwnedCScore() noexcept = default;
    [[nodiscard]] static OwnedCScore from_raw(SymusicCScore&& raw) noexcept; // requires an owned (release != NULL) or zeroed raw; adopts it & zeroes raw
    OwnedCScore(const OwnedCScore&)            = delete;
    OwnedCScore& operator=(const OwnedCScore&) = delete;
    OwnedCScore(OwnedCScore&&) noexcept;
    OwnedCScore& operator=(OwnedCScore&&) noexcept;
    ~OwnedCScore() noexcept; // 非空时调用 raw.release(&raw)
    [[nodiscard]] explicit operator bool() const noexcept; // 空/已移出/已释放时为 false
    [[nodiscard]] const SymusicCScore* get() const & noexcept; // 空/已移出/已释放时返回 nullptr
    const SymusicCScore*               get() const && = delete; // 编译期拦截 to_c_score(s).get() 悬垂
    [[nodiscard]] SymusicCScore        release_ownership() && noexcept;
};

template<TType T>
[[nodiscard]] OwnedCScore to_c_score(const Score<T>& score);               // 线性拷贝快照
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(const SymusicCScore& c);         // 借读：要求 c.ttype == T（不匹配抛 invalid_argument）；绝不调用 c.release()
template<TType T>
[[nodiscard]] Score<T> score_from_c_score(OwnedCScore&& owned);            // 接管：要求 ttype == T（不匹配抛 invalid_argument）；RAII 恰好释放一次（抛异常亦同）

} // namespace symusic
```

</template>

<template #symusic-c-engine>

```c
#ifndef SYMUSIC_C_H
#define SYMUSIC_C_H

#include <symusic/c_score_abi.h>

#if defined(SYMUSIC_C_SHARED)
  #if defined(_WIN32)
    #if defined(SYMUSIC_C_EXPORTS)
      #define SYMUSIC_C_API __declspec(dllexport)
    #else
      #define SYMUSIC_C_API __declspec(dllimport)
    #endif
  #elif defined(__GNUC__) || defined(__clang__)
    #define SYMUSIC_C_API __attribute__((visibility("default")))
  #else
    #define SYMUSIC_C_API
  #endif
#else
  #define SYMUSIC_C_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* 纯 MIT C99 MIDI 与 WAV 引擎（0.8+）：全程零不透明句柄——Score 直接按 SymusicCScore 进出。
 * 可选合成器包（如 packages/symusic-fluidsynth/）自带独立 C99 头文件直接接收 `const SymusicCScore*`。 */

#define SYMUSIC_OK 0
#define SYMUSIC_INVALID_ARGUMENT 1
#define SYMUSIC_PARSE_ERROR 2
#define SYMUSIC_OVERFLOW 3
#define SYMUSIC_OUT_OF_RANGE 4
#define SYMUSIC_IO_ERROR 5
#define SYMUSIC_RUNTIME_ERROR 6
#define SYMUSIC_BAD_ALLOC 7
#define SYMUSIC_UNKNOWN_ERROR 8

#define SYMUSIC_BYTE_OVERFLOW_RAISE 0u
#define SYMUSIC_BYTE_OVERFLOW_CLAMP 1u

typedef struct {
    int32_t     code;
    int32_t     sys_errno;       /* 仅 IO_ERROR 时非 0 */
    const char* message;         /* UTF-8，由 symusic_error_clear 释放 */
    size_t      message_len;
    size_t      byte_offset;     /* 仅 has_byte_offset != 0 时有效 */
    uint8_t     has_byte_offset; /* 0 或 1 */
} symusic_error_t;

typedef struct {
    size_t  size;     /* 调用方填 sizeof(*opts)；新版库对旧版缺失字段填默认值 */
    uint8_t overflow; /* SYMUSIC_BYTE_OVERFLOW_RAISE (0) 或 SYMUSIC_BYTE_OVERFLOW_CLAMP (1) */
} symusic_midi_read_options_t;

typedef struct {
    const float* samples; /* 只读交错帧 (sample_frames * channels) */
    size_t       sample_frames;
    uint32_t     channels; /* 1 或 2 */
    int32_t      sample_rate;
} symusic_audio_buffer_t;

SYMUSIC_C_API uint32_t symusic_abi_version(void);   /* 返回 SYMUSIC_C_ABI_VERSION (1) */
SYMUSIC_C_API uint32_t symusic_c_api_version(void); /* 引擎函数表版本 */
SYMUSIC_C_API void     symusic_error_clear(symusic_error_t* err);

/* 直接收发 SymusicCScore 的 MIDI 编解码（失败时清零 *out_score；成功时调用方用 out_score->release 释放） */
SYMUSIC_C_API int32_t symusic_from_midi(
    const uint8_t*                     data,
    size_t                             len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
SYMUSIC_C_API int32_t symusic_read_midi(
    const char*                        path,
    size_t                             path_len,
    const symusic_midi_read_options_t* opts,
    SymusicCScore*                     out_score,
    symusic_error_t*                   err
);
SYMUSIC_C_API int32_t symusic_to_midi(
    const SymusicCScore* score, uint8_t** out_data, size_t* out_len, symusic_error_t* err
);
SYMUSIC_C_API int32_t symusic_write_midi(
    const SymusicCScore* score, const char* path, size_t path_len, symusic_error_t* err
);

/* 零依赖纯 MIT WAV 编码（encoding: 0 = Pcm16，1 = Float32） */
SYMUSIC_C_API int32_t symusic_to_wav(
    const symusic_audio_buffer_t* audio,
    uint8_t                       encoding,
    uint8_t**                     out_data,
    size_t*                       out_len,
    symusic_error_t*              err
);

SYMUSIC_C_API void symusic_bytes_free(uint8_t* ptr);

#ifdef __cplusplus
}
#endif
#endif /* SYMUSIC_C_H */
```

</template>

<template #pyvec-hpp>

```cpp
#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace pyvec {

// 规范化后的 C++ 切片描述（step != 0；Python 绑定先归一化负下标）
struct Slice {
    std::size_t    start = 0;
    std::size_t    count = 0;
    std::ptrdiff_t step  = 1;
};

template<typename T>
class PyVec {
public:
    using value_type      = T;
    using handle_type     = std::shared_ptr<T>;
    using iterator        = /* 随机访问值迭代器 (T&) */;
    using const_iterator  = /* 随机访问只读值迭代器 (const T&) */;
    using shared_iterator = /* 随机访问句柄迭代器 (handle_type) */;

    PyVec() = default;
    PyVec(const PyVec& other); // 深拷贝，语义对齐 std::vector
    PyVec(PyVec&& other) noexcept = default;
    PyVec& operator=(const PyVec& other);
    PyVec& operator=(PyVec&& other) noexcept = default;
    static PyVec adopt(std::vector<T>&& vec); // O(1) 接管为 Mode::Flat

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t cap);
    void                      swap(PyVec& other) noexcept;
    [[nodiscard]] bool        is_flat() const noexcept;        // 仅 Mode::Flat 为真
    [[nodiscard]] T*          flat_data() noexcept;            // 非 Flat 返回 nullptr
    [[nodiscard]] const T*    flat_data() const noexcept;      // 非 Flat 返回 nullptr
    [[nodiscard]] T&          operator[](std::size_t i);
    [[nodiscard]] const T&    operator[](std::size_t i) const;
    [[nodiscard]] T&          at(std::size_t i); // 越界抛 std::out_of_range
    [[nodiscard]] const T&    at(std::size_t i) const;
    [[nodiscard]] T&          front();
    [[nodiscard]] const T&    front() const;
    [[nodiscard]] T&          back();
    [[nodiscard]] const T&    back() const;

    iterator        begin() noexcept;        iterator        end() noexcept;
    const_iterator  begin() const noexcept;  const_iterator  end() const noexcept;
    const_iterator  cbegin() const noexcept; const_iterator  cend() const noexcept;
    shared_iterator share_begin();           shared_iterator share_end();

    [[nodiscard]] handle_type share(std::size_t i);
    void                      set_shared(std::size_t i, handle_type handle);
    void                      push_back(const T& value);
    void                      push_back(T&& value);
    template<typename... Args>
    T&                        emplace_back(Args&&... args);
    void                      push_back_shared(handle_type handle);
    void                      insert(std::size_t pos, const T& value);
    void                      insert(std::size_t pos, T&& value);
    void                      insert_shared(std::size_t pos, handle_type handle);
    [[nodiscard]] handle_type pop(std::size_t pos);
    void                      erase(std::size_t pos);
    template<typename Pred>
    std::size_t               erase_if(Pred pred);
    void                      clear() noexcept;

    void                extend(std::span<const T> values);
    void                extend_shared(PyVec& other);
    void                extend_shared(std::span<const handle_type> handles);
    [[nodiscard]] PyVec slice_shared(Slice s);
    void                replace_slice_shared(Slice s, PyVec& other);
    void                replace_slice_shared(Slice s, std::span<const handle_type> handles);
    void                erase_slice(Slice s);

    template<typename Compare = std::less<T>>
    void sort(Compare comp = {});
    void permute(std::span<const std::size_t> order);
    void reverse();

    [[nodiscard]] PyVec shallow_copy();
    bool                operator==(const PyVec& other) const;
};

// 约 20 行线程局部 4KB 页池分配器（标准别名 std::shared_ptr<T>），服务于 <= 64 B 的平凡析构类型；
// 非平凡类型直接退回 std::make_shared<T>。
template<typename T, typename... Args>
[[nodiscard]] std::shared_ptr<T> make_pinned(Args&&... args);

} // namespace pyvec
```

</template>

<template #minimidi-hpp>

```cpp
#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace minimidi {

using ByteSpan = std::span<const std::uint8_t>;

struct TpqDivision {
    std::uint16_t ticks_per_quarter;
    bool          operator==(const TpqDivision&) const = default;
};

struct SmpteDivision {
    std::int8_t  frames_per_second;
    std::uint8_t ticks_per_frame;
    bool         operator==(const SmpteDivision&) const = default;
};
using Division = std::variant<TpqDivision, SmpteDivision>;

struct Header {
    std::uint16_t format      = 1;
    std::uint16_t track_count = 0;
    Division      division    = TpqDivision{960};
    bool          operator==(const Header&) const = default;
};

enum class MetaType : std::uint8_t {
    Text          = 0x01,
    TrackName     = 0x03,
    Lyric         = 0x05,
    Marker        = 0x06,
    EndOfTrack    = 0x2F,
    SetTempo      = 0x51,
    SmpteOffset   = 0x54,
    TimeSignature = 0x58,
    KeySignature  = 0x59
};

struct TimeSignatureData {
    std::uint8_t numerator               = 4;
    std::uint8_t denominator             = 4;
    std::uint8_t clocks_per_click        = 24;
    std::uint8_t thirty_seconds_per_beat = 8;
    bool         operator==(const TimeSignatureData&) const = default;
};

struct KeySignatureData {
    std::int8_t fifths = 0; // -7..7
    bool        minor  = false;
    bool        operator==(const KeySignatureData&) const = default;
};

// 定长通道消息载荷（1..2 B；原样保留 >127 数据字节）
struct NoteOff {
    std::uint8_t pitch    = 0;
    std::uint8_t velocity = 0;
    bool         operator==(const NoteOff&) const = default;
};

struct NoteOn {
    std::uint8_t       pitch    = 0;
    std::uint8_t       velocity = 0;
    [[nodiscard]] bool is_note_off() const noexcept { return velocity == 0; }
    bool               operator==(const NoteOn&) const = default;
};

struct PolyPressure {
    std::uint8_t pitch    = 0;
    std::uint8_t pressure = 0;
    bool         operator==(const PolyPressure&) const = default;
};

struct ControlChange {
    std::uint8_t number = 0;
    std::uint8_t value  = 0;
    bool         operator==(const ControlChange&) const = default;
};

struct ProgramChange {
    std::uint8_t program = 0;
    bool         operator==(const ProgramChange&) const = default;
};

struct ChannelPressure {
    std::uint8_t pressure = 0;
    bool         operator==(const ChannelPressure&) const = default;
};

struct PitchBend {
    std::uint8_t lsb = 0;
    std::uint8_t msb = 64; // 中位 = 0（8192 -> lsb=0, msb=64）

    [[nodiscard]] std::int16_t     value() const noexcept;
    [[nodiscard]] static PitchBend from_value(std::int32_t value); // 宽入参强校验（-8192..8191）
    bool                           operator==(const PitchBend&) const = default;
};

using ChannelBody = std::variant<
    NoteOff,
    NoteOn,
    PolyPressure,
    ControlChange,
    ProgramChange,
    ChannelPressure,
    PitchBend>; // 3 B（2 B 载荷 + 1 B 标签）

// 流式 MidiTrackReader 与拥有型 MidiTrack 共享的 4 B 组合值类型
struct ChannelMessage {
    std::uint8_t channel = 0; // 0..15；只写一次，不在 7 个结构体中重复
    ChannelBody  body    = NoteOff{};

    [[nodiscard]] bool is_note_off() const noexcept;
    bool               operator==(const ChannelMessage&) const = default;
};

// 变长 Meta 与 SysEx 零拷贝载荷（type/kind 独立字段）
struct Meta {
    std::uint8_t type = 0;
    ByteSpan     data = {};

    [[nodiscard]] std::optional<std::uint32_t>     tempo_mspq() const noexcept;
    [[nodiscard]] std::optional<TimeSignatureData> time_signature() const noexcept;
    [[nodiscard]] std::optional<KeySignatureData>  key_signature() const noexcept;
    [[nodiscard]] std::string_view                 text() const noexcept;
};

struct SysEx {
    std::uint8_t kind = 0xF0; // 0xF0 或 0xF7
    ByteSpan     data = {};
};

using EventBody = std::variant<ChannelMessage, Meta, SysEx>;

// 流式 MidiTrackReader 与拥有型 MidiTrack 共同产出的唯一 Event 聚合体
struct Event {
    std::uint64_t tick = 0;
    EventBody     body = ChannelMessage{};
};

struct ParseError : std::runtime_error {
    std::size_t byte_offset = 0;
    std::size_t track_index = 0;
    std::size_t event_index = 0;
    ParseError(const std::string& msg, std::size_t off, std::size_t trk, std::size_t ev);
};

class MidiTrackReader {
public:
    [[nodiscard]] std::size_t track_index() const noexcept;
    [[nodiscard]] ByteSpan    raw_bytes() const noexcept;

    // 按文件顺序流式回调 Event；fn 返回 false 立即早停。
    // 读到 End-of-Track 时返回 eot_delta，提前停止或缺少 EOT 时返回 std::nullopt。
    template<typename Fn>
        requires(std::invocable<Fn&, const Event&> && std::convertible_to<std::invoke_result_t<Fn&, const Event&>, bool>)
    [[nodiscard]] std::optional<std::uint32_t> for_each(Fn&& fn) const;
};

class MidiFileReader {
public:
    class Iterator {
    public:
        [[nodiscard]] MidiTrackReader operator*() const noexcept;
        Iterator&                     operator++();
        bool                          operator==(std::default_sentinel_t) const noexcept;
    };

    [[nodiscard]] static MidiFileReader   from_bytes(ByteSpan bytes); // O(1) 校验文件头，零堆分配
    [[nodiscard]] const Header&           header() const noexcept;
    [[nodiscard]] Iterator                begin() const; // for (MidiTrackReader t : reader)
    [[nodiscard]] std::default_sentinel_t end() const noexcept;
};

class MidiTrackWriter {
public:
    MidiTrackWriter(const MidiTrackWriter&)            = delete;
    MidiTrackWriter& operator=(const MidiTrackWriter&) = delete;

    void write(std::uint64_t delta, ChannelMessage msg);
    void write(std::uint64_t delta, Meta msg);
    void write(std::uint64_t delta, SysEx msg);
    void write(std::uint64_t delta, const EventBody& body);
    void write_tempo(std::uint64_t delta, std::uint32_t mspq);
    void write_time_signature(std::uint64_t delta, const TimeSignatureData& ts);
    void write_key_signature(std::uint64_t delta, const KeySignatureData& ks);
    void write_text(std::uint64_t delta, MetaType type, std::string_view text);
};

class MidiFileWriter {
public:
    MidiFileWriter(std::uint32_t format, Division division);
    MidiFileWriter(std::uint32_t format, std::uint32_t ticks_per_quarter);

    template<typename Fn>
        requires(std::invocable<Fn&, MidiTrackWriter&>)
    void write_track(Fn&& fn, std::uint64_t eot_delta = 0);

    // 终结并消费 writer（之后再次调用 write_track / finish / write_file 抛 std::logic_error）
    [[nodiscard]] std::vector<std::uint8_t> finish();
    void                                    write_file(const std::filesystem::path& path);
};

// 单块 Arena 拥有型轨道：24 B 平凡可拷贝/可析构记录数组 + 单块连续 bytes_ arena。
// 零逐条 malloc、零析构循环、零第三方依赖；返回 const Event（编译期禁止 track[0] = ev）。
class MidiTrack {
public:
    std::uint32_t eot_delta = 0;

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t event_count, std::size_t payload_bytes = 0);

    [[nodiscard]] const Event operator[](std::size_t i) const noexcept;
    [[nodiscard]] const Event at(std::size_t i) const;

    class Iterator {
    public:
        using difference_type = std::ptrdiff_t;
        using value_type      = Event;

        [[nodiscard]] const Event operator*() const noexcept;
        Iterator&                 operator++() noexcept;
        Iterator                  operator++(int) noexcept;
        bool                      operator==(const Iterator&) const noexcept = default;
    };

    [[nodiscard]] Iterator begin() const noexcept;
    [[nodiscard]] Iterator end() const noexcept;

    void push(std::uint64_t tick, ChannelMessage msg);
    void push(std::uint64_t tick, Meta msg);
    void push(std::uint64_t tick, SysEx msg);
    void push(const Event& ev); // 自引用安全：若 Meta/SysEx 指向自身 bytes_ 则先暂存再扩容
    void push_tempo(std::uint64_t tick, std::uint32_t mspq);
    void push_time_signature(std::uint64_t tick, const TimeSignatureData& ts);
    void push_key_signature(std::uint64_t tick, const KeySignatureData& ks);
    void push_text(std::uint64_t tick, MetaType type, std::string_view text);

    void replace(std::size_t i, const Event& ev); // 自引用安全
    void erase(std::size_t i);
    void sort(); // 仅对 24 B POD 记录按 tick 稳定排序
    void clear() noexcept;
    void compact(); // 回收 replace() / erase() 留下的未使用 bytes_ arena 空间

    [[nodiscard]] bool operator==(const MidiTrack& other) const noexcept;

private:
    struct MetaRef {
        std::uint32_t offset;
        std::uint32_t len;
        std::uint8_t  type;
    };
    struct SysExRef {
        std::uint32_t offset;
        std::uint32_t len;
        std::uint8_t  kind;
    };
    struct Record {
        std::uint64_t                                   tick = 0;
        std::variant<ChannelMessage, MetaRef, SysExRef> body = ChannelMessage{};
    };
    std::vector<Record>       records_;
    std::vector<std::uint8_t> bytes_;
};

struct MidiFile {
    std::uint16_t          format   = 1;                // SMF Format 0, 1, or 2
    Division               division = TpqDivision{960}; // tracks.size() 为唯一轨数真相源（写出与 == 均以此为准）
    std::vector<MidiTrack> tracks;

    [[nodiscard]] static MidiFile from_bytes(ByteSpan bytes);
    [[nodiscard]] static MidiFile read_file(const std::filesystem::path& path);

    void sort();

    // 强校验 SMF 写出（校验所有线格式上限；无符号减法前先检验 tick 非递减，未排序抛 std::invalid_argument）
    [[nodiscard]] std::vector<std::uint8_t> to_bytes() const;
    void                                    write_file(const std::filesystem::path& path) const;

    // 独立原始负载回放（同样拒绝未排序 tick；保留精确 tick、顺序、含 >127 字节在内的原始负载与 EOT delta；
    // 状态字节允许确定性重编码，不承诺对 running status 原样逐字节一致）
    [[nodiscard]] std::vector<std::uint8_t> to_bytes_raw() const;
    void                                    write_file_raw(const std::filesystem::path& path) const;
    bool                                    operator==(const MidiFile&) const = default;
};

} // namespace minimidi
```

</template>

</HeaderExplorer>
