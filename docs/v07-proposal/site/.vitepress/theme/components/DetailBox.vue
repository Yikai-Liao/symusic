<script setup lang="ts">
defineProps<{ title: string; open?: boolean }>()
</script>

<template>
  <details class="l2" :open="open">
    <summary>{{ title }}</summary>
    <div class="l2-body">
      <slot />
    </div>
  </details>
</template>
