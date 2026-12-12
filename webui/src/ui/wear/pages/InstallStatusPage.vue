<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed } from "vue";
import { useI18n } from "vue-i18n";
import { WearListItem } from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import WearPage from "../components/WearPage.vue";
import ManagerRow from "../components/ManagerRow.vue";
const { t } = useI18n();
function state(value: boolean | null | undefined) {
  return value == null ? t("info.unverified") : value ? "✓" : "✗";
}
const rows = computed(
  () =>
    [
      {
        icon: "info",
        label: t("status.installTitle"),
        value: !sysStore.installState
          ? t("info.unverified")
          : !sysStore.installState.installed
            ? t("status.installIncomplete")
            : t(
                sysStore.installState.compatible
                  ? "status.compatible"
                  : "status.incompatible",
              ),
      },
      {
        icon: "file",
        label: t("info.binary"),
        value: state(sysStore.installState?.binary),
      },
      {
        icon: "storage",
        label: t("info.overlaySupported"),
        value: state(sysStore.installState?.overlay_supported),
      },
      {
        icon: "memory",
        label: t("info.tmpfsSupported"),
        value: state(sysStore.installState?.tmpfs_supported),
      },
      {
        icon: "storage",
        label: t("info.vfsSupported"),
        value: state(sysStore.installState?.vfs_supported),
      },
      {
        icon: "tune",
        label: t("info.vfsType"),
        value:
          (
            { lkm: "LKM", builtin: "Built-in", nomount: "NoMount" } as Record<
              string,
              string
            >
          )[sysStore.installState?.vfs_type ?? ""] ?? t("info.unverified"),
      },
      {
        icon: "security",
        label: t("info.nukeSupported"),
        value:
          sysStore.installState?.nuke_type === "ksud"
            ? "ksud"
            : state(sysStore.installState?.nuke_supported),
      },
    ] as const,
);
</script>
<template>
  <WearPage class="hm-info-screen" :title="t('info.installTitle')">
    <WearListItem v-for="row in rows" :key="row.label" effect="surface"
      ><ManagerRow :icon="row.icon" :label="row.label" :detail="row.value"
    /></WearListItem>
  </WearPage>
</template>
