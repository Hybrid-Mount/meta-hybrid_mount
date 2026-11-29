<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { useI18n } from "vue-i18n";
import { WearListItem, WearText, WearEdgeButton } from "@hanhanawa/wear-m3e-vue";
import WearPage from "./WearPage.vue";
import ManagerIcon from "./ManagerIcon.vue";

defineProps<{
  title: string;
  reason: string;
  detail?: string;
  loading?: boolean;
  back?: boolean;
}>();
defineEmits<{ retry: [] }>();
const { t } = useI18n();
</script>

<template>
  <WearPage :title="title" :back="back" :loading="loading" hide-heading>
    <WearListItem effect="none">
      <div class="hm-load-failure-content" role="alert">
        <ManagerIcon class="hm-load-failure-icon" name="warning" />
        <WearText as="h1" class="hm-load-failure-title" role="titleMedium">{{
          t("wear.loadFailed")
        }}</WearText>
        <WearText role="bodyMedium">{{ reason }}</WearText>
        <WearText v-if="detail" class="hm-load-failure-detail" role="bodySmall">{{
          detail
        }}</WearText>
      </div>
    </WearListItem>
    <template #edge>
      <WearEdgeButton
        :disabled="loading"
        :aria-label="t('wear.retry')"
        @click="$emit('retry')"
      >
        <template #icon><ManagerIcon name="refresh" /></template>
      </WearEdgeButton>
    </template>
  </WearPage>
</template>
