<script setup lang="ts">
import { computed, ref } from 'vue'
import { useLang } from '../useLang'

const { isZh, t } = useLang()

type Mode = 'drop' | 'cut' | 'keep'
const head = ref<Mode>('drop')
const tail = ref<Mode>('keep')

const S = 100
const E = 300

const rawNotes = [
  { id: 'N1', en: 'N1 Head-cross [40, 160)', zh: 'N1 跨左界 [40, 160)', start: 40, end: 160 },
  { id: 'N2', en: 'N2 Inside [130, 240)', zh: 'N2 窗口内 [130, 240)', start: 130, end: 240 },
  { id: 'N3', en: 'N3 Tail-cross [230, 360)', zh: 'N3 跨右界 [230, 360)', start: 230, end: 360 },
  { id: 'N4', en: 'N4 Spans all [50, 350)', zh: 'N4 贯全窗 [50, 350)', start: 50, end: 350 },
  { id: 'N5', en: 'N5 At end [300, 370)', zh: 'N5 擦右界 [300, 370)', start: 300, end: 370 }
]

const tempos = [
  { t: 20, qpm: 100 },
  { t: 80, qpm: 120 },
  { t: 200, qpm: 140 },
  { t: 320, qpm: 90 },
  { t: 380, qpm: 160 }
]

const presets: { labelEn: string; labelZh: string; h: Mode; tl: Mode }[] = [
  { labelEn: 'Default (drop / keep)', labelZh: '默认 (drop / keep)', h: 'drop', tl: 'keep' },
  { labelEn: 'Wholly inside (drop / drop)', labelZh: '全在窗内 (drop / drop)', h: 'drop', tl: 'drop' },
  { labelEn: 'Hard excerpt (cut / cut)', labelZh: '双端截断 (cut / cut)', h: 'cut', tl: 'cut' },
  { labelEn: 'Keep overlapping (keep / keep)', labelZh: '跨界全留 (keep / keep)', h: 'keep', tl: 'keep' }
]

const applyPreset = (h: Mode, tl: Mode) => {
  head.value = h
  tail.value = tl
}

const computedNotes = computed(() => {
  return rawNotes.map(n => {
    if (n.end <= S || n.start >= E) {
      return { ...n, kept: false, outStart: n.start, outEnd: n.end }
    }
    const hasHead = n.start < S
    const hasTail = n.end > E
    if ((hasHead && head.value === 'drop') || (hasTail && tail.value === 'drop')) {
      return { ...n, kept: false, outStart: n.start, outEnd: n.end }
    }
    const outStart = hasHead && head.value === 'cut' ? S : n.start
    const outEnd = hasTail && tail.value === 'cut' ? E : n.end
    return { ...n, kept: true, outStart, outEnd }
  })
})

const bounds = computed(() => {
  const kept = computedNotes.value.filter(n => n.kept)
  const minOnset = kept.length ? Math.min(...kept.map(n => n.outStart)) : S
  const maxEnd = kept.length ? Math.max(...kept.map(n => n.outEnd)) : E
  return { t0: Math.min(S, minOnset), t1: Math.max(E, maxEnd) }
})

const computedTempos = computed(() => {
  const { t0, t1 } = bounds.value
  const atOrBefore = tempos.filter(x => x.t <= t0)
  const activeAtT0 = atOrBefore.length ? atOrBefore[atOrBefore.length - 1] : null
  return tempos.map(x => {
    if (activeAtT0 && x === activeAtT0) return { ...x, state: 'carried', placedAt: t0 }
    if (x.t > t0 && x.t < t1) return { ...x, state: 'kept', placedAt: x.t }
    return { ...x, state: 'dropped', placedAt: x.t }
  })
})

const pct = (x: number) => `${(x / 400) * 100}%`
const widthPct = (a: number, b: number) => `${((b - a) / 400) * 100}%`
</script>

<template>
  <div class="clip-box">
    <div class="clip-presets">
      <span class="p-lbl">{{ t('Presets', '常用组合') }}:</span>
      <button
        v-for="(p, i) in presets"
        :key="i"
        :class="{ active: head === p.h && tail === p.tl }"
        @click="applyPreset(p.h, p.tl)"
      >
        {{ isZh ? p.labelZh : p.labelEn }}
      </button>
    </div>

    <div class="clip-controls">
      <div class="ctrl-group">
        <span><code>head</code>:</span>
        <button v-for="m in (['drop', 'cut', 'keep'] as const)" :key="m" :class="{ active: head === m }" @click="head = m">
          {{ m }}
        </button>
      </div>
      <div class="ctrl-group">
        <span><code>tail</code>:</span>
        <button v-for="m in (['drop', 'cut', 'keep'] as const)" :key="m" :class="{ active: tail === m }" @click="tail = m">
          {{ m }}
        </button>
      </div>
      <code class="call-preview">score.clip(100, 300, head="{{ head }}", tail="{{ tail }}")</code>
    </div>

    <div class="grid-table">
      <div class="g-row g-axis">
        <div class="g-label">{{ t('Timeline [0..400]', '时间轴坐标 [0..400]') }}</div>
        <div class="g-lane axis-lane">
          <div class="win-band" :style="{ left: pct(S), width: widthPct(S, E) }">
            <span class="win-label">[start=100, end=300)</span>
          </div>
        </div>
      </div>

      <div v-for="n in computedNotes" :key="n.id" class="g-row">
        <div class="g-label">{{ isZh ? n.zh : n.en }}</div>
        <div class="g-lane">
          <div class="win-guide" :style="{ left: pct(S), width: widthPct(S, E) }"></div>
          <div class="bar-ghost" :style="{ left: pct(n.start), width: widthPct(n.start, n.end) }"></div>
          <div
            v-if="n.kept"
            class="bar-kept"
            :style="{ left: pct(n.outStart), width: widthPct(n.outStart, n.outEnd) }"
          >
            [{{ n.outStart }}, {{ n.outEnd }})
          </div>
          <div v-else class="bar-dropped" :style="{ left: pct(n.start) }">{{ t('dropped', '丢弃') }}</div>
        </div>
      </div>

      <div class="g-row tempo-g-row">
        <div class="g-label">
          <b>{{ t('Tempo Retention', 'Tempo 保留域') }}</b>
          <span class="t-bounds">[t0={{ bounds.t0 }}, t1={{ bounds.t1 }})</span>
        </div>
        <div class="g-lane tempo-lane">
          <div class="tempo-band" :style="{ left: pct(bounds.t0), width: widthPct(bounds.t0, bounds.t1) }"></div>
          <div
            v-for="(tp, idx) in computedTempos"
            :key="idx"
            class="tp-pin"
            :class="tp.state"
            :style="{ left: pct(tp.placedAt) }"
            :title="`raw t=${tp.t} (${tp.qpm} QPM)`"
          >
            ▲{{ tp.qpm }}<span v-if="tp.state === 'carried'">@t0</span>
          </div>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.clip-box {
  border: 1px solid var(--vp-c-divider);
  border-radius: 12px;
  overflow: hidden;
  margin: 14px 0 24px;
  background: var(--vp-c-bg-soft);
}
.clip-presets {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 8px;
  padding: 10px 14px;
  border-bottom: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
}
.p-lbl { font-size: 14.2px; font-weight: 800; color: var(--vp-c-text-2); }
.clip-presets button {
  padding: 4px 11px;
  border-radius: 999px;
  font-size: 14.2px;
  font-weight: 600;
  background: var(--vp-c-bg);
  border: 1px solid var(--vp-c-divider);
  color: var(--vp-c-text-2);
  cursor: pointer;
}
.clip-presets button.active { background: var(--vp-c-brand-soft); color: var(--vp-c-brand-1); border-color: var(--vp-c-brand-1); }

.clip-controls {
  display: flex;
  flex-wrap: wrap;
  gap: 12px;
  align-items: center;
  padding: 10px 14px;
  border-bottom: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-alt);
  font-size: 14.2px;
}
.ctrl-group { display: flex; align-items: center; gap: 6px; }
.ctrl-group button {
  padding: 4px 11px;
  border-radius: 6px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  font-size: 14.2px;
  font-weight: 650;
  cursor: pointer;
}
.ctrl-group button.active { background: var(--vp-c-brand-1); color: #fff; border-color: var(--vp-c-brand-1); }
.call-preview { margin-left: auto; font-size: 14.2px !important; }

.grid-table { background: var(--vp-c-bg); padding: 12px 16px 16px; overflow-x: auto; }
.g-row {
  display: grid;
  grid-template-columns: 215px minmax(520px, 1fr);
  align-items: center;
  gap: 14px;
  min-height: 38px;
  border-bottom: 1px dotted var(--vp-c-divider);
}
.g-row:last-child { border-bottom: none; }
.g-label { font-size: 14.2px; color: var(--vp-c-text-1); line-height: 1.35; }
.g-label b { display: block; color: var(--rev-purple-text); }
.t-bounds { font-family: monospace; font-size: 14.2px; color: var(--rev-purple-text); }

.g-lane { position: relative; height: 36px; }
.axis-lane { height: 34px; }
.win-band {
  position: absolute;
  inset: 2px 0;
  background: rgba(59, 130, 246, 0.14);
  border-left: 2px solid #3b82f6;
  border-right: 2px solid #3b82f6;
  display: flex;
  align-items: center;
  justify-content: center;
}
.win-label { font-size: 14.2px; font-weight: 750; color: var(--rev-blue-text); white-space: nowrap; }
.win-guide {
  position: absolute;
  top: 0;
  bottom: 0;
  background: rgba(59, 130, 246, 0.06);
  border-left: 1px dashed rgba(59, 130, 246, 0.45);
  border-right: 1px dashed rgba(59, 130, 246, 0.45);
  pointer-events: none;
}
.bar-ghost {
  position: absolute;
  top: 5px;
  height: 26px;
  border-radius: 5px;
  border: 1px dashed var(--vp-c-text-3);
  background: rgba(148, 163, 184, 0.14);
}
.bar-kept {
  position: absolute;
  top: 5px;
  height: 26px;
  border-radius: 5px;
  background: #10b981;
  color: #fff;
  font-size: 14.2px;
  font-weight: 700;
  display: flex;
  align-items: center;
  justify-content: center;
  white-space: nowrap;
  padding: 0 6px;
  transition: all 0.15s ease;
}
.bar-dropped { position: absolute; top: 7px; font-size: 14.2px; font-weight: 700; color: var(--rev-old-text); padding-left: 6px; }

.tempo-g-row { padding-top: 10px; }
.tempo-lane { height: 44px; }
.tempo-band {
  position: absolute;
  inset: 2px 0;
  background: var(--rev-purple-bg);
  border-left: 2px dashed #8b5cf6;
  border-right: 2px dashed #8b5cf6;
  transition: all 0.18s ease;
}
.tp-pin {
  position: absolute;
  top: 8px;
  transform: translateX(-50%);
  font-size: 14.2px;
  font-weight: 700;
  padding: 2px 7px;
  border-radius: 5px;
  white-space: nowrap;
  transition: all 0.18s ease;
}
.tp-pin.kept    { background: var(--rev-new-bg); color: var(--rev-new-text); border: 1px solid #10b981; }
.tp-pin.carried { background: var(--rev-purple-bg); color: var(--rev-purple-text); border: 1px solid #8b5cf6; }
.tp-pin.dropped { opacity: 0.4; text-decoration: line-through; color: var(--vp-c-text-2); }
</style>
