<script setup lang="ts">
import { onMounted, ref } from 'vue'
import { useLang } from '../useLang'

defineProps<{
  oldLabel?: string
  newLabel?: string
  summary?: string
  reasons?: string[]
}>()

const { t } = useLang()
const view = ref<'split' | 'unified' | 'new'>('split')

interface LineItem {
  text: string
  html: string
}

interface DiffRow {
  kind: 'same' | 'del' | 'add' | 'mod'
  oldNo: number | null
  newNo: number | null
  oldHtml: string
  newHtml: string
}

const oldSlotRef = ref<HTMLElement | null>(null)
const newSlotRef = ref<HTMLElement | null>(null)
const rows = ref<DiffRow[]>([])
const stats = ref({ added: 0, removed: 0 })
const ready = ref(false)

function extractLines(el: HTMLElement | null): LineItem[] {
  if (!el) return []
  const spans = Array.from(el.querySelectorAll('pre code > span.line'))
  const out = spans.map(sp => ({
    text: sp.textContent ?? '',
    html: sp.innerHTML || '&nbsp;'
  }))
  while (out.length > 0 && out[out.length - 1].text === '') {
    out.pop()
  }
  return out
}

function buildDiff(oldLines: LineItem[], newLines: LineItem[]): DiffRow[] {
  const n = oldLines.length
  const m = newLines.length

  const dp: Int32Array[] = Array.from({ length: n + 1 }, () => new Int32Array(m + 1))
  for (let i = n - 1; i >= 0; i--) {
    for (let j = m - 1; j >= 0; j--) {
      if (oldLines[i].text === newLines[j].text) {
        dp[i][j] = dp[i + 1][j + 1] + 1
      } else {
        dp[i][j] = dp[i + 1][j] >= dp[i][j + 1] ? dp[i + 1][j] : dp[i][j + 1]
      }
    }
  }

  type Op = { type: 'same' | 'del' | 'add'; oi: number; ni: number }
  const ops: Op[] = []
  let i = 0, j = 0
  while (i < n && j < m) {
    if (oldLines[i].text === newLines[j].text) {
      ops.push({ type: 'same', oi: i++, ni: j++ })
    } else if (dp[i + 1][j] >= dp[i][j + 1]) {
      ops.push({ type: 'del', oi: i++, ni: -1 })
    } else {
      ops.push({ type: 'add', oi: -1, ni: j++ })
    }
  }
  while (i < n) ops.push({ type: 'del', oi: i++, ni: -1 })
  while (j < m) ops.push({ type: 'add', oi: -1, ni: j++ })

  const result: DiffRow[] = []
  let k = 0
  let added = 0
  let removed = 0
  while (k < ops.length) {
    if (ops[k].type === 'same') {
      const o = ops[k]
      result.push({
        kind: 'same',
        oldNo: o.oi + 1,
        newNo: o.ni + 1,
        oldHtml: oldLines[o.oi].html,
        newHtml: newLines[o.ni].html
      })
      k++
      continue
    }

    const dels: number[] = []
    const adds: number[] = []
    while (k < ops.length && ops[k].type !== 'same') {
      if (ops[k].type === 'del') dels.push(ops[k].oi)
      else adds.push(ops[k].ni)
      k++
    }
    removed += dels.length
    added += adds.length

    const maxLen = Math.max(dels.length, adds.length)
    for (let p = 0; p < maxLen; p++) {
      const hasOld = p < dels.length
      const hasNew = p < adds.length
      result.push({
        kind: hasOld && hasNew ? 'mod' : hasOld ? 'del' : 'add',
        oldNo: hasOld ? dels[p] + 1 : null,
        newNo: hasNew ? adds[p] + 1 : null,
        oldHtml: hasOld ? oldLines[dels[p]].html : '&nbsp;',
        newHtml: hasNew ? newLines[adds[p]].html : '&nbsp;'
      })
    }
  }

  stats.value = { added, removed }
  return result
}

onMounted(() => {
  const oldLines = extractLines(oldSlotRef.value)
  const newLines = extractLines(newSlotRef.value)
  if (oldLines.length || newLines.length) {
    rows.value = buildDiff(oldLines, newLines)
    ready.value = true
  }
})
</script>

<template>
  <div class="diff-wrap">
    <div class="diff-bar">
      <div class="diff-meta">
        <span v-if="ready" class="diff-stat">
          <span class="st-add">+{{ stats.added }}</span>
          <span class="st-del">-{{ stats.removed }}</span>
        </span>
        <span v-if="summary" class="diff-sum">{{ summary }}</span>
        <span v-else-if="reasons && reasons.length" class="diff-sum">{{ reasons.join(' · ') }}</span>
      </div>
      <div class="diff-switcher" role="group">
        <button :class="{ active: view === 'split' }" @click="view = 'split'">{{ t('Split Diff', '并排 Diff') }}</button>
        <button :class="{ active: view === 'unified' }" @click="view = 'unified'">{{ t('Unified', '行内 Diff') }}</button>
        <button :class="{ active: view === 'new' }" @click="view = 'new'">0.7</button>
      </div>
    </div>

    <!-- Hidden source slots (rendered by Shiki; shown only before hydration) -->
    <div :class="ready ? 'slot-hidden' : 'ssr-fallback'">
      <div ref="oldSlotRef" class="ssr-col"><slot name="old" /></div>
      <div ref="newSlotRef" class="ssr-col"><slot name="new" /></div>
    </div>

    <!-- 1. JetBrains / VS Code Soft-Wrap Split Diff (ZERO horizontal scrollbars, auto-aligned rows) -->
    <div v-if="ready && view === 'split'" class="ide-split">
      <div class="ide-heads">
        <div class="ide-head old"><span class="dot d-old"></span>{{ oldLabel || '0.6' }}</div>
        <div class="ide-head new"><span class="dot d-new"></span>{{ newLabel || '0.7' }}</div>
      </div>
      <table class="ide-table split-tbl">
        <tbody>
          <tr v-for="(r, idx) in rows" :key="'s' + idx">
            <td class="ln" :class="{ 'is-del': r.kind === 'del' || r.kind === 'mod', 'is-gap': r.oldNo === null }">
              {{ r.oldNo ?? '' }}
            </td>
            <td class="sign" :class="{ 'is-del': r.kind === 'del' || r.kind === 'mod', 'is-gap': r.oldNo === null }">
              {{ r.kind === 'del' || r.kind === 'mod' ? '−' : '' }}
            </td>
            <td class="code left-code" :class="{ 'is-del': r.kind === 'del' || r.kind === 'mod', 'is-gap': r.oldNo === null }">
              <span class="shiki-line" v-html="r.oldHtml"></span>
            </td>

            <td class="ln right-ln" :class="{ 'is-add': r.kind === 'add' || r.kind === 'mod', 'is-gap': r.newNo === null }">
              {{ r.newNo ?? '' }}
            </td>
            <td class="sign" :class="{ 'is-add': r.kind === 'add' || r.kind === 'mod', 'is-gap': r.newNo === null }">
              {{ r.kind === 'add' || r.kind === 'mod' ? '+' : '' }}
            </td>
            <td class="code" :class="{ 'is-add': r.kind === 'add' || r.kind === 'mod', 'is-gap': r.newNo === null }">
              <span class="shiki-line" v-html="r.newHtml"></span>
            </td>
          </tr>
        </tbody>
      </table>
    </div>

    <!-- 2. Unified Inline Diff View (ZERO horizontal scrollbars) -->
    <div v-else-if="ready && view === 'unified'" class="ide-unified">
      <div class="ide-head uni">{{ oldLabel || '0.6' }} → {{ newLabel || '0.7' }}</div>
      <table class="ide-table uni-tbl">
        <tbody>
          <template v-for="(r, idx) in rows" :key="'u' + idx">
            <tr v-if="r.kind === 'same'">
              <td class="ln">{{ r.oldNo }}</td>
              <td class="ln">{{ r.newNo }}</td>
              <td class="sign"></td>
              <td class="code"><span class="shiki-line" v-html="r.newHtml"></span></td>
            </tr>
            <template v-else>
              <tr v-if="r.oldNo !== null">
                <td class="ln is-del">{{ r.oldNo }}</td>
                <td class="ln is-del"></td>
                <td class="sign is-del">−</td>
                <td class="code is-del"><span class="shiki-line" v-html="r.oldHtml"></span></td>
              </tr>
              <tr v-if="r.newNo !== null">
                <td class="ln is-add"></td>
                <td class="ln is-add">{{ r.newNo }}</td>
                <td class="sign is-add">+</td>
                <td class="code is-add"><span class="shiki-line" v-html="r.newHtml"></span></td>
              </tr>
            </template>
          </template>
        </tbody>
      </table>
    </div>

    <!-- 3. Clean 0.7 Final View -->
    <div v-else-if="ready && view === 'new'" class="ide-new">
      <div class="ide-head new"><span class="dot d-new"></span>{{ newLabel || '0.7' }}</div>
      <table class="ide-table uni-tbl">
        <tbody>
          <template v-for="(r, idx) in rows" :key="'n' + idx">
            <tr v-if="r.newNo !== null">
              <td class="ln">{{ r.newNo }}</td>
              <td class="code"><span class="shiki-line" v-html="r.newHtml"></span></td>
            </tr>
          </template>
        </tbody>
      </table>
    </div>
  </div>
</template>

<style scoped>
.diff-wrap {
  border: 1px solid var(--vp-c-divider);
  border-radius: 10px;
  overflow: hidden;
  margin: 12px 0 22px;
  background: var(--vp-code-block-bg);
}
.diff-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding: 9px 14px;
  border-bottom: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
}
.diff-meta {
  display: flex;
  align-items: center;
  gap: 10px;
  min-width: 0;
  flex-wrap: wrap;
}
.diff-stat {
  display: inline-flex;
  gap: 6px;
  font-family: var(--vp-font-family-mono);
  font-size: 13px;
  font-weight: 750;
  padding: 2px 8px;
  border-radius: 5px;
  background: var(--vp-c-bg);
  border: 1px solid var(--vp-c-divider);
  flex-shrink: 0;
}
.st-add { color: var(--rev-new-text); }
.st-del { color: var(--rev-old-text); }
.diff-sum { font-size: 14px; color: var(--vp-c-text-2); line-height: 1.5; }

.diff-switcher {
  display: inline-flex;
  border: 1px solid var(--vp-c-divider);
  border-radius: 6px;
  overflow: hidden;
  flex-shrink: 0;
}
.diff-switcher button {
  padding: 4px 11px;
  font-size: 13.2px;
  font-weight: 600;
  background: var(--vp-c-bg);
  color: var(--vp-c-text-2);
  border-right: 1px solid var(--vp-c-divider);
  cursor: pointer;
  white-space: nowrap;
}
.diff-switcher button:last-child { border-right: none; }
.diff-switcher button.active { background: var(--vp-c-brand-1); color: #fff; }

.slot-hidden { display: none !important; }
.ssr-fallback { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); }

.ide-heads {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  border-bottom: 1px solid var(--vp-c-divider);
}
.ide-head {
  display: flex;
  align-items: center;
  gap: 7px;
  padding: 7px 12px;
  font-size: 13px;
  font-weight: 700;
  font-family: var(--vp-font-family-mono);
}
.ide-head.old { background: var(--rev-old-bg); color: var(--rev-old-text); border-right: 1px solid var(--vp-c-divider); }
.ide-head.new { background: var(--rev-new-bg); color: var(--rev-new-text); }
.ide-head.uni { background: var(--vp-c-bg-soft); color: var(--vp-c-text-2); border-bottom: 1px solid var(--vp-c-divider); }
.dot { width: 7px; height: 7px; border-radius: 50%; flex-shrink: 0; }
.d-old { background: #ef4444; }
.d-new { background: #10b981; }

.ide-table {
  display: table !important;
  width: 100% !important;
  margin: 0 !important;
  border: none !important;
  border-collapse: collapse !important;
  font-family: var(--vp-font-family-mono) !important;
  font-size: 13px !important;
  line-height: 1.55 !important;
  table-layout: fixed;
}
.ide-table tr,
.ide-table tr:hover { background: transparent !important; border: none !important; }
.ide-table td {
  padding: 0 !important;
  border: none !important;
  vertical-align: top !important;
}

.split-tbl .ln   { width: 32px; }
.split-tbl .sign { width: 18px; }
.split-tbl .code { width: calc(50% - 50px); }
.uni-tbl .ln     { width: 34px; }
.uni-tbl .sign   { width: 20px; }
.uni-tbl .code   { width: auto; }

.ln {
  text-align: right;
  padding: 2px 6px 2px 4px !important;
  color: var(--vp-c-text-3);
  user-select: none;
  font-size: 12px;
  background: var(--vp-c-bg-soft);
  opacity: 0.85;
}
.right-ln { border-left: 1px solid var(--vp-c-divider) !important; }
.sign {
  text-align: center;
  user-select: none;
  font-weight: 800;
  font-size: 13px;
  padding: 2px 0 !important;
}
.code {
  padding: 2px 10px 2px 5px !important;
  white-space: pre-wrap;
  overflow-wrap: anywhere;
  word-break: break-word;
  overflow: visible;
}

/* JetBrains / VS Code semantic diff highlights */
.is-del { background: rgba(239, 68, 68, 0.13) !important; }
.sign.is-del { color: var(--rev-old-text); background: rgba(239, 68, 68, 0.2) !important; }
.ln.is-del { color: var(--rev-old-text); background: rgba(239, 68, 68, 0.16) !important; }

.is-add { background: rgba(16, 185, 129, 0.14) !important; }
.sign.is-add { color: var(--rev-new-text); background: rgba(16, 185, 129, 0.22) !important; }
.ln.is-add { color: var(--rev-new-text); background: rgba(16, 185, 129, 0.17) !important; }

/* Diagonal hatched spacer for aligned opposite side */
.is-gap {
  background: repeating-linear-gradient(
    -45deg,
    transparent,
    transparent 4px,
    rgba(148, 163, 184, 0.12) 4px,
    rgba(148, 163, 184, 0.12) 8px
  ) !important;
}

.shiki-line :deep(span) {
  color: var(--shiki-light);
}
.dark .shiki-line :deep(span) {
  color: var(--shiki-dark);
}
</style>
