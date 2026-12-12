<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { useI18n } from "vue-i18n";
import { WearListItem, WearText } from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import ManagerRow from "./ManagerRow.vue";

const { t } = useI18n();
</script>

<template>
  <WearListItem
    v-if="!sysStore.installState && sysStore.loading"
    class="hm-supporting-text"
  >
    <WearText role="bodySmall" aria-live="polite">{{ t("status.checking") }}</WearText>
  </WearListItem>
  <WearListItem v-else-if="!sysStore.installState && sysStore.loadError" effect="surface">
    <ManagerRow
      icon="refresh"
      tone="error"
      actionable
      :label="t('wear.retry')"
      :detail="t('wear.statusUnavailable')"
      @click="sysStore.loadStatus"
    />
  </WearListItem>
</template>
