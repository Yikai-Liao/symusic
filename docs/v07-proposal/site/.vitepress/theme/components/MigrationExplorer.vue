<script setup lang="ts">
import { computed, ref } from 'vue'
import items from './migration-data.json'
import { useLang } from '../useLang'

const { isZh, t } = useLang()

interface MigItem {
  lang: string
  sev: string
  cat: string
  old: string
  new: string
  note: string
  noteEn?: string
}

const allItems = items as MigItem[]
const q = ref('')
const sev = ref('all')
const track = ref('all')

const counts = computed(() => ({
  all: allItems.length,
  trap: allItems.filter(x => x.sev === 'Silent trap').length,
  dep: allItems.filter(x => x.sev === 'Deprecated').length,
  brk: allItems.filter(x => x.sev === 'Breaking').length,
  ren: allItems.filter(x => x.sev === 'Renamed').length,
  core: allItems.filter(x => x.sev === 'C++ Core').length,
  py: allItems.filter(x => x.lang === 'Python').length,
  cpp: allItems.filter(x => x.lang === 'C++').length
}))

const filtered = computed(() => {
  const kw = q.value.trim().toLowerCase()
  return allItems.filter(it => {
    const okTrack =
      track.value === 'all' ||
      (track.value === 'py' && it.lang === 'Python') ||
      (track.value === 'cpp' && it.lang === 'C++')
    const okSev =
      sev.value === 'all' ||
      (sev.value === 'trap' && it.sev === 'Silent trap') ||
      (sev.value === 'dep' && it.sev === 'Deprecated') ||
      (sev.value === 'brk' && it.sev === 'Breaking') ||
      (sev.value === 'ren' && it.sev === 'Renamed') ||
      (sev.value === 'core' && it.sev === 'C++ Core')
    const okQ =
      !kw ||
      it.old.toLowerCase().includes(kw) ||
      it.new.toLowerCase().includes(kw) ||
      it.cat.toLowerCase().includes(kw) ||
      it.note.toLowerCase().includes(kw) ||
      (it.noteEn && it.noteEn.toLowerCase().includes(kw))
    return okTrack && okSev && okQ
  })
})

const sevTone = (s: string) => {
  if (s === 'Silent trap') return 'red'
  if (s === 'Deprecated') return 'amber'
  if (s === 'Breaking') return 'purple'
  if (s === 'Renamed') return 'blue'
  return 'green'
}
</script>

<template>
  <div class="mig-root">
    <div class="mig-bar">
      <div class="mig-search-row">
        <input
          v-model="q"
          type="search"
          :placeholder="t('Filter API, keyword, or reason (clip, tpq, pedals, Tempo, render, sort, copy)...', '筛选 API / 关键字（如 clip, tpq, pedals, Tempo, render, sort, copy）...')"
        />
        <span class="mig-count">{{ filtered.length }} / {{ counts.all }}</span>
      </div>

      <div class="mig-filter-rows">
        <div class="mig-pills">
          <span class="f-lbl">{{ t('Track', '维度') }}:</span>
          <button :class="{ active: track === 'all' }" @click="track = 'all'">{{ t('All', '全部') }} ({{ counts.all }})</button>
          <button :class="{ active: track === 'py' }" @click="track = 'py'">Python ({{ counts.py }})</button>
          <button :class="{ active: track === 'cpp' }" @click="track = 'cpp'">C++ Core ({{ counts.cpp }})</button>
        </div>

        <div class="mig-pills">
          <span class="f-lbl">{{ t('Severity', '级别') }}:</span>
          <button :class="{ active: sev === 'all' }" @click="sev = 'all'">{{ t('Any', '不限') }}</button>
          <button :class="{ active: sev === 'trap' }" @click="sev = 'trap'">⚠️ {{ t('Silent trap', '静默陷阱') }} ({{ counts.trap }})</button>
          <button :class="{ active: sev === 'dep' }" @click="sev = 'dep'">⏳ {{ t('Deprecated', '0.7 兼容告警') }} ({{ counts.dep }})</button>
          <button :class="{ active: sev === 'brk' }" @click="sev = 'brk'">Breaking ({{ counts.brk }})</button>
          <button :class="{ active: sev === 'ren' }" @click="sev = 'ren'">Renamed ({{ counts.ren }})</button>
          <button :class="{ active: sev === 'core' }" @click="sev = 'core'">C++ Core ({{ counts.core }})</button>
        </div>
      </div>
    </div>

    <div class="mig-cards">
      <article v-for="(it, idx) in filtered" :key="idx" class="mig-card" :class="`tone-${sevTone(it.sev)}`">
        <div class="mc-top">
          <div class="mc-badges">
            <span class="rev-tag" :class="sevTone(it.sev)">{{ it.sev }}</span>
            <span class="rev-tag" :class="it.lang === 'C++' ? 'green' : 'blue'">{{ it.lang }}</span>
            <span class="mc-cat">{{ it.cat }}</span>
          </div>
        </div>

        <div class="mc-diff">
          <div class="mc-side old">
            <span class="diff-gutter old">−</span>
            <pre>{{ it.old }}</pre>
          </div>
          <div class="mc-side new">
            <span class="diff-gutter new">+</span>
            <pre>{{ it.new }}</pre>
          </div>
        </div>

        <div class="mc-note">
          <span>{{ isZh ? it.note : (it.noteEn || it.note) }}</span>
        </div>
      </article>
    </div>
  </div>
</template>

<style scoped>
.mig-bar {
  display: flex;
  flex-direction: column;
  gap: 10px;
  padding: 14px 16px;
  border-radius: 12px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
  margin-bottom: 16px;
}
.mig-search-row { display: flex; align-items: center; gap: 10px; }
.mig-search-row input {
  flex: 1;
  padding: 8px 13px;
  border-radius: 8px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  font-size: 13.5px;
}
.mig-count {
  font-family: var(--vp-font-family-mono);
  font-size: 12.5px;
  font-weight: 750;
  color: var(--vp-c-text-2);
  white-space: nowrap;
}
.mig-filter-rows { display: flex; flex-wrap: wrap; gap: 10px 18px; align-items: center; }
.mig-pills { display: flex; flex-wrap: wrap; gap: 6px; align-items: center; }
.f-lbl { font-size: 11.5px; font-weight: 800; color: var(--vp-c-text-2); }
.mig-pills button {
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 12px;
  font-weight: 600;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  color: var(--vp-c-text-2);
  cursor: pointer;
}
.mig-pills button.active {
  background: var(--vp-c-brand-1);
  color: #fff;
  border-color: var(--vp-c-brand-1);
}

.mig-cards { display: flex; flex-direction: column; gap: 11px; }
.mig-card {
  border: 1px solid var(--vp-c-divider);
  border-radius: 11px;
  padding: 13px 16px;
  background: var(--vp-c-bg-soft);
}
.mig-card.tone-red    { border-left: 3px solid #ef4444; }
.mig-card.tone-amber  { border-left: 3px solid #f59e0b; }
.mig-card.tone-purple { border-left: 3px solid #8b5cf6; }
.mig-card.tone-blue   { border-left: 3px solid #3b82f6; }
.mig-card.tone-green  { border-left: 3px solid #10b981; }

.mc-top { margin-bottom: 9px; }
.mc-badges { display: flex; align-items: center; flex-wrap: wrap; gap: 7px; }
.mc-cat { font-size: 12px; font-weight: 700; color: var(--vp-c-text-2); }

.mc-diff {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  border-radius: 8px;
  overflow: hidden;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
}
.mc-side {
  display: flex;
  align-items: stretch;
  min-width: 0;
}
.mc-side.old {
  background: rgba(239, 68, 68, 0.1);
  border-right: 1px solid var(--vp-c-divider);
}
.mc-side.new {
  background: rgba(16, 185, 129, 0.11);
}
.diff-gutter {
  width: 24px;
  flex-shrink: 0;
  display: flex;
  align-items: center;
  justify-content: center;
  font-family: var(--vp-font-family-mono);
  font-size: 13px;
  font-weight: 800;
  user-select: none;
}
.diff-gutter.old { color: var(--rev-old-text); background: rgba(239, 68, 68, 0.18); }
.diff-gutter.new { color: var(--rev-new-text); background: rgba(16, 185, 129, 0.2); }
.mc-side pre {
  margin: 0 !important;
  padding: 7px 11px !important;
  background: transparent !important;
  font-size: 12.6px !important;
  line-height: 1.5 !important;
  white-space: pre-wrap;
  word-break: break-word;
  color: var(--vp-c-text-1);
}

.mc-note {
  margin-top: 9px;
  padding-top: 8px;
  border-top: 1px dashed var(--vp-c-divider);
  font-size: 14px;
  line-height: 1.55;
  color: var(--vp-c-text-2);
}

@media (max-width: 780px) {
  .mc-diff { grid-template-columns: 1fr; }
  .mc-side.old { border-right: none; border-bottom: 1px solid var(--vp-c-divider); }
}
</style>
