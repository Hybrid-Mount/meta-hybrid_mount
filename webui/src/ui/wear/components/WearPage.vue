<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts" generic="Item">
import { onBeforeUnmount, ref } from "vue";
import {
  WearScreenScaffold,
  WearList,
  WearTransformingLazyColumn,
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
  items?: readonly Item[];
  itemKey?: (item: Item, index: number) => string | number;
}>();
const { t } = useI18n();
const navigation = useWearNavigation();
const list = ref<InstanceType<typeof WearList>>();
const virtualList = ref<HTMLElement>();
const position = ref(0);
let scrollFrame = 0;

function stopScrolling() {
  cancelAnimationFrame(scrollFrame);
}

function scrollToTop() {
  stopScrolling();
  const viewport =
    list.value?.viewport ??
    virtualList.value?.querySelector<HTMLElement>(".wear-list-viewport");
  if (!viewport) return;
  if (matchMedia("(prefers-reduced-motion: reduce)").matches) {
    viewport.scrollTop = 0;
    return;
  }
  const startPosition = viewport.scrollTop;
  const startTime = performance.now();
  const step = (now: number) => {
    const progress = Math.min((now - startTime) / wearMotion.durations.medium4, 1);
    viewport.scrollTop = startPosition * (1 - progress) ** 3;
    if (progress < 1) scrollFrame = requestAnimationFrame(step);
  };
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
    <div v-if="items && itemKey" ref="virtualList" class="hm-virtual-list">
      <WearTransformingLazyColumn
        :items="items"
        :item-key="itemKey"
        :label="title"
        :transform="false"
        :inert="loading"
        @scroll-info="position = $event.position"
      >
        <template #header>
          <div class="hm-virtual-list-header">
            <slot v-if="!hideHeading" name="header">
              <WearListItem class="hm-page-heading" effect="none"
                ><WearListHeader :level="1">{{ title }}</WearListHeader></WearListItem
              >
            </slot>
            <slot name="before-items" />
          </div>
        </template>
        <template #default="{ item }"><slot name="item" :item="item" /></template>
        <template #footer><slot /></template>
      </WearTransformingLazyColumn>
    </div>
    <WearList
      v-else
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
