<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from "vue";
const props = withDefaults(defineProps<{ text: string; lines?: number }>(), { lines: 1 });
const box = ref<HTMLElement>();
const content = ref<HTMLElement>();
const probe = ref<HTMLElement>();
const run = ref<HTMLElement>();
const distance = ref(0);
const reduceMotion = window.matchMedia("(prefers-reduced-motion: reduce)");
const reduced = ref(reduceMotion.matches);
const scrolling = computed(() => distance.value > 1 && !reduced.value);
function measure() {
  const width = run.value!.scrollWidth;
  const available = box.value!.clientWidth;
  const lineHeight = Number.parseFloat(getComputedStyle(content.value!).lineHeight);
  distance.value =
    props.lines === 1 || probe.value!.scrollHeight > lineHeight * props.lines + 1
      ? Math.max(0, width - available)
      : 0;
}
function motion() {
  reduced.value = reduceMotion.matches;
}
const observer = new ResizeObserver(measure);
watch(
  () => props.text,
  () => nextTick(measure),
);
onMounted(() => {
  observer.observe(box.value!);
  observer.observe(probe.value!);
  observer.observe(run.value!);
  reduceMotion.addEventListener("change", motion);
});
onBeforeUnmount(() => {
  observer.disconnect();
  reduceMotion.removeEventListener("change", motion);
});
</script>
<template>
  <span
    ref="box"
    class="hm-manager-text"
    :data-scrolling="scrolling"
    :style="{
      '--hm-text-travel': `${distance}px`,
      '--hm-text-duration': `${Math.max(3, distance / 30)}s`,
      '--hm-text-lines': lines,
    }"
    ><span ref="content" class="hm-manager-text-content">{{ text }}</span
    ><span ref="probe" aria-hidden="true" class="hm-manager-text-probe">{{ text }}</span
    ><span ref="run" aria-hidden="true" class="hm-manager-text-run">{{
      text
    }}</span></span
  >
</template>
