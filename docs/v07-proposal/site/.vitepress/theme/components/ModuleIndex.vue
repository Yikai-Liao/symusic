<script setup lang="ts">
import { useLang } from '../useLang'

const { isZh, go } = useLang()

const rows = [
  {
    nameEn: 'C++ Core',
    nameZh: 'C++ Core',
    ver: '0.7',
    tone: 'green',
    link: '/cpp.html',
    descEn: 'Stdlib-only C++20 public headers, single-parameter Score<T>, FluidSynth 2.6+ audio backend.',
    descZh: '公开头文件只依赖 C++20 标准库，单参数 Score<T>，音频后端换为 FluidSynth 2.6+。'
  },
  {
    nameEn: 'Bindings',
    nameZh: '语言绑定',
    ver: 'Python 0.7 / 0.8+',
    tone: 'blue',
    link: '/bindings.html',
    descEn: 'Python 0.7 binds C++ core with anchorvec; 0.8+ JS/TS and Go use native host models and call C++ for MIDI/ABC I/O & FluidSynth.',
    descZh: 'Python 0.7 基于 anchorvec 全量绑定 C++ 核心；0.8+ 的 JS/TS 与 Go 采用宿主原生模型，仅 MIDI/ABC 读写与 FluidSynth 调 C++。'
  },
  {
    nameEn: 'anchorvec',
    nameZh: 'anchorvec',
    ver: '0.7',
    tone: 'purple',
    link: '/anchorvec.html',
    descEn: 'Python-only stable-reference container replacing pyvec: fixes reference cycles and 580× slice retention.',
    descZh: '仅用于 Python 绑定的稳定引用容器（替代 pyvec）：解决循环引用，单元素切片内存降 580×。'
  },
  {
    nameEn: 'minimidi',
    nameZh: 'minimidi',
    ver: '0.7',
    tone: 'green',
    link: '/minimidi.html',
    descEn: 'Tier-1 zero-alloc streaming Standard MIDI File (SMF) parser/writer and Tier-2 lossless MidiFile Document Object Model (DOM), linked PRIVATE in Core.',
    descZh: 'Tier-1 零堆分配流式 Standard MIDI File (SMF) 读写与 Tier-2 无损 MidiFile 对象树，作为 PRIVATE 依赖隐藏在 Core 内部。'
  },
  {
    nameEn: 'CLI',
    nameZh: 'CLI',
    ver: '0.8+',
    tone: 'amber',
    link: '/cli.html',
    descEn: 'Command-line tool shipped on both PyPI (uvx symusic) and npm (npx/bunx symusic) for MIDI validation, clipping, and offline rendering.',
    descZh: '同时通过 PyPI（uvx symusic）与 npm（npx/bunx symusic）分发的命令行工具，用于 MIDI 校验、裁剪与离线渲染。'
  }
]
</script>

<template>
  <div class="mi-list">
    <button v-for="r in rows" :key="r.link" class="mi-row" @click="go(r.link)">
      <span class="mi-name">{{ isZh ? r.nameZh : r.nameEn }}</span>
      <span class="mi-tag-cell"><span class="rev-tag" :class="r.tone">{{ r.ver }}</span></span>
      <span class="mi-desc">{{ isZh ? r.descZh : r.descEn }}</span>
      <span class="mi-arr">→</span>
    </button>
  </div>
</template>

<style scoped>
.mi-list {
  display: flex;
  flex-direction: column;
  border: 1px solid var(--vp-c-divider);
  border-radius: 11px;
  overflow: hidden;
  margin: 12px 0 22px;
  background: var(--vp-c-bg);
}
.mi-row {
  display: grid;
  grid-template-columns: 112px 134px minmax(0, 1fr) 22px;
  align-items: center;
  gap: 12px;
  padding: 13px 16px;
  text-align: left;
  background: transparent;
  border: none;
  border-bottom: 1px solid var(--vp-c-divider);
  cursor: pointer;
  transition: background 0.12s ease;
}
.mi-row:last-child { border-bottom: none; }
.mi-row:hover { background: var(--vp-c-bg-soft); }
.mi-name { font-size: 14.5px; font-weight: 750; color: var(--vp-c-text-1); }
.mi-tag-cell { display: flex; align-items: center; }
.mi-desc { font-size: 14px; color: var(--vp-c-text-2); line-height: 1.5; }
.mi-arr { font-size: 15px; font-weight: 700; color: var(--vp-c-brand-1); text-align: right; }

@media (max-width: 720px) {
  .mi-row { grid-template-columns: auto auto 1fr; }
  .mi-desc { grid-column: 1 / -1; }
  .mi-arr { display: none; }
}
</style>
