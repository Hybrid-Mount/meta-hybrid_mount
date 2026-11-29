<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { onBeforeUnmount, ref } from "vue";
import {
  WearScreenScaffold,
  WearList,
  WearListItem,
  WearListHeader,
  WearEdgeButton,
  WearCircularProgressIndicator,
  wearMotion,
} from "@hanhanawa/wear-m3e-vue";
import { useI18n } from "vue-i18n";
import ManagerIcon from "./ManagerIcon.vue";
import { useWearNavigation } from "../navigation";

defineProps<{
  title: string;
  back?: boolean;
  hideHeading?: boolean;
  loading?: boolean;
  loadingLabel?: string;
}>();
const { t } = useI18n();
const navigation = useWearNavigation();
const list = ref<InstanceType<typeof WearList>>();
const position = ref(0);
let scrollFrame = 0;

function stopScrolling() {
  cancelAnimationFrame(scrollFrame);
}

function scrollToTop() {
  stopScrolling();
  const currentList = list.value!;
  if (matchMedia("(prefers-reduced-motion: reduce)").matches) {
    currentList.scrollTo(0);
    return;
  }
  const startPosition = currentList.viewport!.scrollTop;
  const startTime = performance.now();
  function step(now: number) {
    const progress = Math.min((now - startTime) / wearMotion.durations.medium4, 1);
    currentList.scrollTo(startPosition * (1 - progress) ** 3);
    if (progress < 1) scrollFrame = requestAnimationFrame(step);
  }
  scrollFrame = requestAnimationFrame(step);
}

onBeforeUnmount(stopScrolling);
</script>
<template>
  <WearScreenScaffold
    class="hm-manager-screen"
    :label="title"
    :aria-busy="loading"
    @pointerdown.capture="stopScrolling"
    @wheel.capture.passive="stopScrolling"
    @keydown.capture="stopScrolling"
  >
    <WearList
      ref="list"
      :label="title"
      :inert="loading"
      @scroll-info="position = $event.position"
    >
      <slot v-if="!hideHeading" name="header">
        <WearListItem class="hm-page-heading" effect="none"
          ><WearListHeader :level="1">{{ title }}</WearListHeader></WearListItem
        >
      </slot>
      <slot />
    </WearList>
    <div v-if="loading" class="hm-wear-loading" role="status">
      <WearCircularProgressIndicator :label="loadingLabel || t('wear.loading')" />
    </div>
    <template #edge>
      <slot name="edge">
        <WearEdgeButton
          :disabled="!back && position === 0"
          :aria-label="t(back ? 'wear.back' : 'wear.backToTop')"
          @click="back ? navigation.back() : scrollToTop()"
          ><template #icon><ManagerIcon :name="back ? 'back' : 'up'" /></template
        ></WearEdgeButton>
      </slot>
    </template>
  </WearScreenScaffold>
</template>
