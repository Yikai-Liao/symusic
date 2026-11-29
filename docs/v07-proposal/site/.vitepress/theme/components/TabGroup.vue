<script setup lang="ts">
import { ref } from 'vue'

const props = defineProps<{
  tabs: { id: string; label: string }[]
  initial?: string
}>()

const active = ref(props.initial || props.tabs[0]?.id || '')
</script>

<template>
  <div class="tg-root">
    <div class="tg-bar" role="tablist">
      <button
        v-for="tab in tabs"
        :key="tab.id"
        role="tab"
        :aria-selected="active === tab.id"
        class="tg-btn"
        :class="{ active: active === tab.id }"
        @click="active = tab.id"
      >
        {{ tab.label }}
      </button>
    </div>
    <div class="tg-body">
      <template v-for="tab in tabs" :key="tab.id">
        <div v-show="active === tab.id" class="tg-pane">
          <slot :name="tab.id" />
        </div>
      </template>
    </div>
  </div>
</template>

<style scoped>
.tg-root { margin: 8px 0 24px; }
.tg-bar {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  border-bottom: 1px solid var(--vp-c-divider);
  padding-bottom: 10px;
  margin-bottom: 18px;
}
.tg-btn {
  padding: 6px 14px;
  border-radius: 8px;
  font-size: 13px;
  font-weight: 650;
  color: var(--vp-c-text-2);
  background: transparent;
  border: 1px solid transparent;
  cursor: pointer;
  transition: all 0.12s ease;
}
.tg-btn:hover {
  color: var(--vp-c-text-1);
  background: var(--vp-c-bg-soft);
}
.tg-btn.active {
  color: var(--vp-c-brand-1);
  background: var(--vp-c-brand-soft);
  border-color: var(--vp-c-brand-1);
}
.tg-pane > :first-child { margin-top: 0 !important; }
</style>
