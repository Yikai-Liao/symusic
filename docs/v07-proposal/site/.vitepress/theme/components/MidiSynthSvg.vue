<script setup lang="ts">
import { useLang } from '../useLang'

const { t } = useLang()
</script>

<template>
  <div class="ms-wrap">
    <!-- 1. Same-tick order (HTML + inline SVG arrows, all text >= 14.2px) -->
    <div class="ms-card">
      <div class="ms-title">{{ t('Same-Tick Event Order (identical in to_midi() and render(); CC = Control Change)', '同一 Tick 消息发射顺序（to_midi() 与 render() 一致；CC = Control Change 控制器）') }}</div>
      <div class="ms-chain">
        <div class="ms-node neu">
          <strong>1. CC0 / CC32</strong>
          <span>Bank Select</span>
        </div>
        <span class="ms-arrow" aria-hidden="true">→</span>
        <div class="ms-node blue">
          <strong>2. Program Change</strong>
          <span>{{ t('tick=0 & after Bank', 'tick=0 及换 Bank 后') }}</span>
        </div>
        <span class="ms-arrow" aria-hidden="true">→</span>
        <div class="ms-node neu">
          <strong>3. CC / PitchBend</strong>
          <span>{{ t('list order', '保留写入顺序') }}</span>
        </div>
        <span class="ms-arrow" aria-hidden="true">→</span>
        <div class="ms-node neu">
          <strong>4. NoteOff</strong>
          <span>{{ t('close old note', '先关旧音') }}</span>
        </div>
        <span class="ms-arrow" aria-hidden="true">→</span>
        <div class="ms-node green">
          <strong>5. NoteOn</strong>
          <span>{{ t('skip silent', '跳过静默音') }}</span>
        </div>
      </div>
    </div>

    <!-- 2. SoundFont Preset Fallback Decision Flow (all text >= 14.2px) -->
    <div class="ms-card">
      <div class="ms-lane">
        <div class="ms-title">{{ t('Melodic Track (Roland GS default: bank = CC0; CC32 forwarded only)', '旋律轨（Roland GS 默认：bank = CC0，CC32 仅透传不移位）') }}</div>
        <div class="ms-chain">
          <div class="ms-step green">(bank, program)</div>
          <div class="ms-edge"><span>{{ t('miss', '缺') }}</span><b>→</b></div>
          <div class="ms-step blue">(0, program)</div>
          <div class="ms-edge"><span>{{ t('miss', '缺') }}</span><b>→</b></div>
          <div class="ms-step blue">(0, 0) General MIDI</div>
          <div class="ms-edge err"><span>{{ t('miss', '仍缺') }}</span><b>→</b></div>
          <div class="ms-step red">ValueError</div>
        </div>
      </div>

      <div class="ms-lane drum">
        <div class="ms-title">{{ t('Drum Track (is_drum == true: locked to percussion Bank 128, ignores CC0 / CC32)', '鼓轨（is_drum == true：锁定打击乐 Bank 128，忽略 CC0 / CC32）') }}</div>
        <div class="ms-chain">
          <div class="ms-step green">(128, program)</div>
          <div class="ms-edge"><span>{{ t('miss', '缺') }}</span><b>→</b></div>
          <div class="ms-step blue">(128, 0) Standard Kit</div>
          <div class="ms-edge warn"><span>{{ t('miss', '仍缺') }}</span><b>→</b></div>
          <div class="ms-step amber">{{ t('Stay silent (never play piano)', '保持静音（不回退为钢琴音色）') }}</div>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.ms-wrap { display: flex; flex-direction: column; gap: 14px; margin: 12px 0 22px; }
.ms-card {
  border: 1px solid var(--vp-c-divider);
  border-radius: 12px;
  padding: 15px 16px;
  background: var(--vp-c-bg-soft);
  display: flex;
  flex-direction: column;
  gap: 14px;
}
.ms-lane {
  background: var(--vp-c-bg);
  border: 1px solid var(--vp-c-divider);
  border-radius: 10px;
  padding: 13px 15px;
}
.ms-title {
  font-size: 14.8px;
  font-weight: 800;
  color: var(--vp-c-text-1);
  margin-bottom: 10px;
}
.ms-chain {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 8px;
}
.ms-node {
  flex: 1 1 0;
  min-width: 132px;
  background: var(--vp-c-bg);
  border: 1.5px solid var(--vp-c-divider);
  border-radius: 8px;
  padding: 9px 10px;
  display: flex;
  flex-direction: column;
  align-items: center;
  text-align: center;
  gap: 2px;
}
.ms-node strong { font-size: 14.5px; font-weight: 750; color: var(--vp-c-text-1); }
.ms-node span   { font-size: 14.2px; color: var(--vp-c-text-2); }
.ms-node.blue  { background: var(--rev-blue-bg); border-color: var(--rev-blue-border); }
.ms-node.blue strong { color: var(--rev-blue-text); }
.ms-node.green { background: var(--rev-new-bg); border-color: var(--rev-new-border); }
.ms-node.green strong { color: var(--rev-new-text); }

.ms-arrow { font-size: 17px; font-weight: 800; color: var(--vp-c-text-2); }

.ms-step {
  font-family: var(--vp-font-family-mono);
  font-size: 14.5px;
  font-weight: 750;
  padding: 8px 13px;
  border-radius: 8px;
  border: 1.5px solid var(--vp-c-divider);
}
.ms-step.green { background: var(--rev-new-bg); color: var(--rev-new-text); border-color: var(--rev-new-border); }
.ms-step.blue  { background: var(--rev-blue-bg); color: var(--rev-blue-text); border-color: var(--rev-blue-border); }
.ms-step.red   { background: var(--rev-old-bg); color: var(--rev-old-text); border-color: var(--rev-old-border); }
.ms-step.amber { background: var(--rev-warn-bg); color: var(--rev-warn-text); border-color: var(--rev-warn-border); font-family: inherit; }

.ms-edge {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  font-size: 14.2px;
  font-weight: 650;
  color: var(--vp-c-text-2);
}
.ms-edge b { font-size: 16px; }
.ms-edge.err  { color: var(--rev-old-text); }
.ms-edge.warn { color: var(--rev-warn-text); }
</style>
