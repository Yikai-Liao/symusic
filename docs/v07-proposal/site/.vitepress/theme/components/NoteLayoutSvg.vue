<script setup lang="ts">
import { useLang } from '../useLang'

const { t } = useLang()
</script>

<template>
  <div class="nl-wrap" role="region" :aria-label="t('Note<Tick> 12-byte memory layout and validation boundaries', 'Note<Tick> 12 字节内存布局与校验边界')">
    <div class="nl-mem">
      <div class="nl-mem-head">
        <span class="nl-badge ok">Note&lt;Tick&gt; = 12 Bytes</span>
        <span class="nl-sub">{{ t('Exact 4 : 4 : 1 : 1 : 2 layout (unchanged from 0.6)', '精确 4 : 4 : 1 : 1 : 2 内存布局（与 0.6 保持一致）') }}</span>
      </div>

      <!-- Exact proportional 4:4:1:1:2 CSS grid -->
      <div class="nl-ruler">
        <div class="seg seg-b">
          <strong>time</strong>
          <span>int32 · 4 B</span>
        </div>
        <div class="seg seg-g">
          <strong>duration</strong>
          <span>int32 · 4 B</span>
        </div>
        <div class="seg seg-p" title="pitch (int8_t, 1 Byte)">
          <strong>pitch</strong>
          <span>1 B</span>
        </div>
        <div class="seg seg-a" title="velocity (int8_t, 1 Byte)">
          <strong>velocity</strong>
          <span>1 B</span>
        </div>
        <div class="seg seg-pad">
          <strong>pad</strong>
          <span>2 B</span>
        </div>
      </div>

      <!-- Byte-offset markers sharing the exact grid track template for pixel alignment -->
      <div class="nl-offsets">
        <span>0 B</span>
        <span>4 B</span>
        <span>8 B</span>
        <span>9 B</span>
        <span class="pad-off"><span>10 B</span><span>12 B</span></span>
      </div>

      <div class="nl-legend">
        <span><i class="dot p"></i><code>pitch</code> {{ t('(int8_t, 1 B, 0..127)', '（int8_t，1 B，范围 0..127）') }}</span>
        <span><i class="dot a"></i><code>velocity</code> {{ t('(int8_t, 1 B, 0..127, default 64)', '（int8_t，1 B，范围 0..127，默认 64）') }}</span>
        <span><i class="dot pad"></i><code>pad</code> {{ t('(2 B struct alignment padding)', '（2 B 结构体对齐填充）') }}</span>
      </div>
    </div>

    <!-- Checked Constructor Inputs -> Encoder Export Checks -->
    <div class="nl-flow">
      <div class="nl-card in">
        <div class="nl-card-h">{{ t('1. Checked Constructor Inputs', '1. 构造参数入口检查') }}</div>
        <ul>
          <li><code>Tick</code>: <code>int64_t</code> {{ t('(checked range → int32_t)', '（校验范围后缩窄到 int32_t）') }}</li>
          <li><code>Quarter</code> / <code>Second</code>: <code>double</code> {{ t('(rejects NaN / Inf)', '（拒绝 NaN / 无穷大）') }}</li>
          <li><code>pitch</code> / <code>velocity</code>: <code>int64_t</code> {{ t('(0..127, no silent wrap)', '（0..127，不静默回绕）') }}</li>
        </ul>
      </div>

      <div class="nl-mid-arrow" aria-hidden="true">
        <svg viewBox="0 0 44 24" width="44" height="24">
          <line x1="2" y1="12" x2="34" y2="12" stroke="currentColor" stroke-width="2.2" />
          <path d="M30,5 L42,12 L30,19 z" fill="currentColor" />
        </svg>
      </div>

      <div class="nl-card out">
        <div class="nl-card-h">{{ t('2. Encoder Export Checks', '2. 编码器导出校验') }}</div>
        <ul>
          <li><code>to_midi()</code>{{ t(': validates ticks per quarter (tpq), non-negative time & byte ranges', '：校验每四分音符 tick 数（tpq）、非负时间与字节范围') }}</li>
          <li><code>render()</code> / <code>to_wav()</code>{{ t(': validates channels, sample rate & finite samples', '：校验声道数、采样率与有限采样值') }}</li>
          <li>Python <code>pickle</code>{{ t(': private same-version SYMZ v2 (zpp_bits in bindings/python/)', '：bindings/python/ 私有同版本 SYMZ v2（zpp_bits）') }}</li>
        </ul>
      </div>
    </div>
  </div>
</template>

<style scoped>
.nl-wrap {
  border: 1px solid var(--vp-c-divider);
  border-radius: 12px;
  padding: 16px;
  margin: 14px 0 22px;
  background: var(--vp-c-bg-soft);
  display: flex;
  flex-direction: column;
  gap: 14px;
  font-size: 14.5px;
}
.nl-wrap :deep(code),
.nl-wrap code {
  font-size: 14.2px !important;
}

.nl-mem {
  background: var(--vp-c-bg);
  border: 1px solid var(--rev-new-border);
  border-radius: 10px;
  padding: 14px 16px;
}
.nl-mem-head {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 10px;
  margin-bottom: 12px;
}
.nl-badge {
  font-family: var(--vp-font-family-mono);
  font-size: 14.5px;
  font-weight: 800;
  padding: 2px 10px;
  border-radius: 6px;
}
.nl-badge.ok {
  background: var(--rev-new-bg);
  color: var(--rev-new-text);
  border: 1px solid var(--rev-new-border);
}
.nl-sub {
  font-size: 14.5px;
  color: var(--vp-c-text-2);
  font-weight: 600;
}

.nl-ruler,
.nl-offsets {
  display: grid;
  grid-template-columns: 4fr 4fr minmax(72px, 1fr) minmax(88px, 1fr) 2fr;
  gap: 5px;
}
.seg {
  border-radius: 8px;
  padding: 10px 6px;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 2px;
  min-height: 64px;
  text-align: center;
}
.seg strong {
  font-family: var(--vp-font-family-mono);
  font-size: 15px;
  font-weight: 800;
  line-height: 1.25;
}
.seg span {
  font-family: var(--vp-font-family-mono);
  font-size: 14.2px;
  color: var(--vp-c-text-2);
  line-height: 1.25;
}
.seg-b   { background: var(--rev-blue-bg); border: 1.5px solid var(--rev-blue-border); }
.seg-b strong { color: var(--rev-blue-text); }
.seg-g   { background: var(--rev-new-bg); border: 1.5px solid var(--rev-new-border); }
.seg-g strong { color: var(--rev-new-text); }
.seg-p   { background: var(--rev-purple-bg); border: 1.5px solid var(--rev-purple-border); }
.seg-p strong { color: var(--rev-purple-text); }
.seg-a   { background: var(--rev-warn-bg); border: 1.5px solid var(--rev-warn-border); }
.seg-a strong { color: var(--rev-warn-text); }
.seg-pad { background: var(--vp-c-bg-soft); border: 1.5px dashed var(--vp-c-divider); }
.seg-pad strong { color: var(--vp-c-text-2); }

.nl-offsets {
  margin-top: 6px;
  font-family: var(--vp-font-family-mono);
  font-size: 14.2px;
  color: var(--vp-c-text-2);
}
.pad-off {
  display: flex;
  justify-content: space-between;
}

.nl-legend {
  margin-top: 10px;
  padding-top: 10px;
  border-top: 1px dashed var(--vp-c-divider);
  display: flex;
  flex-wrap: wrap;
  gap: 8px 20px;
  font-size: 14.2px;
  color: var(--vp-c-text-1);
}
.nl-legend span { display: inline-flex; align-items: center; gap: 6px; }
.dot { width: 10px; height: 10px; border-radius: 3px; display: inline-block; flex-shrink: 0; }
.dot.p   { background: var(--rev-purple-text); }
.dot.a   { background: var(--rev-warn-text); }
.dot.pad { background: var(--vp-c-text-3); }

.nl-flow {
  display: grid;
  grid-template-columns: minmax(0, 1fr) 44px minmax(0, 1fr);
  gap: 10px;
  align-items: center;
}
.nl-mid-arrow {
  display: flex;
  justify-content: center;
  color: var(--vp-c-text-2);
}
.nl-card {
  background: var(--vp-c-bg);
  border-radius: 10px;
  padding: 13px 16px;
  height: 100%;
}
.nl-card.in  { border: 1.5px solid var(--rev-blue-border); }
.nl-card.out { border: 1.5px solid var(--rev-warn-border); }
.nl-card-h {
  font-size: 15px;
  font-weight: 800;
  margin-bottom: 8px;
}
.nl-card.in .nl-card-h  { color: var(--rev-blue-text); }
.nl-card.out .nl-card-h { color: var(--rev-warn-text); }
.nl-card ul {
  margin: 0 !important;
  padding-left: 18px !important;
  font-size: 14.2px;
  line-height: 1.65;
  color: var(--vp-c-text-1);
}
.nl-card li { margin: 2px 0; }

@media (max-width: 780px) {
  .nl-flow { grid-template-columns: 1fr; }
  .nl-mid-arrow { transform: rotate(90deg); }
}
</style>
