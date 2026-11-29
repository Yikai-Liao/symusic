---
title: CLI (0.8+)
---

<TrackBanner
  track="CLI"
  version="0.8+ · uvx / npx / bunx symusic"
  versionTone="amber"
  title="symusic 命令行工具 (CLI)"
  summary="通过 PyPI（uvx symusic，基于 100% 纯 MIT wheel 的 [project.scripts] 零新增依赖入口，按需 uvx --with symusic-fluidsynth / symusic-abc）与 npm（npx / bunx symusic，基于 JavaScript / Node-API (N-API)，无需 Python）双渠道分发，共享同一套命令行契约。"
/>

<CliWorkbench />

<DetailBox title="双端薄宿主壳架构（PyPI / npm）、输入输出规则、视频帧率对齐与验收用例">

- **为什么是双端薄宿主壳（而非单一独立原生 C++ 可执行文件）**：PyPI（`symusic._cli:main`，约 200–300 行标准库 `argparse` + `urllib`）与 npm（`bindings/js/src/cli.ts`，约 200–300 行内置 `node:util.parseArgs` + `fetch`）均为**零业务逻辑的极薄参数分发壳**，共用同一套黑盒 `conformance/cli/` 验收套件锁死子命令、参数、退出码（`0–5`）与 `--json` `schemaVersion`。拆分 `packages/{symusic-fluidsynth,prestosynth,symusic-abc}/` 后，宿主薄壳天然通过各自包管理器发现可选扩展（`pip install "symusic[abc]"`、`uvx --with symusic-fluidsynth`、`npm i @symusic/fluidsynth` 与 Node/Bun 内置 WASI 跑 188 KB `abcmidi.wasm`），直接复用宿主 HTTPS/TLS 完成 `soundfont download`（C++ Core 保持零 `libcurl`/TLS），且不在 wheel 与 npm 包内重复塞入第二份编译好的核心二进制。全部音乐算法与结构化 `info`/`validate` 诊断逻辑均下沉在库层。
- **流与写文件规则**：`stdout` 仅输出结果，进度与警告走 `stderr`；`-` 读写标准流时必须显式传 `--input-format` / `--output-format`；写文件命令强制 `-o`，目标已存在无 `--force` 报错，先写同目录临时文件再原子 `rename`。
- **视频帧率对齐**：有理数帧率 `p/q` 采用整数运算 `round(f * q * sample_rate / p)`（National Television System Committee (NTSC) 电视帧率 `30000/1001` 下 900 帧 @ 48 kHz 精确得 `1,441,440` 采样帧）。
- **首版验收用例**：`Second` 坐标下 30 s @ 48 kHz 配乐（多切点、一次变速、跨切点音符、结尾静音），输出精确 `1,440,000` 帧，支持 `AbortSignal` / `stop_token` 块边界中止，在 Python (`uvx`) / Node / Bun / WebAssembly (WASM) 表现一致。

</DetailBox>
