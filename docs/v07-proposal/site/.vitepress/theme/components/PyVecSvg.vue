<script setup lang="ts">
import { ref } from 'vue'
import { useLang } from '../useLang'

const { isZh, t } = useLang()

const state = ref<'flat' | 'direct' | 'indirect'>('flat')

const benches = [
  { nameEn: '1-Element Slice Retention', nameZh: '单元素切片滞留内存', oldVal: '2.4 MB', newVal: '4.1 KB', gain: '580×', newPct: 2.5 },
  { nameEn: '10k External Handle Append', nameZh: '10k 外部句柄追加', oldVal: '379 µs (ExtTable)', newVal: '44.9 µs', gain: '8.4×', newPct: 12 },
  { nameEn: '200k Note RAM', nameZh: '200k 音符内存占用', oldVal: '20 B / Note', newVal: '12.0 B / Note', gain: '-40%', newPct: 60 },
  { nameEn: '200k Random Sort', nameZh: '200k 随机排序', oldVal: '14.86 ms (timsort)', newVal: '11.11 ms', gain: '-25%', newPct: 75 }
]
</script>

<template>
  <div class="av-wrap">
    <!-- 1. Dual-Bar Benchmark Comparison (all text >= 14.2px) -->
    <div class="av-box">
      <div class="av-head">
        <span>{{ t('Measured Gains (-O3 · AddressSanitizer / UndefinedBehaviorSanitizer clean)', '重写 pyvec 的实测收益（-O3 · AddressSanitizer / UndefinedBehaviorSanitizer 通过）') }}</span>
        <span class="legend">
          <i class="lg old"></i> 0.6 / Baseline
          <i class="lg new"></i> 0.7 pyvec v0.2
        </span>
      </div>
      <div class="bench-grid">
        <div v-for="(b, i) in benches" :key="i" class="b-card">
          <div class="b-top">
            <span class="b-name">{{ isZh ? b.nameZh : b.nameEn }}</span>
            <span class="b-gain">{{ b.gain }}</span>
          </div>
          <div class="b-bars">
            <div class="bar-row">
              <div class="bar-track"><div class="bar-fill old" style="width: 100%"></div></div>
              <span class="bar-val muted">{{ b.oldVal }}</span>
            </div>
            <div class="bar-row">
              <div class="bar-track"><div class="bar-fill new" :style="{ width: `${b.newPct}%` }"></div></div>
              <span class="bar-val good">{{ b.newVal }}</span>
            </div>
          </div>
        </div>
      </div>
    </div>

    <!-- 2. Interactive 3-State Memory Diagram (880-unit viewBox) -->
    <div class="av-box">
      <div class="av-head">
        <span>{{ t('One-Way 3-State Memory Layout (click state)', '三态单向升级内存图（点击切换状态）') }}</span>
        <div class="st-tabs">
          <button :class="{ active: state === 'flat' }" @click="state = 'flat'">1. Flat</button>
          <button :class="{ active: state === 'direct' }" @click="state = 'direct'">2. PagedDirect</button>
          <button :class="{ active: state === 'indirect' }" @click="state = 'indirect'">3. PagedIndirect</button>
        </div>
      </div>

      <div class="svg-scroll">
        <!-- Flat -->
        <svg v-if="state === 'flat'" viewBox="0 0 880 198" class="mem-svg">
          <text x="18" y="34" class="t-b">Mode::Flat — std::vector&lt;T&gt;   (is_flat() == true)</text>
          <text x="18" y="62" class="t-s">{{ t('Default after load / from_numpy / score.copy(). Contiguous memory; single memcpy for NumPy.', '加载、from_numpy、score.copy() 默认态。连续内存，to_numpy 单次 memcpy。') }}</text>
          <g transform="translate(18, 84)">
            <rect v-for="k in 8" :key="k" :x="(k - 1) * 106" y="0" width="100" height="54" rx="7" class="cell-g" />
            <text v-for="k in 8" :key="'t' + k" :x="(k - 1) * 106 + 50" y="33" text-anchor="middle" class="t-mono">Note {{ k - 1 }}</text>
          </g>
          <text x="18" y="174" class="t-s">{{ t('12.0 Bytes / Note contiguous array · flat_data() returns T*', '12.0 字节 / Note 连续数组 · flat_data() 直接返回 T*') }}</text>
        </svg>

        <!-- PagedDirect -->
        <svg v-else-if="state === 'direct'" viewBox="0 0 880 236" class="mem-svg">
          <defs>
            <marker id="a-pu" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
              <path d="M0,1 L9,5 L0,9 z" fill="#8b5cf6" />
            </marker>
          </defs>
          <text x="18" y="34" class="t-b">Mode::PagedDirect — 4KB AlignedPage (256 slots)   (is_flat() == false)</text>
          <text x="18" y="62" class="t-s">{{ t('Entered on first share(i) (e.g. n = notes[0]). Never demotes back to Flat, so issued handles never dangle.', '首次 share(i)（如 n = notes[0]）进入。只升不降，已发出的引用永不悬垂。') }}</text>

          <rect x="18" y="96" width="166" height="48" rx="8" class="cell-p" />
          <text x="101" y="126" text-anchor="middle" class="t-mono-p">n = notes[0]</text>
          <line x1="184" y1="120" x2="224" y2="120" stroke="#8b5cf6" stroke-width="2.2" marker-end="url(#a-pu)" />

          <rect x="230" y="84" width="308" height="96" rx="10" class="page-box" />
          <text x="246" y="110" class="t-mono">Page 0  (4KB · [0..255])</text>
          <rect x="246" y="122" width="62" height="42" rx="6" class="cell-p" />
          <text x="277" y="149" text-anchor="middle" class="t-mono-p">N0</text>
          <rect x="316" y="122" width="62" height="42" rx="6" class="cell-n" />
          <text x="347" y="149" text-anchor="middle" class="t-mono">N1</text>
          <rect x="386" y="122" width="136" height="42" rx="6" class="cell-n" />
          <text x="454" y="149" text-anchor="middle" class="t-s">... N255</text>

          <rect x="556" y="84" width="306" height="96" rx="10" class="page-box" />
          <text x="572" y="110" class="t-mono">Page 1  (4KB · [256..511])</text>
          <rect x="572" y="122" width="274" height="42" rx="6" class="cell-n" />
          <text x="709" y="149" text-anchor="middle" class="t-s">N256..N511 ({{ t('freed if unused', '无引用即释放') }})</text>

          <text x="18" y="214" class="t-s">{{ t('O(1) bitshift lookup: pages[i >> 8][i & 255] · notes[:1] retains 4.1 KB vs 2.4 MB in 0.6.', 'O(1) 位运算寻址：pages[i >> 8][i & 255] · notes[:1] 只留 4.1 KB（0.6 为 2.4 MB）。') }}</text>
        </svg>

        <!-- PagedIndirect -->
        <svg v-else viewBox="0 0 880 264" class="mem-svg">
          <defs>
            <marker id="a-g2" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
              <path d="M0,1 L9,5 L0,9 z" fill="#10b981" />
            </marker>
            <marker id="a-p2" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
              <path d="M0,1 L9,5 L0,9 z" fill="#8b5cf6" />
            </marker>
          </defs>
          <text x="18" y="34" class="t-b">Mode::PagedIndirect — Slot Array + Tagged Pointer (bit0 = 1) + ext_owners_</text>
          <text x="18" y="62" class="t-s">{{ t('Entered on sort / insert / erase / push_back_shared(ext). Pages hold zero external refs → zero cycles.', 'sort / insert / erase 或加入外部 shared_ptr 时进入。4KB 页不存外部引用 → 零循环引用。') }}</text>

          <rect x="18" y="92" width="218" height="48" rx="7" class="cell-g" />
          <text x="127" y="122" text-anchor="middle" class="t-mono">slots[0] (bit0 = 0)</text>
          <rect x="18" y="158" width="218" height="48" rx="7" class="cell-p" />
          <text x="127" y="188" text-anchor="middle" class="t-mono-p">slots[1] (bit0 = 1)</text>

          <line x1="236" y1="116" x2="294" y2="116" stroke="#10b981" stroke-width="2.2" marker-end="url(#a-g2)" />
          <line x1="236" y1="182" x2="294" y2="182" stroke="#8b5cf6" stroke-width="2.2" marker-end="url(#a-p2)" />

          <rect x="300" y="84" width="272" height="62" rx="9" class="page-box-g" />
          <text x="436" y="111" text-anchor="middle" class="t-mono">Own 4KB AlignedPage</text>
          <text x="436" y="135" text-anchor="middle" class="t-s">{{ t('direct T* · zero external refs', '直指自有页 T* · 无外部引用') }}</text>

          <rect x="300" y="152" width="272" height="62" rx="9" class="page-box-p" />
          <text x="436" y="179" text-anchor="middle" class="t-mono-p">list.ext_owners_[idx]</text>
          <text x="436" y="203" text-anchor="middle" class="t-s">{{ t('freelist of external shared_ptr', '列表侧管理外部 shared_ptr') }}</text>

          <line x1="572" y1="183" x2="614" y2="183" stroke="#8b5cf6" stroke-width="2" stroke-dasharray="5 3" marker-end="url(#a-p2)" />
          <rect x="620" y="156" width="242" height="54" rx="9" class="cell-n" />
          <text x="741" y="189" text-anchor="middle" class="t-s">{{ t('a.append(a[0]) / other list', 'a.append(a[0]) / 跨列表共享') }}</text>

          <text x="18" y="244" class="t-s">{{ t('sort() moves slots[], keeping live handles bound to the same Note; stride >= 2 reserves bit0.', 'sort() 仅移动 slots[]，外部 Note 引用不变；槽步长 max(alignof(T), 2) 保证 bit0 空闲。') }}</text>
        </svg>
      </div>
    </div>
  </div>
</template>

<style scoped>
.av-wrap { display: flex; flex-direction: column; gap: 16px; margin: 12px 0 22px; }
.av-box { border: 1px solid var(--vp-c-divider); border-radius: 12px; padding: 15px 17px; background: var(--vp-c-bg-soft); }
.av-head { display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 8px; font-size: 14.5px; font-weight: 750; margin-bottom: 12px; }
.legend { display: inline-flex; align-items: center; gap: 6px; font-size: 14.2px; font-weight: 500; color: var(--vp-c-text-2); }
.lg { width: 12px; height: 12px; border-radius: 3px; display: inline-block; margin-left: 8px; }
.lg.old { background: var(--vp-c-text-3); opacity: 0.55; }
.lg.new { background: #10b981; }

.bench-grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 12px; }
.b-card { padding: 12px 14px; border-radius: 9px; background: var(--vp-c-bg); border: 1px solid var(--vp-c-divider); }
.b-top { display: flex; justify-content: space-between; align-items: center; gap: 8px; margin-bottom: 9px; }
.b-name { font-size: 14.5px; font-weight: 750; }
.b-gain {
  font-size: 14.2px; font-weight: 800; padding: 1px 10px; border-radius: 999px;
  background: var(--rev-new-bg); color: var(--rev-new-text); border: 1px solid var(--rev-new-border);
  white-space: nowrap;
}
.b-bars { display: flex; flex-direction: column; gap: 7px; }
.bar-row { display: grid; grid-template-columns: minmax(0, 1fr) 164px; align-items: center; gap: 10px; }
.bar-track { height: 10px; border-radius: 999px; background: var(--vp-c-bg-soft); overflow: hidden; }
.bar-fill { height: 100%; border-radius: 999px; }
.bar-fill.old { background: var(--vp-c-text-3); opacity: 0.42; }
.bar-fill.new { background: #10b981; }
.bar-val { font-family: var(--vp-font-family-mono); font-size: 14.2px; text-align: right; white-space: nowrap; }
.bar-val.muted { color: var(--vp-c-text-2); }
.bar-val.good { color: var(--rev-new-text); font-weight: 750; }

.st-tabs { display: inline-flex; border: 1px solid var(--vp-c-divider); border-radius: 7px; overflow: hidden; }
.st-tabs button {
  padding: 5px 12px; font-size: 14.2px; font-weight: 650; background: var(--vp-c-bg);
  color: var(--vp-c-text-2); border-right: 1px solid var(--vp-c-divider); cursor: pointer;
}
.st-tabs button:last-child { border-right: none; }
.st-tabs button.active { background: #8b5cf6; color: #fff; }

.svg-scroll { overflow-x: auto; background: var(--vp-c-bg); border: 1px solid var(--vp-c-divider); border-radius: 9px; padding: 8px 10px; }
.mem-svg { width: 100%; max-width: 820px; margin: 0 auto; height: auto; display: block; }
/* Below 640px the 880-unit viewBox would shrink labels under 10px; keep 720px and let the wrapper scroll. */
@media (max-width: 640px) { .mem-svg { min-width: 720px; } }
.t-b { font-size: 14px; font-weight: 750; fill: var(--vp-c-text-1); }
.t-s { font-size: 12.5px; fill: var(--vp-c-text-2); }
.t-mono { font-size: 13px; font-weight: 700; font-family: monospace; fill: var(--vp-c-text-1); }
.t-mono-p { font-size: 13px; font-weight: 700; font-family: monospace; fill: var(--rev-purple-text); }
.cell-g { fill: var(--rev-new-bg); stroke: var(--rev-new-border); stroke-width: 1.4; }
.cell-p { fill: var(--rev-purple-bg); stroke: var(--rev-purple-border); stroke-width: 1.4; }
.cell-n { fill: var(--vp-c-bg-soft); stroke: var(--vp-c-divider); stroke-width: 1.2; }
.page-box { fill: var(--vp-c-bg); stroke: var(--vp-c-divider); stroke-width: 1.4; }
.page-box-g { fill: var(--rev-new-bg); stroke: var(--rev-new-border); stroke-width: 1.4; }
.page-box-p { fill: var(--rev-purple-bg); stroke: var(--rev-purple-border); stroke-width: 1.4; }

@media (max-width: 780px) { .bench-grid { grid-template-columns: 1fr; } }
</style>
