---
title: CLI (0.8+)
---

<TrackBanner
  track="CLI"
  version="0.8+ · uvx / npx / bunx symusic"
  versionTone="amber"
  title="symusic 命令行工具 (CLI)"
  summary="通过 PyPI（uvx symusic，基于 Python wheel 的 [project.scripts] 零新增依赖入口，开箱自带 ABC 与 FluidSynth）与 npm（npx / bunx symusic，基于 JavaScript / Node-API (N-API)，无需 Python）双渠道分发，共享同一套命令行契约。"
/>

<CliWorkbench />

<DetailBox title="双渠道分发（PyPI / npm）、输入输出规则、视频帧率对齐与验收用例">

- **PyPI (`uvx`) 与 npm (`npx` / `bunx`) 同构**：双渠道共享完全一致的子命令、参数、退出码（`0–5`）、`--json` `schemaVersion` 与 `conformance/` 验收套件。PyPI `uvx symusic` 直接复用 wheel 内置的 `abcmidi` 与 FluidSynth（零新增依赖）；npm `npx`/`bunx symusic` 无需 Python（npm 侧打包 `abcmidi` 前 ABC 命令返回 `UNSUPPORTED`）。
- **流与写文件规则**：`stdout` 仅输出结果，进度与警告走 `stderr`；`-` 读写标准流时必须显式传 `--input-format` / `--output-format`；写文件命令强制 `-o`，目标已存在无 `--force` 报错，先写同目录临时文件再原子 `rename`。
- **视频帧率对齐**：有理数帧率 `p/q` 采用整数运算 `round(f * q * sample_rate / p)`（National Television System Committee (NTSC) 电视帧率 `30000/1001` 下 900 帧 @ 48 kHz 精确得 `1,441,440` 采样帧）。
- **首版验收用例**：`Second` 坐标下 30 s @ 48 kHz 配乐（多切点、一次变速、跨切点音符、结尾静音），输出精确 `1,440,000` 帧，支持 `AbortSignal` / `stop_token` 块边界中止，在 Python (`uvx`) / Node / Bun / WebAssembly (WASM) 表现一致。

</DetailBox>
