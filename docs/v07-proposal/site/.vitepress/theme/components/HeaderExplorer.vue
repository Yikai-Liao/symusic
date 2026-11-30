<script setup lang="ts">
import { useRouter } from 'vitepress'
import { computed, nextTick, onMounted, onUnmounted, ref } from 'vue'
import { useLang } from '../useLang'

export interface ExplorerItem {
  id: string
  label: string
  path?: string
  badge?: string
  tone?: 'green' | 'blue' | 'purple' | 'amber'
  summary: string
}

export interface ExplorerGroup {
  title: string
  items: ExplorerItem[]
}

const props = defineProps<{
  groups: ExplorerGroup[]
  initial?: string
}>()

const { t } = useLang()
const router = useRouter()

const paneIdPrefix = 'hx-sec-'
const allItems = computed(() => props.groups.flatMap((g) => g.items))
const validIds = computed(() => new Set(allItems.value.map((i) => i.id)))
const active = ref(props.initial || allItems.value[0]?.id || '')
const showAll = ref(false)
const paneContainer = ref<HTMLElement | null>(null)

const currentItem = computed(
  () => allItems.value.find((i) => i.id === active.value) || allItems.value[0]
)

function syncFromHash() {
  if (typeof window === 'undefined') return
  const raw = window.location.hash.replace(/^#/, '')
  if (!raw) return
  if (validIds.value.has(raw)) {
    active.value = raw
    return
  }

  let headingId: string
  try {
    headingId = decodeURIComponent(raw)
  } catch {
    return
  }

  const heading = document.getElementById(headingId)
  const pane = heading?.closest('.hx-pane')
  if (!heading || !pane || pane.parentElement !== paneContainer.value) return

  active.value = pane.id.slice(paneIdPrefix.length)
  nextTick(() => heading.scrollIntoView({ block: 'center' }))
}

function selectItem(id: string) {
  active.value = id
  if (typeof window !== 'undefined') {
    const url = `${window.location.pathname}${window.location.search}#${id}`
    window.history.replaceState(null, '', url)
    if (showAll.value) {
      const el = document.getElementById(`${paneIdPrefix}${id}`)
      el?.scrollIntoView({ behavior: 'smooth', block: 'start' })
    }
  }
}

let previousAfterRouteChange: typeof router.onAfterRouteChange
async function syncAfterRouteChange(to: string) {
  await (previousAfterRouteChange ?? router.onAfterRouteChanged)?.(to)
  syncFromHash()
}

onMounted(() => {
  syncFromHash()
  window.addEventListener('hashchange', syncFromHash)
  // VitePress keyboard search navigates without emitting hashchange.
  previousAfterRouteChange = router.onAfterRouteChange
  router.onAfterRouteChange = syncAfterRouteChange
})

onUnmounted(() => {
  window.removeEventListener('hashchange', syncFromHash)
  if (router.onAfterRouteChange === syncAfterRouteChange) {
    router.onAfterRouteChange = previousAfterRouteChange
  }
})
</script>

<template>
  <div class="hx-shell">
    <!-- Left sticky file & spec navigator -->
    <aside class="hx-nav" aria-label="Header and specification navigator">
      <div class="hx-mode-row">
        <button
          type="button"
          class="hx-mode-btn"
          :class="{ active: !showAll }"
          @click="showAll = false"
        >
          {{ t('Single View', '单文件切换') }}
        </button>
        <button
          type="button"
          class="hx-mode-btn"
          :class="{ active: showAll }"
          @click="showAll = true"
        >
          {{ t('Show All (Ctrl+F)', '全部展开') }}
        </button>
      </div>

      <div v-for="group in groups" :key="group.title" class="hx-group">
        <div class="hx-group-title">{{ group.title }}</div>
        <div class="hx-group-list">
          <button
            v-for="item in group.items"
            :key="item.id"
            type="button"
            class="hx-item"
            :class="{ active: !showAll && active === item.id }"
            @click="selectItem(item.id)"
          >
            <span class="hx-item-lbl">{{ item.label }}</span>
            <span v-if="item.badge" class="hx-pill" :class="item.tone || 'green'">{{ item.badge }}</span>
          </button>
        </div>
      </div>
    </aside>

    <!-- Right full-height content area (every slot stays in DOM for VitePress local search) -->
    <div ref="paneContainer" class="hx-main">
      <template v-for="item in allItems" :key="item.id">
        <section
          v-show="showAll || active === item.id"
          :id="`${paneIdPrefix}${item.id}`"
          class="hx-pane"
          :class="{ stacked: showAll }"
        >
          <div class="hx-pane-head">
            <div class="hx-pane-title-row">
              <code class="hx-path">{{ item.path || item.label }}</code>
              <span v-if="item.badge" class="rev-tag" :class="item.tone || 'green'">{{ item.badge }}</span>
              <a class="hx-anchor" :href="`#${item.id}`" @click.prevent="selectItem(item.id)">#</a>
            </div>
            <p class="hx-summary">{{ item.summary }}</p>
          </div>
          <div class="hx-pane-body">
            <slot :name="item.id" />
          </div>
        </section>
      </template>
    </div>
  </div>
</template>

<style scoped>
.hx-shell {
  display: grid;
  grid-template-columns: 272px minmax(0, 1fr);
  gap: 18px;
  align-items: start;
  margin: 12px 0 28px;
}

.hx-nav {
  position: sticky;
  top: calc(var(--vp-nav-height) + 16px);
  max-height: calc(100vh - var(--vp-nav-height) - 32px);
  overflow-y: auto;
  border: 1px solid var(--vp-c-divider);
  border-radius: 11px;
  background: var(--vp-c-bg-soft);
  padding: 10px;
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.hx-mode-row {
  flex-shrink: 0;
  display: grid;
  grid-template-columns: 1fr 1fr;
  border: 1px solid var(--vp-c-divider);
  border-radius: 7px;
  overflow: hidden;
  background: var(--vp-c-bg);
}

.hx-mode-btn {
  padding: 6px 8px;
  font-size: 12.5px;
  font-weight: 700;
  color: var(--vp-c-text-2);
  background: transparent;
  border: none;
  cursor: pointer;
  white-space: nowrap;
}

.hx-mode-btn + .hx-mode-btn {
  border-left: 1px solid var(--vp-c-divider);
}

.hx-mode-btn.active {
  background: var(--vp-c-brand-1);
  color: #fff;
}

.hx-group {
  flex-shrink: 0;
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.hx-group-title {
  font-size: 11.5px;
  font-weight: 800;
  letter-spacing: 0.03em;
  text-transform: uppercase;
  color: var(--vp-c-text-3);
  padding: 2px 6px;
}

.hx-group-list {
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.hx-item {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
  width: 100%;
  text-align: left;
  padding: 6px 8px;
  border-radius: 7px;
  border: 1px solid transparent;
  background: transparent;
  color: var(--vp-c-text-1);
  font-size: 13px;
  font-weight: 550;
  cursor: pointer;
  transition: background 0.1s ease, border-color 0.1s ease;
}

.hx-item:hover {
  background: var(--vp-c-bg);
}

.hx-item.active {
  background: var(--vp-c-brand-soft);
  border-color: var(--vp-c-brand-1);
  color: var(--vp-c-brand-1);
  font-weight: 700;
}

.hx-item-lbl {
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  font-family: var(--vp-font-family-mono);
  font-size: 12.4px;
}

.hx-pill {
  font-size: 10.5px;
  font-weight: 750;
  padding: 1px 6px;
  border-radius: 999px;
  flex-shrink: 0;
}

.hx-pill.green  { background: var(--rev-new-bg); color: var(--rev-new-text); }
.hx-pill.blue   { background: var(--rev-blue-bg); color: var(--rev-blue-text); }
.hx-pill.purple { background: var(--rev-purple-bg); color: var(--rev-purple-text); }
.hx-pill.amber  { background: var(--rev-warn-bg); color: var(--rev-warn-text); }

.hx-main {
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 22px;
}

.hx-pane {
  border: 1px solid var(--vp-c-divider);
  border-radius: 12px;
  background: var(--vp-c-bg);
  overflow: hidden;
  scroll-margin-top: calc(var(--vp-nav-height) + 18px);
}

.hx-pane-head {
  padding: 12px 16px;
  border-bottom: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
}

.hx-pane-title-row {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
}

.hx-path {
  font-size: 14px !important;
  font-weight: 750;
  color: var(--vp-c-text-1);
  background: var(--vp-c-bg) !important;
  border: 1px solid var(--vp-c-divider);
  padding: 2px 8px !important;
  border-radius: 6px !important;
}

.hx-anchor {
  margin-left: auto;
  font-family: var(--vp-font-family-mono);
  font-size: 13px;
  font-weight: 700;
  color: var(--vp-c-text-3);
  text-decoration: none !important;
}

.hx-anchor:hover {
  color: var(--vp-c-brand-1);
}

.hx-summary {
  margin: 7px 0 0 !important;
  font-size: 13.5px !important;
  color: var(--vp-c-text-2);
  line-height: 1.55 !important;
}

.hx-pane-body {
  padding: 12px 16px 16px;
}

.hx-pane-body > :first-child { margin-top: 0 !important; }
.hx-pane-body > :last-child  { margin-bottom: 0 !important; }

@media (max-width: 920px) {
  .hx-shell {
    grid-template-columns: 1fr;
  }
  .hx-nav {
    position: static;
    max-height: none;
  }
  .hx-group-list {
    flex-direction: row;
    flex-wrap: wrap;
    gap: 6px;
  }
  .hx-item {
    width: auto;
    border-color: var(--vp-c-divider);
    background: var(--vp-c-bg);
  }
}
</style>
