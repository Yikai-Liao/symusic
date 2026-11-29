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
    descEn: '100% pure-MIT stdlib-only C++20 headers, single-parameter Score<T>, zero-dep WAV, and C99 c_score_abi.h.',
    descZh: '100% 纯 MIT 的纯标准库 C++20 头文件、单参数 Score<T>、零依赖 WAV 与 C99 交换协议 c_score_abi.h。'
  },
  {
    nameEn: 'Bindings',
    nameZh: '语言绑定',
    ver: 'Python 0.7 / 0.8+',
    tone: 'blue',
    link: '/bindings.html',
    descEn: 'Python 0.7 uses pyvec v0.2 + PEP 562 lazy extras for packages/*; 0.8+ JS/TS & Go keep native host models and call C++ for MIDI I/O.',
    descZh: 'Python 0.7 独用 pyvec v0.2 并经 PEP 562 懒加载 packages/*；0.8+ 的 JS/TS 与 Go 宿主原生持有数据，仅 MIDI 读写调 C++。'
  },
  {
    nameEn: 'pyvec',
    nameZh: 'pyvec',
    ver: '0.7 (v0.2)',
    tone: 'purple',
    link: '/pyvec.html',
    descEn: 'Python-only stable-reference container (v0.2 rewrite): eliminates reference cycles and cuts 1-element slice retention by 580×.',
    descZh: '仅用于 Python 绑定的稳定引用容器（v0.2 重写）：消除循环引用，单元素切片内存滞留降 580×。'
  },
  {
    nameEn: 'minimidi',
    nameZh: 'minimidi',
    ver: '0.7',
    tone: 'green',
    link: '/minimidi.html',
    descEn: 'Zero-dependency C++20 single-header Standard MIDI File (SMF) library (MidiFileReader/MidiFileWriter + 24B arena MidiFile), linked PRIVATE in Core.',
    descZh: '零依赖纯 C++20 单头文件 Standard MIDI File (SMF) 库（MidiFileReader/MidiFileWriter + 24B Arena MidiFile），作为 PRIVATE 依赖隐藏在 Core 内部。'
  },
  {
    nameEn: 'CLI',
    nameZh: 'CLI',
    ver: '0.7 / 0.8+',
    tone: 'green',
    link: '/cli.html',
    descEn: 'Minimal typer-slim CLI in 0.7 for AI-Native skill distribution (symusic skill show|path|install, version); expands in 0.8+ across PyPI & npm (@symusic/all) for MIDI validation, clipping, and offline rendering.',
    descZh: '0.7 率先内置极简 typer-slim CLI 分发版本绑定的 Agent Skill（symusic skill show|path|install、version）；0.8+ 在 PyPI 与 npm（@symusic/all）扩展 MIDI 校验、裁剪与离线渲染。'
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
