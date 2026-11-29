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

- **0.7 极简 AI-Native CLI（`click`，BSD-3 ~300 KB，无 `rich`，随 0.7 冻结）**：随 0.7 纯 MIT Python wheel 交付（`[project.scripts] symusic = "symusic._cli:main"`，仅在 `_cli` 内延迟导入，`import symusic` 零启动开销，天然纯文本/`--json` 友好）。提供 `symusic skill show`（向 `stdout` 输出与当前版本严格绑定的 `SKILL.md`，缺失退 `4`）、`symusic skill path`、`symusic skill install [--target agents|claude|codex|cursor|project] [--global] [--force]`（默认 `--target agents`，project root 固定为当前工作目录 `cwd`；各 target 的本地 / `--global` 路径依次为 `.agents/skills/symusic` / `~/.agents/skills/symusic`、`.claude/skills/symusic` / `~/.claude/skills/symusic`、`.codex/skills/symusic` / `~/.codex/skills/symusic`、`.cursor/skills/symusic` / `~/.cursor/skills/symusic`，以及 `project` → `./skills/symusic` 且与 `--global` 冲突退 `2`；目标已存在未传 `--force` 退 `2`；兼容已有 `symusic.skill` / `python -m symusic.skill`）与 `symusic version [--json]`（`--json` 冻结 `schemaVersion: 1`、`version`、`python`、`cAbiVersion: 1`、`backends: {fluidsynth, abc}`、`includeDir`，`stderr` 错误对象为 `{"schemaVersion": 1, "code", "message"}`，退出码 `0/1/2/4`）。
- **0.8+ 命令行（0.8 开放设计，不随 0.7 冻结）。** Python 扩展 `symusic._cli:main`。npm 的 `bin.symusic` 指向编译产物 **`bindings/js/dist/cli.js`**（由 `bindings/js/src/cli.ts` 构建，因 Node 禁止执行 `node_modules/` 内的 `.ts` 文件）。两个入口都把音乐操作和诊断交给库处理。共用的 `conformance/cli/` 用例校验命令、参数、退出码 `0–5` 和 JSON 的 `schemaVersion`。
- **安装方式与许可证说明。** MIT 许可的 `symusic` npm 主包内置 MIDI。`@symusic/abc`（GPL）和 `@symusic/fluidsynth`（LGPL）是可选对等依赖，各自带有 Wasm 模块。代码中导入 `symusic` 的项目应直接声明主包和用到的配套包。命令行用户可按需显式选择混合许可全量便捷包 `npm i -g @symusic/all`（或 `npx @symusic/all render ...`）及 `uv tool install "symusic[all]"`（或 `uvx --from "symusic[all]" symusic ...`）；纯 MIT 基础命令可直接运行 `npx symusic info ...` 或 `uvx symusic ...`。两个入口都使用用户配置的包源。缺少功能时，命令以退出码 `5` 结束，并打印安装命令。
- **流、Agent 友好输出与写文件规则**：`stdout` 仅输出结果，诊断走 `stderr`；**全面抛弃一切快速刷新的进度条、spinner 与 ANSI `\r` 重绘**（0.7 移除 `pySmartDL`，`download_soundfont` 与 CLI 最多向 `stderr` 输出简洁单行里程碑日志，绝不污染 Agent 上下文窗口）；`-` 读写标准流时必须显式传 `--input-format` / `--output-format`；写文件命令强制 `-o`，目标已存在无 `--force` 报错，先写同目录临时文件再原子 `rename`。
- **视频与音频对齐。** 视频帧率为 `30000/1001`、采样率为 48 kHz 时，900 个视频帧精确对应 `1,441,440` 个采样帧。TypeScript 将整数操作数先转为 `bigint`，再计算 `round(f × q × sample_rate / p)`。返回 `number` 前，先校验舍入结果的范围。
- **首版验收。** 30 秒、48 kHz 的配乐用例包含多个切点、一次变速、跨切点的音符和结尾静音。Python 以及 Node.js、Bun 和浏览器上的 Wasm 渲染器均须输出 `1,440,000` 帧，PCM 误差须在约定容差内（JS/Wasm `AbortSignal` 属 0.8 开放设计）。

</DetailBox>
