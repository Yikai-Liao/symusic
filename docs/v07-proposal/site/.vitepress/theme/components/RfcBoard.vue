<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import { useLang } from '../useLang'

const { isZh, t } = useLang()

type Verdict = 'pending' | 'approved' | 'revise'
const STORAGE_KEY = 'symusic-v07-rfc-verdicts'

interface Decision {
  id: string
  scope: '0.7' | '0.8+'
  titleEn: string
  titleZh: string
  proposalEn: string
  proposalZh: string
  altEn: string
  altZh: string
  focusEn: string
  focusZh: string
}

const decisions: Decision[] = [
  {
    id: 'rfc-1',
    scope: '0.7',
    titleEn: '1. Writing Sustain Pedals via Control Change 64 (CC64)',
    titleZh: '1. Control Change 64 (CC64) 延音踏板是否提供写入辅助方法',
    proposalEn: 'Write pedals as ControlChange(time, 64, 127) and ControlChange(end, 64, 0) directly in track.controls.',
    proposalZh: '不新增写入方法，直接向 track.controls 写入一对 ControlChange(time, 64, 127) 与 ControlChange(end, 64, 0)。',
    altEn: 'Add a convenience method such as track.add_pedal(time, duration) that appends the CC64 pair.',
    altZh: '在 Track 上提供 track.add_pedal(time, duration)，自动追加对应的 CC64 开/关事件对。',
    focusEn: 'CC64 as the single stored representation is fixed; evaluate whether explicit pair construction is ergonomic enough for tokenizer decoders.',
    focusZh: '底层仅存 CC64 的表示已确定；此处评估 Tokenizer 解码踏板时，显式写入一对 CC64 事件是否足够便捷。'
  },
  {
    id: 'rfc-2',
    scope: '0.7',
    titleEn: '2. In-Place Mutators vs Returning Transforms',
    titleZh: '2. 原地修改与返回新对象的边界划分',
    proposalEn: 'sort and shift_* mutate in place (returning None); filtered, clip, adjust_time, to, and resample return new objects.',
    proposalZh: 'sort 与 shift_* 原地修改（返回 None）；filtered、clip、adjust_time、to 与 resample 返回新对象。',
    altEn: 'Keep an in-place clip path for mutating through shared list aliases.',
    altZh: '额外保留原地 clip 接口，支持穿透共享别名修改。',
    focusEn: 'Confirm whether downstream code genuinely depends on in-place clip mutating through shared references.',
    focusZh: '需确认下游代码是否存在必须依赖原地 clip 穿透多处共享引用的使用场景。'
  },
  {
    id: 'rfc-3',
    scope: '0.7',
    titleEn: '3. Raise on MIDI Data Bytes > 127 by Default',
    titleZh: '3. MIDI 读取默认 overflow="raise"',
    proposalEn: 'overflow="raise" (default) rejects channel data bytes > 127 with ParseError; pass overflow="clamp" to clamp to 127.',
    proposalZh: '默认 overflow="raise"，遇到大于 127 的通道数据字节抛出 ParseError；传入 overflow="clamp" 时截断至 127。',
    altEn: 'Clamp out-of-range bytes by default and opt into raising.',
    altZh: '默认截断越界字节，将越界报错改为可选参数。',
    focusEn: 'Raising by default surfaces corrupt files early; evaluate the migration cost of adding overflow="clamp" for legacy datasets.',
    focusZh: '默认报错有助于及早暴露异常文件；需评估既有历史数据集改传 overflow="clamp" 的迁移成本。'
  },
  {
    id: 'rfc-4',
    scope: '0.7',
    titleEn: '4. EventList[Note[Tick]] & Time-Unit Type Narrowing',
    titleZh: '4. EventList[Note[Tick]] 与时间单位类型窄化',
    proposalEn: 'Export only the generic EventList[Note[Tick]] and EventList.from_numpy(Note, ...); narrow time units via score.ttype is Tick.',
    proposalZh: '仅导出泛型 EventList[Note[Tick]] 与 EventList.from_numpy(Note, ...)；运行时以 score.ttype is Tick 判定时间单位。',
    altEn: 'Export convenience aliases such as NoteList[Tick] or TypeIs predicates like is_tick_score(score).',
    altZh: '额外导出 NoteList[Tick] 别名或 is_tick_score(score)（TypeIs）类型守卫函数。',
    focusEn: 'Balance type-annotation brevity against keeping the top-level export surface minimal.',
    focusZh: '权衡类型标注简洁度与顶层导出符号数量。'
  },
  {
    id: 'rfc-5',
    scope: '0.7',
    titleEn: '5. Default Note velocity = 64',
    titleZh: '5. Note 默认力度 velocity = 64',
    proposalEn: 'Omitted velocity defaults to 64 (0x40, MIDI 1.0 recommended default, aligned with mido and muspy).',
    proposalZh: '省略 velocity 时默认取 64（0x40，遵循 MIDI 1.0 推荐默认值，与 mido、muspy 一致）。',
    altEn: 'Keep velocity as a required parameter.',
    altZh: '保持 velocity 为必填参数。',
    focusEn: '0.6 core bindings defaulted to 0 (producing silent notes); default 64 makes Note(0, 480, 60) immediately audible.',
    focusZh: '0.6 核心绑定默认 0 会产生静默音符；默认 64 使 Note(0, 480, 60) 可直接发声。'
  },
  {
    id: 'q-json',
    scope: '0.8+',
    titleEn: '6. Dedicated Score JSON Format',
    titleZh: '6. 是否新增 Score JSON 文本格式',
    proposalEn: 'Not scheduled for 0.8. Agents authoring video soundtracks generate TypeScript or Python loops more reliably than flat note JSON arrays.',
    proposalZh: '0.8 不纳入计划。Agent 编写视频配乐时，直接生成带循环的 TypeScript / Python 比编写扁平 JSON 音符数组更可靠。',
    altEn: 'Derive a cross-language snake_case JSON schema from C++ detail::event_fields (with ticks per quarter tpq and microseconds per quarter mspq).',
    altZh: '若后续确有跨语言文本交换需求，从 C++ detail::event_fields 派生 snake_case Schema（含 tpq 每四分音符 tick 数与 mspq 每四分音符微秒数）。',
    focusEn: 'Defer until concrete downstream demand justifies maintaining another serialization schema.',
    focusZh: '等待明确的实际需求后再评估是否维护新的序列化格式。'
  },
  {
    id: 'q-wasm',
    scope: '0.8+',
    titleEn: '7. JS / Wasm Loader Injection & Optional Companion Registration',
    titleZh: '7. JS / Wasm 模块加载注入与可选配套包注册方式',
    proposalEn: 'Keep the JS/Wasm facade explicitly open until 0.8 (0.7 freezes only semantics.md and c_score_abi.h); support bundler/CSP/offline environments via explicit init({ wasm, fluidsynth, abc }) injection and optional WASI/Wasm companion packages.',
    proposalZh: 'JS / Wasm 门面明确留到 0.8 定稿（0.7 仅冻结 semantics.md 与 c_score_abi.h）；面向打包器/CSP/离线环境提供显式 init({ wasm, fluidsynth, abc }) 注入与独立 WASI/Wasm 配套包。',
    altEn: 'Auto-discover companion packages via dynamic imports without an explicit init() options object.',
    altZh: '不设显式 init() 配置对象，改为运行期动态 import 自动探测可选配套包。',
    focusEn: 'Preserve pure-MIT licensing for the base npm package while working reliably across Vite, Webpack, Cloudflare Workers, Deno, Bun, and offline browsers.',
    focusZh: '保持主 npm 包纯 MIT 许可边界，同时确保在 Vite、Webpack、Cloudflare Workers、Bun 与离线浏览器中稳定加载。'
  }
]

const verdicts = ref<Record<string, Verdict>>({})

onMounted(() => {
  try {
    const saved = localStorage.getItem(STORAGE_KEY)
    if (saved) verdicts.value = JSON.parse(saved)
  } catch {}
})

const setVerdict = (id: string, v: Verdict) => {
  verdicts.value = { ...verdicts.value, [id]: v }
  try { localStorage.setItem(STORAGE_KEY, JSON.stringify(verdicts.value)) } catch {}
}

const getVerdict = (id: string): Verdict => verdicts.value[id] || 'pending'

const summary = computed(() => {
  let approved = 0, revise = 0
  for (const d of decisions) {
    const v = getVerdict(d.id)
    if (v === 'approved') approved++
    if (v === 'revise') revise++
  }
  return { approved, revise, pending: decisions.length - approved - revise }
})
</script>

<template>
  <div class="rfc-root">
    <div class="rfc-summary">
      <b>{{ t('Review Status (saved in localStorage)', '审阅进度（仅保存在本地浏览器）') }}</b>
      <div class="rs-badges">
        <span class="rev-tag green">{{ t('OK', '同意') }}: {{ summary.approved }}</span>
        <span class="rev-tag red">{{ t('Change', '需改') }}: {{ summary.revise }}</span>
        <span class="rev-tag amber">{{ t('Pending', '待定') }}: {{ summary.pending }}</span>
      </div>
    </div>

    <div class="rfc-list">
      <article v-for="d in decisions" :key="d.id" class="rfc-card" :class="`st-${getVerdict(d.id)}`">
        <div class="rfc-head">
          <div class="rfc-title-wrap">
            <span class="rev-tag" :class="d.scope === '0.7' ? 'purple' : 'amber'">{{ d.scope }}</span>
            <h3>{{ isZh ? d.titleZh : d.titleEn }}</h3>
          </div>
          <div class="rfc-actions">
            <button :class="{ active: getVerdict(d.id) === 'pending' }" @click="setVerdict(d.id, 'pending')">{{ t('Pending', '待定') }}</button>
            <button class="ok" :class="{ active: getVerdict(d.id) === 'approved' }" @click="setVerdict(d.id, 'approved')">✓ {{ t('OK', '同意') }}</button>
            <button class="no" :class="{ active: getVerdict(d.id) === 'revise' }" @click="setVerdict(d.id, 'revise')">✎ {{ t('Change', '需改') }}</button>
          </div>
        </div>

        <div class="rfc-split">
          <div class="rfc-box prop">
            <span class="rb-tag">{{ t('Proposal', '提案方案') }}</span>
            <p>{{ isZh ? d.proposalZh : d.proposalEn }}</p>
          </div>
          <div class="rfc-box alt">
            <span class="rb-tag">{{ t('Alternative', '备选') }}</span>
            <p>{{ isZh ? d.altZh : d.altEn }}</p>
          </div>
        </div>

        <div class="rfc-focus">
          <span class="rf-lbl">{{ t('RATIONALE', '权衡') }}</span>
          <span>{{ isZh ? d.focusZh : d.focusEn }}</span>
        </div>
      </article>
    </div>
  </div>
</template>

<style scoped>
.rfc-root { display: flex; flex-direction: column; gap: 16px; margin: 14px 0 24px; }
.rfc-summary {
  display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 10px;
  padding: 12px 16px; border-radius: 11px; background: var(--vp-c-bg-soft); border: 1px solid var(--vp-c-divider); font-size: 14px;
}
.rs-badges { display: flex; gap: 8px; flex-wrap: wrap; }
.rfc-list { display: flex; flex-direction: column; gap: 14px; }
.rfc-card { border: 1px solid var(--vp-c-divider); border-radius: 12px; padding: 16px 18px; background: var(--vp-c-bg-soft); }
.rfc-card.st-approved { border-left: 4px solid #10b981; }
.rfc-card.st-revise   { border-left: 4px solid #ef4444; }
.rfc-card.st-pending  { border-left: 4px solid #f59e0b; }

.rfc-head { display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 10px; margin-bottom: 12px; }
.rfc-title-wrap { display: flex; align-items: center; gap: 8px; }
.rfc-title-wrap h3 { margin: 0 !important; font-size: 15.5px !important; font-weight: 800 !important; }
.rfc-actions { display: inline-flex; border: 1px solid var(--vp-c-divider); border-radius: 7px; overflow: hidden; }
.rfc-actions button {
  padding: 4px 11px; font-size: 13px; font-weight: 650; background: var(--vp-c-bg);
  color: var(--vp-c-text-2); border-right: 1px solid var(--vp-c-divider); cursor: pointer;
}
.rfc-actions button:last-child { border-right: none; }
.rfc-actions button.active { background: var(--vp-c-brand-1); color: #fff; }
.rfc-actions button.ok.active { background: #10b981; color: #fff; }
.rfc-actions button.no.active { background: #ef4444; color: #fff; }

.rfc-split { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; }
.rfc-box { padding: 11px 14px; border-radius: 9px; background: var(--vp-c-bg); border: 1px solid var(--vp-c-divider); }
.rfc-box.prop { border-top: 2px solid #10b981; }
.rfc-box.alt  { border-top: 2px solid var(--vp-c-text-3); }
.rb-tag { display: block; font-size: 12.5px; font-weight: 800; color: var(--vp-c-text-2); margin-bottom: 5px; }
.rfc-box p { margin: 0 !important; font-size: 14px !important; line-height: 1.55; color: var(--vp-c-text-1); }

.rfc-focus {
  margin-top: 10px; padding-top: 9px; border-top: 1px dashed var(--vp-c-divider);
  display: flex; align-items: baseline; gap: 8px; font-size: 14px; color: var(--vp-c-text-2); line-height: 1.55;
}
.rf-lbl {
  font-size: 12px; font-weight: 800; padding: 1.5px 7px; border-radius: 4px;
  background: var(--vp-c-brand-soft); color: var(--vp-c-brand-1); flex-shrink: 0;
}

@media (max-width: 780px) { .rfc-split { grid-template-columns: 1fr; } }
</style>
