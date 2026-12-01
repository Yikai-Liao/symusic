<script setup lang="ts">
import { useLang } from '../useLang'

const { t } = useLang()
</script>

<template>
  <div class="rc-wrap">
    <!-- Top: Assignment Pointer Diagram (880-unit viewBox) -->
    <div class="rc-svg-box">
      <svg viewBox="0 0 880 210" class="rc-svg" aria-label="Python assignment semantics">
        <defs>
          <marker id="rc-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#3b82f6" />
          </marker>
          <marker id="rc-p" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#8b5cf6" />
          </marker>
          <marker id="rc-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#10b981" />
          </marker>
        </defs>

        <!-- Left: plain list rebinds -->
        <rect x="10" y="10" width="424" height="190" rx="11" class="pane" />
        <text x="26" y="40" class="t-code">track.notes = [n1, n2]</text>
        <text x="26" y="66" class="t-s">{{ t('Creates a new EventList; old alias detaches', '新建 EventList 并重绑定，旧别名脱钩') }}</text>

        <rect x="26" y="88" width="118" height="40" rx="7" class="n-neu" />
        <text x="85" y="114" text-anchor="middle" class="t-m">old_alias</text>
        <line x1="144" y1="108" x2="180" y2="108" stroke="#94a3b8" stroke-width="1.8" stroke-dasharray="4 3" />
        <rect x="186" y="88" width="110" height="40" rx="7" class="n-dim" />
        <text x="241" y="114" text-anchor="middle" class="t-s">Old List</text>

        <rect x="26" y="142" width="118" height="40" rx="7" class="n-blue" />
        <text x="85" y="168" text-anchor="middle" class="t-mb">track.notes</text>
        <line x1="144" y1="162" x2="180" y2="162" stroke="#3b82f6" stroke-width="2" marker-end="url(#rc-b)" />
        <rect x="186" y="142" width="110" height="40" rx="7" class="n-blue" />
        <text x="241" y="168" text-anchor="middle" class="t-mb">New List</text>
        <line x1="296" y1="162" x2="326" y2="162" stroke="#10b981" stroke-width="2" marker-end="url(#rc-g)" />
        <rect x="332" y="142" width="88" height="40" rx="7" class="n-green" />
        <text x="376" y="168" text-anchor="middle" class="t-mg">n1, n2</text>

        <!-- Right: existing EventList shares -->
        <rect x="446" y="10" width="424" height="190" rx="11" class="pane" />
        <text x="462" y="40" class="t-code">track.notes = other.notes</text>
        <text x="462" y="66" class="t-s">{{ t('Zero-copy shared container handle', '零拷贝共享同一个底层容器') }}</text>

        <rect x="462" y="90" width="128" height="40" rx="7" class="n-purple" />
        <text x="526" y="116" text-anchor="middle" class="t-mp">track.notes</text>
        <rect x="462" y="142" width="128" height="40" rx="7" class="n-purple" />
        <text x="526" y="168" text-anchor="middle" class="t-mp">other.notes</text>

        <line x1="590" y1="110" x2="646" y2="132" stroke="#8b5cf6" stroke-width="2" marker-end="url(#rc-p)" />
        <line x1="590" y1="162" x2="646" y2="140" stroke="#8b5cf6" stroke-width="2" marker-end="url(#rc-p)" />
        <rect x="652" y="108" width="202" height="58" rx="9" class="n-purple" />
        <text x="753" y="143" text-anchor="middle" class="t-mp">Shared pyvec</text>
      </svg>
    </div>

    <!-- Bottom: Copy & Pickle Arrow Flow (crisp HTML >= 14.5px, never shrinks!) -->
    <div class="rc-rows">
      <div class="rc-row">
        <code class="rc-pill blue">notes.copy() · notes[:] · copy.copy(notes)</code>
        <span class="rc-arr" aria-hidden="true">→</span>
        <span class="rc-desc">{{ t('Shallow list copy — new EventList sharing the same Note handles', '列表浅拷贝 — 新建 EventList，内部共享同一批 Note 句柄') }}</span>
      </div>
      <div class="rc-row">
        <code class="rc-pill blue">copy.copy(score) · copy.copy(track)</code>
        <span class="rc-arr" aria-hidden="true">→</span>
        <span class="rc-desc">{{ t('Shallow outer copy — new Score / Track sharing its lists and tracks', '外层浅拷贝 — 新建 Score / Track 外壳，共享内部列表与轨道') }}</span>
      </div>
      <div class="rc-row">
        <code class="rc-pill green">score.copy() · track.copy() · note.copy()</code>
        <span class="rc-arr" aria-hidden="true">→</span>
        <span class="rc-desc">{{ t('Deep copy (== deepcopy) — builds fresh storage; removes deep= flag', '深拷贝（等价 deepcopy）— 重建存储，移除 deep= 参数') }}</span>
      </div>
      <div class="rc-row">
        <code class="rc-pill purple">copy.deepcopy([score, score.tracks[0]])</code>
        <span class="rc-arr" aria-hidden="true">→</span>
        <span class="rc-desc">{{ t('Honors caller memo — preserves [n, n] and parent-child aliasing', '透传 memo — 保留 [n, n] 与父子对象共享关系') }}</span>
      </div>
      <div class="rc-row">
        <code class="rc-pill amber">pickle.dumps(x)  (SYMZ v2)</code>
        <span class="rc-arr" aria-hidden="true">→</span>
        <span class="rc-desc">{{ t('Same-version binary snapshot SYMZ v2 (private zpp_bits in bindings/python/ with full validation; rejects version mismatch)', '同版本二进制快照 SYMZ v2（bindings/python/ 私有 zpp_bits，完整校验字段并拒绝版本不匹配）') }}</span>
      </div>
    </div>
  </div>
</template>

<style scoped>
.rc-wrap { display: flex; flex-direction: column; gap: 12px; margin: 12px 0 20px; }
.rc-svg-box {
  border: 1px solid var(--vp-c-divider);
  border-radius: 11px;
  background: var(--vp-c-bg-soft);
  padding: 10px 12px;
  overflow-x: auto;
}
.rc-svg { width: 100%; max-width: 820px; margin: 0 auto; height: auto; display: block; }
/* Below 640px the 880-unit viewBox would shrink labels under 10px; keep 720px and let the wrapper scroll. */
@media (max-width: 640px) { .rc-svg { min-width: 720px; } }
.pane { fill: var(--vp-c-bg); stroke: var(--vp-c-divider); stroke-width: 1.3; }
.n-neu { fill: var(--vp-c-bg-soft); stroke: var(--vp-c-divider); stroke-width: 1.2; }
.n-dim { fill: var(--vp-c-bg-soft); stroke: var(--vp-c-divider); stroke-width: 1.1; stroke-dasharray: 4 3; opacity: 0.78; }
.n-blue { fill: var(--rev-blue-bg); stroke: var(--rev-blue-border); stroke-width: 1.3; }
.n-green { fill: var(--rev-new-bg); stroke: var(--rev-new-border); stroke-width: 1.3; }
.n-purple { fill: var(--rev-purple-bg); stroke: var(--rev-purple-border); stroke-width: 1.3; }
.t-code { font-size: 14px; font-weight: 750; font-family: monospace; fill: var(--vp-c-text-1); }
.t-s { font-size: 12.5px; fill: var(--vp-c-text-2); }
.t-m { font-size: 13px; fill: var(--vp-c-text-1); }
.t-mb { font-size: 13px; font-weight: 700; font-family: monospace; fill: var(--rev-blue-text); }
.t-mg { font-size: 13px; font-weight: 700; font-family: monospace; fill: var(--rev-new-text); }
.t-mp { font-size: 13px; font-weight: 700; font-family: monospace; fill: var(--rev-purple-text); }

.rc-rows {
  border: 1px solid var(--vp-c-divider);
  border-radius: 11px;
  background: var(--vp-c-bg);
  padding: 12px 14px;
  display: flex;
  flex-direction: column;
  gap: 10px;
}
.rc-row {
  display: grid;
  grid-template-columns: 350px 22px minmax(0, 1fr);
  align-items: center;
  gap: 10px;
}
.rc-pill {
  font-size: 14.2px !important;
  font-weight: 700;
  padding: 7px 11px !important;
  border-radius: 7px !important;
  text-align: center;
  display: block;
}
.rc-pill.blue   { background: var(--rev-blue-bg) !important; color: var(--rev-blue-text) !important; border: 1px solid var(--rev-blue-border); }
.rc-pill.green  { background: var(--rev-new-bg) !important; color: var(--rev-new-text) !important; border: 1px solid var(--rev-new-border); }
.rc-pill.purple { background: var(--rev-purple-bg) !important; color: var(--rev-purple-text) !important; border: 1px solid var(--rev-purple-border); }
.rc-pill.amber  { background: var(--rev-warn-bg) !important; color: var(--rev-warn-text) !important; border: 1px solid var(--rev-warn-border); }
.rc-arr { font-size: 16px; font-weight: 800; color: var(--vp-c-text-2); text-align: center; }
.rc-desc { font-size: 14.5px; color: var(--vp-c-text-1); line-height: 1.5; }

@media (max-width: 820px) {
  .rc-row { grid-template-columns: 1fr; gap: 4px; }
  .rc-arr { display: none; }
}
</style>
