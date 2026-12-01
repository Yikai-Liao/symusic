<script setup lang="ts">
import { useLang } from '../useLang'

const { t } = useLang()
</script>

<template>
  <div class="mm-svg-wrap">
    <svg viewBox="0 0 880 330" class="mm-svg" aria-label="minimidi vs symusic responsibility boundary">
      <defs>
        <marker id="sm-arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
          <path d="M0,1 L9,5 L0,9 z" fill="#3b82f6" />
        </marker>
      </defs>

      <!-- minimidi box -->
      <rect x="14" y="16" width="380" height="296" rx="12" class="b-green" />
      <text x="34" y="48" class="t-ok">minimidi v0.10  (PRIVATE)</text>
      <text x="34" y="76" class="t-s">{{ t('Standard MIDI File stream · zero heap alloc', 'Standard MIDI File 流式解析 · 零堆分配') }}</text>
      <text x="34" y="114" class="t-li">• MidiFileReader → MidiTrackReader::for_each()</text>
      <text x="34" y="146" class="t-li">• {{ t('4B ChannelMessage + zero-copy Meta / SysEx', '4B ChannelMessage + 零拷贝 Meta / SysEx') }}</text>
      <text x="34" y="178" class="t-li">• {{ t('Raw >127 bytes kept · symmetric decode', '原样保留 >127 字节 · 读写对称解码') }}</text>
      <text x="34" y="210" class="t-li">• ChannelMessage::is_note_off()</text>
      <text x="34" y="242" class="t-li">• MidiFileWriter::write_track() (scoped)</text>
      <text x="34" y="274" class="t-li">• {{ t('24B Arena MidiFile / MidiTrack + raw replay', '24B Arena MidiFile / MidiTrack + 负载回放') }}</text>

      <!-- Vertical dashed boundary + Event bridge -->
      <line x1="444" y1="12" x2="444" y2="316" stroke="var(--vp-c-divider)" stroke-width="1.8" stroke-dasharray="6 4" />
      <line x1="394" y1="168" x2="486" y2="168" stroke="#3b82f6" stroke-width="2.2" marker-end="url(#sm-arr)" />
      <rect x="404" y="128" width="80" height="30" rx="7" class="b-pill" />
      <text x="444" y="149" text-anchor="middle" class="t-mono">Event</text>

      <!-- symusic ScoreBuilder box -->
      <rect x="494" y="16" width="372" height="296" rx="12" class="b-blue" />
      <text x="514" y="48" class="t-bl">symusic::ScoreBuilder</text>
      <text x="514" y="76" class="t-s">{{ t('Builds Score<Tick> inside src/', '在 src/ 内组装为 Score<Tick>') }}</text>
      <text x="514" y="114" class="t-li">• {{ t('overflow=Clamp clamps >127 to 127', 'overflow=Clamp 将 >127 截断到 127') }}</text>
      <text x="514" y="146" class="t-li">• {{ t('First-In First-Out (FIFO) Note pairing', '按 (channel, pitch) 先进先出 (FIFO) 配对') }}</text>
      <text x="514" y="178" class="t-li">• {{ t('Split tracks by (channel, program)', '按 (channel, program) 拆分 Track') }}</text>
      <text x="514" y="210" class="t-li">• {{ t('i32 tick check · reject SMPTE timecode', '检查 i32 溢出 · 拒绝 SMPTE 时间码') }}</text>
      <text x="514" y="242" class="t-li">• {{ t('Control Change 64 (CC64) & Bank order', 'Control Change 64 (CC64) 与 Bank 顺序') }}</text>
    </svg>
  </div>
</template>

<style scoped>
.mm-svg-wrap { border: 1px solid var(--vp-c-divider); border-radius: 12px; padding: 14px 16px; margin: 12px 0 20px; background: var(--vp-c-bg-soft); overflow-x: auto; }
.mm-svg { width: 100%; max-width: 820px; margin: 0 auto; height: auto; display: block; }
/* Below 640px the 880-unit viewBox would shrink labels under 10px; keep 720px and let the wrapper scroll. */
@media (max-width: 640px) { .mm-svg { min-width: 720px; } }
.b-green { fill: var(--rev-new-bg); stroke: var(--rev-new-border); stroke-width: 1.6; }
.b-blue { fill: var(--rev-blue-bg); stroke: var(--rev-blue-border); stroke-width: 1.6; }
.b-pill { fill: var(--vp-c-bg); stroke: var(--rev-blue-border); stroke-width: 1.4; }
.t-ok { font-size: 14.5px; font-weight: 800; fill: var(--rev-new-text); }
.t-bl { font-size: 14.5px; font-weight: 800; fill: var(--rev-blue-text); }
.t-s { font-size: 12.5px; fill: var(--vp-c-text-2); }
.t-li { font-size: 13px; fill: var(--vp-c-text-1); }
.t-dim { font-size: 12.5px; fill: var(--rev-warn-text); font-weight: 650; }
.t-mono { font-size: 13px; font-weight: 750; font-family: monospace; fill: var(--rev-blue-text); }
</style>
