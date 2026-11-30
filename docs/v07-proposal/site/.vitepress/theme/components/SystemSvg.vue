<script setup lang="ts">
import { ref } from 'vue'
import { useLang } from '../useLang'

const { t, go } = useLang()
const mode = ref<'07' | '06'>('07')
</script>

<template>
  <div class="sys-wrap">
    <div class="sys-head">
      <span class="sys-title">{{ t('System Architecture (click any box to inspect)', '系统分层与依赖关系（点击任意模块进入细节）') }}</span>
      <div class="sys-tabs">
        <button :class="{ active: mode === '07' }" @click="mode = '07'">{{ t('0.7 Target', '0.7 目标架构') }}</button>
        <button :class="{ active: mode === '06' }" @click="mode = '06'">{{ t('0.6 Current', '0.6 现状对比') }}</button>
      </div>
    </div>

    <!-- 0.7 target architecture SVG (880-unit viewBox) -->
    <div v-if="mode === '07'" class="svg-stage">
      <svg viewBox="0 0 880 456" class="arch-svg" aria-label="symusic 0.7 target architecture">
        <defs>
          <marker id="ag" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#10b981" />
          </marker>
          <marker id="ap" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#8b5cf6" />
          </marker>
          <marker id="ab" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#3b82f6" />
          </marker>
          <marker id="aa" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#f59e0b" />
          </marker>
        </defs>

        <!-- Visual Legend (solid = 0.7, dashed = 0.8+) -->
        <g transform="translate(16, 12)">
          <rect x="0" y="2" width="22" height="15" rx="3" class="lg-solid" />
          <text x="30" y="15" class="t-lg">{{ t('0.7 Scope', '0.7 交付范围') }}</text>
          <rect x="172" y="2" width="22" height="15" rx="3" class="lg-dash" />
          <text x="202" y="15" class="t-lg">{{ t('0.8+ Planned', '0.8+ 规划') }}</text>
        </g>

        <!-- Row 1: Host Bindings + Python-only pyvec + CLI -->
        <g class="click-g" @click="go('/bindings.html')">
          <rect x="16" y="46" width="204" height="72" rx="10" class="box-blue" />
          <text x="118" y="76" text-anchor="middle" class="t-node">Python (0.7)</text>
          <text x="118" y="102" text-anchor="middle" class="t-sub">nanobind · pickle</text>
        </g>

        <line x1="220" y1="82" x2="252" y2="82" stroke="#8b5cf6" stroke-width="2.2" marker-end="url(#ap)" />
        <g class="click-g" @click="go('/pyvec.html')">
          <rect x="256" y="46" width="168" height="72" rx="10" class="box-purple" />
          <text x="340" y="76" text-anchor="middle" class="t-node">pyvec v0.2</text>
          <text x="340" y="102" text-anchor="middle" class="t-sub">{{ t('Python only', '仅 Python 使用') }}</text>
        </g>

        <g class="click-g" @click="go('/bindings.html')">
          <rect x="448" y="46" width="234" height="72" rx="10" class="box-future" />
          <text x="565" y="76" text-anchor="middle" class="t-node">TypeScript + Wasm</text>
          <text x="565" y="102" text-anchor="middle" class="t-sub">{{ t('Node.js · Bun · Browser', 'Node.js · Bun · 浏览器') }}</text>
        </g>

        <line x1="716" y1="82" x2="686" y2="82" stroke="#f59e0b" stroke-width="2" stroke-dasharray="5 3" marker-end="url(#aa)" />
        <g class="click-g" @click="go('/cli.html')">
          <rect x="720" y="46" width="144" height="72" rx="10" class="box-amber-dash" />
          <text x="792" y="76" text-anchor="middle" class="t-node">CLI (0.7 / 0.8+)</text>
          <text x="792" y="102" text-anchor="middle" class="t-sub">{{ t('skill · full 0.8+', 'skill · 完整 0.8+') }}</text>
        </g>

        <!-- Arrows down to Public C++ Header Boundary -->
        <line x1="118" y1="118" x2="118" y2="178" stroke="#3b82f6" stroke-width="2" marker-end="url(#ab)" />
        <line x1="565" y1="118" x2="565" y2="178" stroke="#3b82f6" stroke-width="1.8" stroke-dasharray="5 3" marker-end="url(#ab)" />

        <!-- Public Header Boundary Line -->
        <line x1="16" y1="152" x2="864" y2="152" stroke="#10b981" stroke-width="1.8" stroke-dasharray="6 4" />
        <rect x="220" y="135" width="440" height="32" rx="16" class="pill-ok" />
        <text x="440" y="157" text-anchor="middle" class="t-ok">include/symusic/  (C++20 stdlib only)</text>

        <!-- Row 2: C++20 Core + C++ / C99 / Go side consumer -->
        <g class="click-g" @click="go('/cpp.html')">
          <rect x="16" y="186" width="612" height="114" rx="12" class="box-good" />
          <text x="36" y="218" class="t-ok-b">symusic::symusic  (100% MIT C++20 Core · std::vector)</text>
          <rect x="34" y="236" width="182" height="48" rx="8" class="box-inner" />
          <text x="125" y="266" text-anchor="middle" class="t-node">Score&lt;T&gt; · Track</text>
          <rect x="230" y="236" width="184" height="48" rx="8" class="box-inner" />
          <text x="322" y="266" text-anchor="middle" class="t-node">Events (12 B)</text>
          <rect x="428" y="236" width="182" height="48" rx="8" class="box-inner" />
          <text x="519" y="266" text-anchor="middle" class="t-node">WAV · c_score_abi</text>
        </g>

        <line x1="660" y1="212" x2="632" y2="212" stroke="#10b981" stroke-width="2" marker-end="url(#ag)" />
        <g class="click-g" @click="go('/cpp.html')">
          <rect x="664" y="186" width="200" height="52" rx="9" class="box-good-soft" />
          <text x="764" y="209" text-anchor="middle" class="t-node">C++20 (0.7)</text>
          <text x="764" y="230" text-anchor="middle" class="t-sub">find_package</text>
        </g>

        <line x1="660" y1="274" x2="632" y2="274" stroke="#10b981" stroke-width="1.8" stroke-dasharray="5 3" marker-end="url(#ag)" />
        <g class="click-g" @click="go('/bindings.html')">
          <rect x="664" y="248" width="200" height="52" rx="9" class="box-future" />
          <text x="764" y="271" text-anchor="middle" class="t-node">C99 / Go (0.8+)</text>
          <text x="764" y="292" text-anchor="middle" class="t-sub">cgo · SymusicCScore</text>
        </g>

        <!-- Arrows down from symusic::symusic to Isolated Backends -->
        <line x1="152" y1="300" x2="152" y2="358" stroke="#10b981" stroke-width="2" marker-end="url(#ag)" />
        <text x="164" y="336" class="t-mono">PRIVATE</text>

        <line x1="440" y1="300" x2="440" y2="358" stroke="#10b981" stroke-width="2" stroke-dasharray="5 3" marker-end="url(#ag)" />
        <text x="452" y="336" class="t-mono">c_score_abi</text>

        <!-- Orthogonal routed external arrow anchored directly to symusic::symusic bottom edge -->
        <path d="M578,300 L578,328 L728,328 L728,358" fill="none" stroke="#f59e0b" stroke-width="2" stroke-dasharray="5 3" marker-end="url(#aa)" />
        <text x="653" y="320" text-anchor="middle" class="t-mono-a">packages/*</text>

        <!-- Row 3: Private & Companion Packages -->
        <g class="click-g" @click="go('/minimidi.html')">
          <rect x="16" y="364" width="272" height="74" rx="10" class="box-good-soft" />
          <text x="152" y="395" text-anchor="middle" class="t-node">minimidi + fmt</text>
          <text x="152" y="422" text-anchor="middle" class="t-sub">{{ t('Single-header MIDI · in src/', '单头 MIDI + fmt · src/ 私有') }}</text>
        </g>

        <g class="click-g" @click="go('/headers.html#layout-symusic')">
          <rect x="304" y="364" width="272" height="74" rx="10" class="box-soft" />
          <text x="440" y="395" text-anchor="middle" class="t-node">symusic-fluidsynth</text>
          <text x="440" y="422" text-anchor="middle" class="t-sub">{{ t('LGPL · packages/* (c_score_abi)', 'LGPL · 独立分包（c_score_abi）') }}</text>
        </g>

        <g class="click-g" @click="go('/headers.html#layout-symusic')">
          <rect x="592" y="364" width="272" height="74" rx="10" class="box-soft" />
          <text x="728" y="395" text-anchor="middle" class="t-node">symusic-abc · SoundFonts</text>
          <text x="728" y="422" text-anchor="middle" class="t-sub">{{ t('GPL pkg · JSON manifest', 'GPL 独立分包 · JSON 清单') }}</text>
        </g>
      </svg>
    </div>

    <!-- Full-width 0.6 Current Architecture SVG -->
    <div v-else class="svg-stage">
      <svg viewBox="0 0 880 456" class="arch-svg" aria-label="symusic 0.6 current architecture">
        <defs>
          <marker id="ar" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#ef4444" />
          </marker>
          <marker id="am" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
            <path d="M0,1 L9,5 L0,9 z" fill="#94a3b8" />
          </marker>
        </defs>

        <text x="16" y="28" class="t-cap-r">{{ t('0.6 Current Coupled Architecture', '0.6 现行耦合结构') }}</text>

        <rect x="16" y="46" width="848" height="74" rx="10" class="box-soft" />
        <text x="36" y="76" class="t-node">Python  (symusic.factory · symusic.core)</text>
        <text x="36" y="104" class="t-sub">{{ t('24+ concrete list classes (NoteTickList, ...) · string ttype · inplace=True/False flags', '24+ 具体列表类（NoteTickList 等）· 字符串 ttype · inplace=True/False 混用') }}</text>

        <line x1="440" y1="120" x2="440" y2="174" stroke="#ef4444" stroke-width="2.2" stroke-dasharray="5 4" marker-end="url(#ar)" />
        <text x="456" y="153" class="t-err">{{ t('Python container leaks into C++ headers: shared<pyvec>', 'Python 容器侵入公开 C++ 头：shared<pyvec>') }}</text>

        <rect x="16" y="182" width="848" height="128" rx="12" class="box-danger" />
        <text x="36" y="212" class="t-err-b">include/symusic/  ({{ t('exposes third-party headers to C++ consumers', '公开头文件暴露所有第三方库依赖') }})</text>
        <rect x="36" y="228" width="390" height="44" rx="8" class="box-inner" />
        <text x="231" y="256" text-anchor="middle" class="t-node">Score&lt;T&gt; + ScoreNative&lt;T&gt; ({{ t('duplicate', '双套类') }})</text>
        <rect x="448" y="228" width="396" height="44" rx="8" class="box-inner" />
        <text x="646" y="256" text-anchor="middle" class="t-node">8 × *Arr + MetaMacro.h ({{ t('macro columns', '宏展开列') }})</text>
        <text x="36" y="296" class="t-mono-err">PUBLIC leaks: pyvec · &lt;fmt/...&gt; (ODR clash) · minimidi · zpp_bits · prestosynth</text>

        <line x1="152" y1="310" x2="152" y2="358" stroke="#94a3b8" stroke-width="2" marker-end="url(#am)" />
        <line x1="440" y1="310" x2="440" y2="358" stroke="#94a3b8" stroke-width="2" marker-end="url(#am)" />
        <line x1="728" y1="310" x2="728" y2="358" stroke="#94a3b8" stroke-width="2" marker-end="url(#am)" />

        <rect x="16" y="364" width="272" height="74" rx="10" class="box-soft" />
        <text x="152" y="395" text-anchor="middle" class="t-node">pyvec</text>
        <text x="152" y="422" text-anchor="middle" class="t-sub">{{ t('ref cycles · 2.4 MB slice lock', '强引用环 · 2.4 MB 切片滞留') }}</text>

        <rect x="304" y="364" width="272" height="74" rx="10" class="box-soft" />
        <text x="440" y="395" text-anchor="middle" class="t-node">prestosynth</text>
        <text x="440" y="422" text-anchor="middle" class="t-sub">{{ t('notes only · (channels, frames)', '仅播音符 · (channels, frames)') }}</text>

        <rect x="592" y="364" width="272" height="74" rx="10" class="box-soft" />
        <text x="728" y="395" text-anchor="middle" class="t-node">zpp_bits / abc2midi</text>
        <text x="728" y="422" text-anchor="middle" class="t-sub">{{ t('pickle in Core · Python-only ABC', 'pickle 绑定于 Core · 仅 Python ABC') }}</text>
      </svg>
    </div>
  </div>
</template>

<style scoped>
.sys-wrap { border: 1px solid var(--vp-c-divider); border-radius: 12px; overflow: hidden; margin: 12px 0 22px; background: var(--vp-c-bg-soft); }
.sys-head {
  display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 8px;
  padding: 11px 16px; border-bottom: 1px solid var(--vp-c-divider); background: var(--vp-c-bg-alt);
}
.sys-title { font-size: 14.5px; font-weight: 750; }
.sys-tabs { display: inline-flex; border: 1px solid var(--vp-c-divider); border-radius: 7px; overflow: hidden; }
.sys-tabs button {
  padding: 5px 13px; font-size: 14.2px; font-weight: 650; background: var(--vp-c-bg);
  color: var(--vp-c-text-2); border-right: 1px solid var(--vp-c-divider); cursor: pointer;
}
.sys-tabs button:last-child { border-right: none; }
.sys-tabs button.active { background: var(--vp-c-brand-1); color: #fff; }

.svg-stage { padding: 14px 16px; background: var(--vp-c-bg); overflow-x: auto; }
.arch-svg { width: 100%; max-width: 820px; margin: 0 auto; height: auto; display: block; }
/* Below 640px the 880-unit viewBox would shrink labels under 10px; keep 720px and let the wrapper scroll. */
@media (max-width: 640px) { .arch-svg { min-width: 720px; } }

.lg-solid { fill: var(--rev-new-bg); stroke: var(--rev-new-border); stroke-width: 1.5; }
.lg-dash  { fill: var(--vp-c-bg-soft); stroke: var(--vp-c-text-3); stroke-width: 1.4; stroke-dasharray: 5 3; }
.t-lg     { font-size: 12.5px; font-weight: 650; fill: var(--vp-c-text-1); }

.box-soft { fill: var(--vp-c-bg-soft); stroke: var(--vp-c-divider); stroke-width: 1.4; }
.box-inner { fill: var(--vp-c-bg); stroke: var(--vp-c-divider); stroke-width: 1.2; }
.box-danger { fill: var(--rev-old-bg); stroke: var(--rev-old-border); stroke-width: 1.6; }
.box-good { fill: var(--rev-new-bg); stroke: var(--rev-new-border); stroke-width: 1.7; }
.box-good-soft { fill: var(--vp-c-bg-soft); stroke: var(--rev-new-border); stroke-width: 1.6; }
.box-blue { fill: var(--vp-c-bg-soft); stroke: var(--rev-blue-border); stroke-width: 1.7; }
.box-purple { fill: var(--rev-purple-bg); stroke: var(--rev-purple-border); stroke-width: 1.7; }
.box-future { fill: var(--vp-c-bg-soft); stroke: var(--vp-c-text-3); stroke-width: 1.4; stroke-dasharray: 5 3; }
.box-amber-dash { fill: var(--rev-warn-bg); stroke: var(--rev-warn-border); stroke-width: 1.5; stroke-dasharray: 5 3; }
.pill-ok { fill: var(--vp-c-bg); stroke: var(--rev-new-border); stroke-width: 1.4; }

.t-cap-r { font-size: 14px; font-weight: 800; fill: var(--rev-old-text); }
.t-node { font-size: 13.5px; font-weight: 750; fill: var(--vp-c-text-1); }
.t-sub { font-size: 12.5px; fill: var(--vp-c-text-2); }
.t-ok { font-size: 13px; font-weight: 750; font-family: monospace; fill: var(--rev-new-text); }
.t-ok-b { font-size: 14px; font-weight: 800; fill: var(--rev-new-text); }
.t-err { font-size: 12.5px; font-weight: 700; fill: var(--rev-old-text); }
.t-err-b { font-size: 14px; font-weight: 800; fill: var(--rev-old-text); }
.t-mono { font-size: 12.5px; font-weight: 700; font-family: monospace; fill: var(--vp-c-text-2); }
.t-mono-a { font-size: 12.5px; font-weight: 700; font-family: monospace; fill: var(--rev-warn-text); }
.t-mono-err { font-size: 12.5px; font-weight: 650; font-family: monospace; fill: var(--rev-old-text); }

.click-g { cursor: pointer; transition: opacity 0.12s ease; }
.click-g:hover { opacity: 0.8; }
</style>
