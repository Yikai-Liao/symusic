---
title: CLI (0.7 / 0.8+)
---

<TrackBanner
  track="CLI"
  version="0.7 Skill CLI · 0.8+ 完整 MIDI / 渲染"
  versionTone="green"
  title="symusic 命令行工具 (CLI)"
  summary="0.7 率先随纯 MIT Python wheel 提供极简 click CLI（BSD-3 ~300 KB、无 rich、延迟导入）以实现 AI-Native Agent Skill 分发（symusic skill show|path|install、version）；0.8+ 在 PyPI（uv tool install 'symusic[all]'）与 npm（@symusic/all）扩展为完整命令行工具。"
/>

<CliWorkbench />

<DetailBox title="0.7 Skill 分发、双端薄宿主壳架构（PyPI / npm）、输入输出规则与验收用例">

- **0.7 极简 AI-Native CLI（`click`，BSD-3 ~300 KB，无 `rich`）**：随 0.7 纯 MIT Python wheel 交付（`[project.scripts] symusic = "symusic._cli:main"`，仅在 `_cli` 内延迟导入，`import symusic` 零启动开销，天然纯文本/`--json` 友好），类比 `agent-browser` 提供 `symusic skill show`（向 `stdout` 输出与当前版本严格绑定的 `SKILL.md`）、`symusic skill path`、`symusic skill install [--target agents|claude|codex|cursor|project] [--global]` 与 `symusic version [--json]`（报告已装后端与 `symusic.get_include()`），让编程 Agent 离线即可拿到准确的 0.7 规则。
- **0.8+ 双端薄宿主壳 + 100% 走宿主包管理（不搞独立 C++ 可执行文件、不加 `-cli` 后缀、不绕开包管理自建下载源）**：PyPI（`symusic._cli:main`，在 0.7 `click` 骨架上增量扩展 ~200–300 行 + 标准库 `urllib`）与 npm（`bindings/js/src/cli.ts`，约 200–300 行内置 `node:util.parseArgs` + `fetch`，同样覆盖 `symusic skill`）均为**零业务逻辑的极薄参数分发壳**，共用同一套黑盒 `conformance/cli/` 验收套件锁死子命令、参数、退出码（`0–5`）与 `--json` `schemaVersion`。主包 `symusic` 保持 **100% 纯 MIT（~1–2 MB）** 且彻底尊重用户的 PyPI/npm 镜像与代理（npm 侧 `symusic` 将 `@symusic/fluidsynth` 与 `@symusic/abc` 声明为 `peerDependenciesMeta.*.optional = true` 以兼容严格 `pnpm`/Yarn）：日常推荐一次全局安装 `uv tool install "symusic[all]"` 或 `npm i -g @symusic/all`（`pnpm add -g @symusic/all` / `bun add -g @symusic/all`——1 KB 聚合元包，拉齐 `symusic` 与官方后端并转发 `bin.symusic`；项目内直接 `npm i @symusic/all` 即可，勿同时直列 `symusic` 与 `@symusic/all`），此后直接无参数运行 `symusic ...` / 项目内 `npx`/`bunx symusic ...`；冷机零安装跑纯 MIT 命令直接 `uvx`/`npx symusic skill|info|clip|validate`，冷机跑可选后端用 `uvx --from "symusic[all]" symusic ...` 或 `npx @symusic/all ...`（同时自动探测系统 `PATH` 上已装的 `libfluidsynth`/`abc2midi`，缺失时退出码 `5` 输出一行可直接复制的安装/运行提示）。全部音乐算法与结构化 `info`/`validate` 诊断均下沉在库层。
- **流、Agent 友好输出与写文件规则**：`stdout` 仅输出结果，诊断走 `stderr`；**全面抛弃一切快速刷新的进度条、spinner 与 ANSI `\r` 重绘**（0.7 移除 `pySmartDL`，`download_soundfont` 与 CLI 最多向 `stderr` 输出简洁单行里程碑日志，绝不污染 Agent 上下文窗口）；`-` 读写标准流时必须显式传 `--input-format` / `--output-format`；写文件命令强制 `-o`，目标已存在无 `--force` 报错，先写同目录临时文件再原子 `rename`。
- **视频帧率对齐**：有理数帧率 `p/q` 采用整数运算 `round(f * q * sample_rate / p)`（National Television System Committee (NTSC) 电视帧率 `30000/1001` 下 900 帧 @ 48 kHz 精确得 `1,441,440` 采样帧）。
- **首版验收用例**：`Second` 坐标下 30 s @ 48 kHz 配乐（多切点、一次变速、跨切点音符、结尾静音），输出精确 `1,440,000` 帧，支持 `AbortSignal` / `stop_token` 块边界中止，在 Python (`uvx`) / Node / Bun / WebAssembly (WASM) 表现一致。

</DetailBox>
