<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts" generic="Item">
import { computed, useTemplateRef } from "vue";
import {
  screenScaled,
  useLogicalSize,
  wearProgress,
  WearScreenScaffold,
  WearList,
  WearTransformingLazyColumn,
  WearListItem,
  WearCircularProgressIndicator,
} from "@hanhanawa/wear-m3e-vue";
import { useI18n } from "vue-i18n";

defineProps<{
  title: string;
  hideHeading?: boolean;
  loading?: boolean;
  loadingLabel?: string;
  items?: readonly Item[];
  itemKey?: (item: Item, index: number) => string | number;
}>();
const { t } = useI18n();
const list = useTemplateRef<InstanceType<typeof WearList>>("list");
const virtualList = useTemplateRef<HTMLDivElement>("virtualList");
const { width, height } = useLogicalSize(
  computed(() => virtualList.value ?? list.value?.viewport),
);
const edgeScale = computed(() =>
  screenScaled(Math.min(width.value, height.value), wearProgress.listEdgeScale),
);
</script>
<template>
  <WearScreenScaffold class="hm-manager-screen" :label="title" :aria-busy="loading">
    <div v-if="items && itemKey" ref="virtualList" class="hm-wear-fill">
      <WearTransformingLazyColumn
        :items="items"
        :item-key="itemKey"
        :label="title"
        :edge-scale="edgeScale"
        :inert="loading"
      >
        <template #header>
          <div class="hm-virtual-list-header">
            <h1 v-if="!hideHeading" class="hm-page-heading">{{ title }}</h1>
            <slot name="before-items" />
          </div>
        </template>
        <template #default="{ item }"><slot name="item" :item="item" /></template>
        <template #footer><slot /></template>
      </WearTransformingLazyColumn>
    </div>
    <WearList v-else ref="list" :label="title" :inert="loading" :edge-scale="edgeScale">
      <WearListItem v-if="!hideHeading">
        <h1 class="hm-page-heading">{{ title }}</h1>
      </WearListItem>
      <slot />
    </WearList>
    <div v-if="loading" class="hm-wear-loading" role="status">
      <WearCircularProgressIndicator :label="loadingLabel || t('wear.loading')" />
    </div>
    <template v-if="$slots.edge" #edge><slot name="edge" /></template>
  </WearScreenScaffold>
</template>
