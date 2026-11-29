<script setup lang="ts">
defineProps<{
  track?: string
  version?: string
  versionTone?: 'green' | 'blue' | 'purple' | 'amber'
  title: string
  summary?: string
}>()
</script>

<template>
  <header class="tb-root">
    <div v-if="track || version" class="tb-meta">
      <span v-if="track" class="tb-track">{{ track }}</span>
      <span v-if="version" class="rev-tag" :class="versionTone || 'green'">{{ version }}</span>
    </div>
    <h1 class="tb-title">{{ title }}</h1>
    <p v-if="summary" class="tb-summary">{{ summary }}</p>
  </header>
</template>

<style scoped>
.tb-root {
  padding-bottom: 18px;
  margin-bottom: 24px;
  border-bottom: 1px solid var(--vp-c-divider);
}
.tb-meta {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
  margin-bottom: 8px;
}
.tb-track {
  font-size: 11.5px;
  font-weight: 700;
  letter-spacing: 0.04em;
  color: var(--vp-c-text-2);
}
.tb-title {
  margin: 0 !important;
  font-size: 26px !important;
  font-weight: 800 !important;
  line-height: 1.25 !important;
  letter-spacing: -0.02em;
}
.tb-summary {
  margin: 8px 0 0 !important;
  font-size: 14.5px !important;
  color: var(--vp-c-text-2);
  line-height: 1.6;
  max-width: 820px;
}
</style>
