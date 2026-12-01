<script setup lang="ts">
import { ref } from 'vue'
import { useLang } from '../useLang'

const { t } = useLang()
const tab = ref<'find' | 'fetch' | 'sub'>('find')

const snippets = {
  find: `find_package(symusic 0.7 REQUIRED)
target_link_libraries(my_app PRIVATE symusic::symusic)`,
  fetch: `include(FetchContent)
FetchContent_Declare(
  symusic
  GIT_REPOSITORY https://github.com/Yikai-Liao/symusic.git
  GIT_TAG v0.7.0
)
FetchContent_MakeAvailable(symusic)
target_link_libraries(my_app PRIVATE symusic::symusic)`,
  sub: `add_subdirectory(3rdparty/symusic)
target_link_libraries(my_app PRIVATE symusic::symusic)`
}
</script>

<template>
  <div class="cf-root">
    <!-- 4-tier PRIVATE dependency resolution pipeline (all text >= 14.2px) -->
    <div class="cf-pipe">
      <span class="cf-lbl">{{ t('PRIVATE dependency lookup (FMT_HEADER_ONLY · minimidi · CMake 3.21+)', 'PRIVATE 依赖查找顺序（FMT_HEADER_ONLY · minimidi · CMake 3.21+）') }}</span>
      <div class="cf-steps">
        <code>1. Host TARGET</code><span>→</span>
        <code>2. find_package()</code><span>→</span>
        <code>3. 3rdparty/</code><span>→</span>
        <code>4. FetchContent</code>
      </div>
    </div>

    <div class="rev-strip">
      <span><code>SYMUSIC_BUILD_*=OFF</code> — {{ t('All bindings/tests/benchmarks default OFF; core stays 100% pure MIT (0 dlopen, 0 Threads, 0 GPL/LGPL)', '绑定/测试/基准默认全关；核心 100% 纯 MIT（零 dlopen、零 Threads、零 GPL/LGPL）') }}</span>
      <span><code>SYMUSIC_INSTALL=${PROJECT_IS_TOP_LEVEL}</code> — {{ t('Only 7 core CMake options · Full table in Headers & Spec', '核心仅 7 个 CMake 入参 · 完整清单见「头文件与规范」') }}</span>
    </div>

    <div class="cf-code-box">
      <div class="cf-bar">
        <span class="cf-lbl">{{ t('Downstream CMake', '下游接入方式') }}</span>
        <div class="cf-tabs">
          <button :class="{ active: tab === 'find' }" @click="tab = 'find'">find_package</button>
          <button :class="{ active: tab === 'fetch' }" @click="tab = 'fetch'">FetchContent</button>
          <button :class="{ active: tab === 'sub' }" @click="tab = 'sub'">submodule</button>
        </div>
      </div>
      <pre class="cf-pre"><code>{{ snippets[tab] }}</code></pre>
    </div>
  </div>
</template>

<style scoped>
.cf-root { display: flex; flex-direction: column; gap: 11px; margin: 12px 0 20px; }
.cf-root .rev-strip { font-size: 14.2px; }
.cf-root .rev-strip code { font-size: 14.2px !important; }
.cf-pipe {
  display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 10px;
  padding: 12px 15px; border-radius: 9px; border: 1px solid var(--vp-c-divider); background: var(--vp-c-bg-soft);
}
.cf-lbl { font-size: 14.2px; font-weight: 750; color: var(--vp-c-text-1); }
.cf-steps { display: flex; flex-wrap: wrap; align-items: center; gap: 7px; font-size: 14.2px; color: var(--vp-c-text-2); }
.cf-steps code { font-size: 14.2px !important; }
.cf-code-box { border: 1px solid var(--vp-c-divider); border-radius: 10px; overflow: hidden; background: var(--vp-c-bg); }
.cf-bar {
  display: flex; justify-content: space-between; align-items: center; padding: 9px 14px;
  border-bottom: 1px solid var(--vp-c-divider); background: var(--vp-c-bg-soft);
}
.cf-tabs { display: inline-flex; border: 1px solid var(--vp-c-divider); border-radius: 6px; overflow: hidden; }
.cf-tabs button {
  padding: 4px 11px; font-size: 14.2px; font-weight: 600; font-family: monospace;
  background: var(--vp-c-bg); color: var(--vp-c-text-2); border-right: 1px solid var(--vp-c-divider); cursor: pointer;
}
.cf-tabs button:last-child { border-right: none; }
.cf-tabs button.active { background: var(--vp-c-brand-1); color: #fff; }
.cf-pre { margin: 0 !important; padding: 13px 15px !important; font-size: 14.2px; line-height: 1.55; overflow-x: auto; background: transparent !important; }
</style>
