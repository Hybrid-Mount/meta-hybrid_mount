<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { useI18n } from "vue-i18n";
import type { Module } from "../../../lib/types";
import { sysStore } from "../../../lib/stores/sysStore";
import { moduleDiagnosticSummary } from "../../../lib/mountDiagnostics";
import { shortModeLabels } from "../navigation";
import ManagerText from "./ManagerText.vue";

defineProps<{ module: Module; detail?: boolean }>();
const { t } = useI18n();
</script>

<template>
  <div class="hm-identity">
    <div class="hm-identity-title">
      <strong>{{ module.name || module.id }}</strong>
      <span v-if="module.blacklisted" class="hm-badge hm-blacklisted">{{
        t("modules.blacklisted")
      }}</span>
      <span
        v-else-if="module.mode !== 'vfs' || sysStore.vfsSupported"
        class="hm-badge"
        :data-mode="module.mode"
        >{{ t(shortModeLabels[module.mode]) }}</span
      >
    </div>
    <div v-if="detail" class="hm-metadata">
      <code>{{ module.id }}</code>
    </div>
    <div class="hm-metadata">
      {{ module.version || "-" }} ·
      <span class="hm-mount-state">{{
        t(module.is_mounted ? "wear.mounted" : "wear.notMounted")
      }}</span>
    </div>
    <ManagerText
      v-if="!detail && (module.mount_error || moduleDiagnosticSummary(module))"
      class="hm-wear-error"
      :text="t('modules.mountError')"
    />
  </div>
</template>
