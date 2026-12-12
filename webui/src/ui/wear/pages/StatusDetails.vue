<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, ref } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearAlert,
  WearText,
  WearStatusCard,
} from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import { moduleStore } from "../../../lib/stores/moduleStore";
import { uiStore } from "../../../lib/stores/uiStore";
import {
  activeMountState,
  uniqueActiveMounts,
  groupActiveMounts,
  collectStatusErrors,
  statusErrorDetails,
  statusErrorRows,
} from "../../../lib/statusMounts";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import WearPage from "../components/WearPage.vue";
import { useWearNavigation, type WearScreen } from "../navigation";

defineProps<{ screen: Extract<WearScreen, { route: "status" }> }>();
const { t, te } = useI18n();
const navigation = useWearNavigation();
const busy = ref(false);
const rows = computed(
  () =>
    [
      {
        icon: "watch",
        label: t(te("wear.deviceModel") ? "wear.deviceModel" : "status.modelLabel"),
        value: sysStore.device.model || "-",
      },
      {
        icon: "memory",
        label: t(te("wear.kernelVersion") ? "wear.kernelVersion" : "status.kernelLabel"),
        value: sysStore.systemInfo.kernel || "-",
      },
      {
        icon: "android",
        label: t("status.androidLabel"),
        value: sysStore.device.android || "-",
      },
      {
        icon: "security",
        label: t("status.selinuxLabel"),
        value: sysStore.systemInfo.selinux || "-",
      },
      {
        icon: "storage",
        label: t("status.mountSource"),
        value: sysStore.installState?.mount_source || "-",
      },
    ] as const,
);
const mounts = computed(() => uniqueActiveMounts(sysStore.state?.active_mounts ?? []));
const mountState = computed(() => activeMountState(sysStore.state, mounts.value));
const groups = computed(() => groupActiveMounts(mounts.value));
const errors = computed(() =>
  collectStatusErrors(sysStore.state, {
    loadError: sysStore.loadError,
    moduleScanError: moduleStore.loadError,
  }),
);
const details = computed(() =>
  statusErrorRows(statusErrorDetails(sysStore.state, sysStore.vfsSupported), {
    stage: t("status.detailStage"),
    rollback: t("status.detailRollback"),
    version: t("status.detailVersion"),
  }),
);
async function clearGuards() {
  busy.value = true;
  try {
    const count = await sysStore.clearBootGuards();
    uiStore.showToast(t("status.guardCleared", { count }));
  } catch {
    uiStore.showToast(t("status.guardClearFailed"));
  } finally {
    busy.value = false;
  }
}
function confirmGuards() {
  navigation.open({
    route: "confirm",
    tone: "error",
    title: t("status.guardDialogTitle"),
    body: t("status.guardDialogBody"),
    confirmLabel: t("status.guardAction"),
    confirm: clearGuards,
  });
}
</script>

<template>
  <WearPage :title="screen.title">
    <template v-if="screen.section === 'system'">
      <WearListItem v-for="row in rows" :key="row.icon" effect="surface">
        <ManagerRow
          class="hm-system-row"
          :icon="row.icon"
          :label="row.label"
          :detail="row.value"
        />
      </WearListItem>
    </template>
    <template v-if="screen.section === 'mounts'">
      <WearListItem v-if="mountState !== 'active'"
        ><WearText>{{
          t(mountState === "not-ready" ? "status.notReady" : "status.noActiveMounts")
        }}</WearText></WearListItem
      >
      <template v-for="group in groups" :key="group.root">
        <WearListItem class="hm-supporting-text"
          >{{ group.root }} ·
          {{ t("status.mountTargetCount", { count: group.count }) }}</WearListItem
        >
        <WearListItem
          v-for="mount in mounts.filter(
            (path) => path === group.root || path.startsWith(group.root + '/'),
          )"
          :key="mount"
          effect="surface"
        >
          <WearStatusCard class="hm-manager-row hm-mount-row" data-icon="folder">
            <template #icon><ManagerIcon name="folder" /></template>
            <span
              v-for="(segment, index) in mount.match(/\/?[^/]+\/?|\/+/g)"
              :key="index"
              class="hm-mount-segment"
              >{{ segment }}</span
            >
          </WearStatusCard>
        </WearListItem>
      </template>
    </template>
    <template v-if="screen.section === 'errors'">
      <WearListItem v-if="!errors.length"
        ><WearText>{{ t("status.working") }}</WearText></WearListItem
      >
      <WearListItem v-for="error in errors" :key="error.code" effect="surface">
        <WearAlert tone="error"
          ><template #icon><ManagerIcon name="error" /></template>{{ t(error.code)
          }}<span v-if="error.detail" class="hm-wear-line hm-wear-pre">{{
            error.detail
          }}</span
          ><span v-for="item in error.items" :key="item" class="hm-wear-line">{{
            item
          }}</span></WearAlert
        >
      </WearListItem>
      <WearListItem v-for="row in details" :key="row.label" effect="surface"
        ><ManagerRow icon="info" :label="row.label" :detail="row.value"
      /></WearListItem>
      <WearListItem v-if="sysStore.clearableBootGuards.length" effect="surface"
        ><ManagerRow
          icon="security"
          actionable
          :label="t('status.guardAction')"
          :disabled="busy"
          @click="confirmGuards"
      /></WearListItem>
    </template>
  </WearPage>
</template>

<style scoped>
.hm-mount-row.hm-manager-row :deep(.wear-surface-visual) {
  padding: calc(10 * var(--wear-unit)) calc(14 * var(--wear-unit));
  gap: calc(8 * var(--wear-unit));
}
.hm-mount-row.hm-manager-row :deep(.wear-surface-icon) {
  width: calc(24 * var(--wear-unit));
  height: calc(24 * var(--wear-unit));
}
.hm-mount-row :deep(.wear-surface-title) {
  font-size: var(--wear-type-title-small-size);
  line-height: var(--wear-type-title-small-line-height);
  font-weight: var(--wear-type-title-small-weight);
  letter-spacing: var(--wear-type-title-small-tracking);
}
.hm-mount-segment {
  display: inline-block;
  max-inline-size: 100%;
  overflow-wrap: anywhere;
}
</style>
