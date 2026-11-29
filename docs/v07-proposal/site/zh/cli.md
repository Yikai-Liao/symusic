---
title: CLI (0.8+)
---

<TrackBanner
  track="CLI"
  version="0.8+ · npx / bunx symusic"
  versionTone="amber"
  title="symusic 命令行工具 (CLI)"
  summary="随 npm symusic 包提供，基于 JavaScript / Node-API (N-API) 运行时（无需 Python），用于代码生成视频配乐与离线 MIDI 处理。"
/>

<CliWorkbench />

<DetailBox title="输入输出规则、视频帧率对齐与首版验收用例">

- **流与写文件规则**：`stdout` 仅输出结果，进度与警告走 `stderr`；`-` 读写标准流时必须显式传 `--input-format` / `--output-format`；写文件命令强制 `-o`，目标已存在无 `--force` 报错，先写同目录临时文件再原子 `rename`。
- **视频帧率对齐**：有理数帧率 `p/q` 采用整数运算 `round(f * q * sample_rate / p)`（National Television System Committee (NTSC) 电视帧率 `30000/1001` 下 900 帧 @ 48 kHz 精确得 `1,441,440` 采样帧）。
- **首版验收用例**：`Second` 坐标下 30 s @ 48 kHz 配乐（多切点、一次变速、跨切点音符、结尾静音），输出精确 `1,440,000` 帧，支持 `AbortSignal` 块边界中止，在 Node / Bun / WebAssembly (WASM) 表现一致。

</DetailBox>
