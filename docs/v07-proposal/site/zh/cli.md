---
title: CLI (0.8+)
---

<TrackBanner
  track="CLI"
  version="0.8+ · uvx / npx / bunx symusic"
  versionTone="amber"
  title="symusic 命令行工具 (CLI)"
  summary="通过 PyPI（推荐 uv tool install 'symusic[all]' 或纯 MIT 轻量 uvx symusic）与 npm（npx / bunx symusic，基于 JavaScript / Node-API (N-API)，无需 Python）双渠道分发，100% 走宿主包管理器的镜像与代理，共享同一套命令行契约。"
/>

<CliWorkbench />

<DetailBox title="双端薄宿主壳架构（PyPI / npm）、输入输出规则、视频帧率对齐与验收用例">

- **双端薄宿主壳 + 100% 走宿主包管理（不搞独立 C++ 可执行文件、不加 `-cli` 后缀、不绕开包管理自建下载源）**：PyPI（`symusic._cli:main`，约 200–300 行标准库 `argparse` + `urllib`）与 npm（`bindings/js/src/cli.ts`，约 200–300 行内置 `node:util.parseArgs` + `fetch`）均为**零业务逻辑的极薄参数分发壳**，共用同一套黑盒 `conformance/cli/` 验收套件锁死子命令、参数、退出码（`0–5`）与 `--json` `schemaVersion`。主包 `symusic` 保持 **100% 纯 MIT（~1–2 MB）** 且彻底尊重用户的 PyPI/npm 镜像与代理（npm 侧 `symusic` 将 `@symusic/fluidsynth` 与 `@symusic/abc` 声明为 `peerDependenciesMeta.*.optional = true` 以兼容严格 `pnpm`/Yarn）：日常推荐一次全局安装 `uv tool install "symusic[all]"` 或 `npm i -g @symusic/all`（`pnpm add -g @symusic/all` / `bun add -g @symusic/all`——1 KB 聚合元包，拉齐 `symusic` 与官方后端并转发 `bin.symusic`；项目内直接 `npm i @symusic/all` 即可，勿同时直列 `symusic` 与 `@symusic/all`），此后直接无参数运行 `symusic ...` / 项目内 `npx`/`bunx symusic ...`；冷机零安装跑纯 MIT 命令直接 `uvx`/`npx symusic info/clip/validate`，冷机跑可选后端用 `uvx --from "symusic[all]" symusic ...` 或 `npx @symusic/all ...`（同时自动探测系统 `PATH` 上已装的 `libfluidsynth`/`abc2midi`，缺失时退出码 `5` 输出一行可直接复制的安装/运行提示）。全部音乐算法与结构化 `info`/`validate` 诊断均下沉在库层。
- **流与写文件规则**：`stdout` 仅输出结果，进度与警告走 `stderr`；`-` 读写标准流时必须显式传 `--input-format` / `--output-format`；写文件命令强制 `-o`，目标已存在无 `--force` 报错，先写同目录临时文件再原子 `rename`。
- **视频帧率对齐**：有理数帧率 `p/q` 采用整数运算 `round(f * q * sample_rate / p)`（National Television System Committee (NTSC) 电视帧率 `30000/1001` 下 900 帧 @ 48 kHz 精确得 `1,441,440` 采样帧）。
- **首版验收用例**：`Second` 坐标下 30 s @ 48 kHz 配乐（多切点、一次变速、跨切点音符、结尾静音），输出精确 `1,440,000` 帧，支持 `AbortSignal` / `stop_token` 块边界中止，在 Python (`uvx`) / Node / Bun / WebAssembly (WASM) 表现一致。

</DetailBox>
