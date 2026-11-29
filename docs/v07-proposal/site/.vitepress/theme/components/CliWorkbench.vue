<script setup lang="ts">
import { computed, ref } from 'vue'
import { useLang } from '../useLang'

const { isZh, t } = useLang()

const cmds = [
  {
    id: 'skill (0.7)',
    cmd: 'symusic skill show\nsymusic skill install --target agents\nsymusic version --json',
    en: 'Ships in 0.7 (click, BSD-3 ~300 KB, zero rich/ANSI bloat, lazy import): distributes the version-matched bundled 0.7 Agent Skill offline and reports installed backends & c_score_abi.h include path.',
    zh: '0.7 率先交付（click，BSD-3 ~300 KB，无 rich 彩色冗余，延迟导入）：离线输出/安装与当前 wheel 版本严格绑定的 0.7 Agent Skill，并报告可用后端与 c_score_abi.h 头文件目录。'
  },
  {
    id: 'render',
    cmd: 'symusic render input.mid --soundfont gm.sf3 --sample-rate 48000 --sample-frames 1440000 -o music.wav',
    en: '0.8+ offline FluidSynth render to exact frame count (no audio device; PyPI uv tool install \'symusic[all]\' or npm @symusic/all without Python); never auto-downloads SoundFonts.',
    zh: '0.8+ 离线渲染为 WAV，支持精确锁定采样帧数（无需音频设备；支持 PyPI uv tool install \'symusic[all]\' 与无 Python 的 npm @symusic/all）；不自动联网下载 SoundFont 音源。'
  },
  {
    id: 'clip',
    cmd: 'symusic clip input.mid --start 0 --end 30 --unit second -o cut.mid',
    en: '0.8+ window-slice using shared clip rules (--unit defaults to input time unit; --overflow clamp clamps channel bytes > 127).',
    zh: '0.8+ 按共享 clip 规则截取窗口（--unit 默认沿用输入时间单位；--overflow clamp 将 >127 通道字节截断到 127）。'
  },
  {
    id: 'info',
    cmd: 'symusic info input.mid --json',
    en: '0.8+ print ticks per quarter (tpq), track/note counts, span, and tempos; --json includes schemaVersion (errors on stderr are JSON too).',
    zh: '0.8+ 输出每四分音符 tick 数（tpq）、轨数、音符数、时长与速度；--json 带 schemaVersion，stderr 错误同步为 JSON。'
  },
  {
    id: 'validate',
    cmd: 'symusic validate input.mid --soundfont gm.sf3',
    en: '0.8+ report raw Standard MIDI File (SMF) wire issues (via minimidi::MidiFile), Score parse errors, <= 256 track / negative-time render checks, and preset fallbacks; never modifies input.',
    zh: '0.8+ 报告原始 Standard MIDI File (SMF) 线层问题（经 minimidi::MidiFile）、Score 解析错误、<=256 轨 / 负时间等渲染前置检查及音色回退，不修改原文件。'
  },
  {
    id: 'soundfont',
    cmd: 'symusic soundfont download musescore_general_sf3\nsymusic soundfont presets gm.sf3 --json',
    en: '0.8+ explicitly fetch and SHA-384-verify presets from assets/soundfonts.json, or list SoundFont 2 / 3 (SF2/SF3) banks.',
    zh: '0.8+ 显式下载并 SHA-384 校验 assets/soundfonts.json 音源，或列出 SoundFont 2 / 3（SF2/SF3）音色表。'
  }
]

const exits = [
  { code: '0', tone: 'green', en: 'Success', zh: '成功' },
  { code: '1', tone: 'red', en: 'Internal error', zh: '内部错误' },
  { code: '2', tone: 'amber', en: 'Usage / flags', zh: '参数错误' },
  { code: '3', tone: 'purple', en: 'Invalid data', zh: '输入数据非法' },
  { code: '4', tone: 'blue', en: 'I/O failure', zh: 'I/O 错误' },
  { code: '5', tone: 'amber', en: 'Missing SoundFont / capability', zh: '缺少音源或可选能力' }
]

const sel = ref('skill (0.7)')
const cur = computed(() => cmds.find(c => c.id === sel.value)!)
</script>

<template>
  <div class="cli-wrap">
    <div class="cli-box">
      <div class="cli-top">
        <span class="cli-lbl">uvx / npx / bunx symusic</span>
        <div class="cli-tabs">
          <button v-for="c in cmds" :key="c.id" :class="{ active: sel === c.id }" @click="sel = c.id">{{ c.id }}</button>
        </div>
      </div>
      <pre class="cli-term"><code>$ {{ cur.cmd }}</code></pre>
      <div class="cli-desc">{{ isZh ? cur.zh : cur.en }}</div>
    </div>

    <div class="exit-strip">
      <span class="ex-lbl">{{ t('Exit Codes', '退出码') }}</span>
      <div class="ex-row">
        <span v-for="e in exits" :key="e.code" class="ex-chip">
          <b :class="e.tone">{{ e.code }}</b> {{ isZh ? e.zh : e.en }}
        </span>
      </div>
    </div>
  </div>
</template>

<style scoped>
.cli-wrap { display: flex; flex-direction: column; gap: 12px; margin: 12px 0 20px; }
.cli-box { border: 1px solid var(--vp-c-divider); border-radius: 11px; overflow: hidden; background: var(--vp-c-bg); }
.cli-top {
  display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 8px;
  padding: 10px 15px; border-bottom: 1px solid var(--vp-c-divider); background: var(--vp-c-bg-soft);
}
.cli-lbl { font-size: 14.2px; font-weight: 750; font-family: monospace; color: var(--vp-c-text-1); }
.cli-tabs { display: flex; flex-wrap: wrap; gap: 6px; }
.cli-tabs button {
  padding: 4px 11px; border-radius: 6px; font-size: 14.2px; font-weight: 650; font-family: monospace;
  background: var(--vp-c-bg); color: var(--vp-c-text-2); border: 1px solid var(--vp-c-divider); cursor: pointer;
}
.cli-tabs button.active { background: var(--vp-c-brand-1); color: #fff; border-color: var(--vp-c-brand-1); }
.cli-term { margin: 0 !important; padding: 14px 16px !important; background: #0f172a; color: #e2e8f0; font-size: 14.2px; line-height: 1.6; white-space: pre-wrap; word-break: break-word; border-radius: 0 !important; border: none !important; }
.cli-desc { padding: 12px 16px; font-size: 14.2px; color: var(--vp-c-text-1); line-height: 1.55; border-top: 1px solid var(--vp-c-divider); }

.exit-strip {
  display: flex; align-items: center; flex-wrap: wrap; gap: 10px;
  padding: 12px 15px; border-radius: 9px; border: 1px solid var(--vp-c-divider); background: var(--vp-c-bg-soft);
}
.ex-lbl { font-size: 14.2px; font-weight: 800; color: var(--vp-c-text-1); }
.ex-row { display: flex; flex-wrap: wrap; gap: 8px; }
.ex-chip { font-size: 14.2px; padding: 3px 10px; border-radius: 6px; background: var(--vp-c-bg); border: 1px solid var(--vp-c-divider); }
.ex-chip b { font-family: monospace; margin-right: 4px; }
.ex-chip b.green  { color: var(--rev-new-text); }
.ex-chip b.red    { color: var(--rev-old-text); }
.ex-chip b.amber  { color: var(--rev-warn-text); }
.ex-chip b.purple { color: var(--rev-purple-text); }
.ex-chip b.blue   { color: var(--rev-blue-text); }
</style>
