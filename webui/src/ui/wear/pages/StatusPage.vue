<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, onMounted, ref } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearCard,
  WearEdgeButton,
  WearListItem,
  WearListSubHeader,
} from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import { moduleStore } from "../../../lib/stores/moduleStore";
import { configStore } from "../../../lib/stores/configStore";
import {
  backendDisplayKeys,
  collectStatusErrors,
  statusFailureSummary,
} from "../../../lib/statusMounts";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import WearPage from "../components/WearPage.vue";
import LoadFailurePage from "../components/LoadFailurePage.vue";
import { useWearNavigation } from "../navigation";

const { t } = useI18n();
const navigation = useWearNavigation();
const refreshing = ref(false);
const loading = computed(
  () => refreshing.value || sysStore.loading || moduleStore.loading,
);
const backend = computed(() =>
  backendDisplayKeys(sysStore.state, sysStore.vfsSupported)
    .map((key) => t(key))
    .join(" · "),
);
const mounted = computed(
  () => moduleStore.modules.filter((module) => module.is_mounted).length,
);
const errors = computed(() =>
  collectStatusErrors(sysStore.state, {
    loadError: sysStore.loadError,
    moduleScanError: moduleStore.loadError,
  }),
);
const status = computed(() => {
  if (errors.value.length) return "abnormal";
  if (!sysStore.state || sysStore.state.timestamp <= 0) return "notReady";
  if (!sysStore.installState?.installed || !sysStore.installState.compatible) {
    return "abnormal";
  }
  const failure = statusFailureSummary(
    sysStore.state,
    {
      abnormal: t("status.abnormal"),
      loadError: t("status.loadError"),
      mountFailures: (count) => t("status.mountFailures", { count }),
    },
    sysStore.vfsSupported,
  );
  return failure ? "abnormal" : "working";
});
const statistics = computed(() => [
  {
    mode: "overlay",
    label: t("config.modeOverlay"),
    count: sysStore.state?.mode_stats.overlayfs ?? 0,
    detail: t("status.mountCount", {
      count: sysStore.state?.mount_stats.overlayfs_mounts ?? 0,
    }),
  },
  {
    mode: "magic",
    label: t("config.modeMagic"),
    count: sysStore.state?.mode_stats.magicmount ?? 0,
    detail: t("status.magicOperationCount", {
      files: sysStore.state?.mount_stats.files_mounted ?? 0,
      symlinks: sysStore.state?.mount_stats.symlinks_created ?? 0,
    }),
  },
  ...(sysStore.vfsSupported
    ? [
        {
          mode: "vfs",
          label: t("config.modeVfs"),
          count: sysStore.state?.mode_stats.vfs ?? 0,
          detail: "",
        },
      ]
    : []),
]);
async function refresh() {
  if (refreshing.value) return;
  refreshing.value = true;
  await Promise.all([
    sysStore.loadStatus(),
    sysStore.loadBootGuards(),
    moduleStore.loadModules(),
    configStore.ensureConfigLoaded(),
  ]);
  refreshing.value = false;
}
function reboot() {
  navigation.open({
    route: "confirm",
    title: t("common.rebootTitle"),
    body: t("common.rebootConfirm"),
    confirmLabel: t("common.reboot"),
    confirm: () => {
      void sysStore.rebootDevice();
    },
  });
}
onMounted(refresh);
</script>

<template>
  <LoadFailurePage
    v-if="sysStore.loadError && !sysStore.hasLoaded"
    :title="t('common.appName')"
    :reason="t('wear.statusUnavailable')"
    :detail="sysStore.loadError"
    :loading="loading"
    @retry="refresh"
  />
  <WearPage
    v-else
    class="hm-status-screen"
    :title="t('common.appName')"
    :loading="loading"
    :loading-label="t('status.checking')"
  >
    <WearListItem class="hm-status-summary" effect="none">
      <WearCard variant="filled" class="hm-wear-hero" :data-status="status">
        <strong class="hm-hero-label">{{ t(`status.${status}`) }}</strong>
        <span v-if="backend" class="hm-hero-backend">{{ backend }}</span>
        <span class="hm-hero-version">{{
          t("status.workingVersion", { version: sysStore.version })
        }}</span>
        <span class="hm-hero-mark" aria-hidden="true">
          <ManagerIcon
            :name="
              status === 'working' ? 'check' : status === 'abnormal' ? 'error' : 'info'
            "
          />
        </span>
      </WearCard>
    </WearListItem>
    <WearListItem class="hm-status-summary" effect="none">
      <div class="hm-metrics-grid">
        <WearCard class="hm-metric-card">
          <span class="hm-card-pair">
            <span>{{ t("status.moduleActive") }}</span>
            <strong>{{ moduleStore.hasLoaded ? mounted : "…" }}</strong>
          </span>
        </WearCard>
        <WearCard class="hm-metric-card">
          <span class="hm-card-pair">
            <span>{{ t("status.mountSource") }}</span>
            <strong>{{ sysStore.installState?.mount_source || "-" }}</strong>
          </span>
        </WearCard>
      </div>
    </WearListItem>
    <WearListItem v-if="errors.length" effect="surface"
      ><ManagerRow
        icon="error"
        tone="error"
        actionable
        :label="t('common.statusErrors')"
        @click="
          navigation.open({
            route: 'status',
            section: 'errors',
            title: t('common.statusErrors'),
          })
        "
    /></WearListItem>
    <WearListItem
      ><WearListSubHeader>{{ t("status.modeStats") }}</WearListSubHeader></WearListItem
    >
    <WearListItem effect="none"
      ><WearCard class="hm-stats-card">
        <div class="hm-distribution" aria-hidden="true">
          <span
            v-for="row in statistics"
            :key="row.mode"
            :data-mode="row.mode"
            :style="{ flexGrow: row.count, display: row.count ? undefined : 'none' }"
          />
        </div>
        <div v-for="row in statistics" :key="row.mode" class="hm-stat-row">
          <div class="hm-card-pair">
            <span>{{ row.label }}</span><strong>{{
              t("status.moduleCount", { count: row.count })
            }}</strong>
          </div>
          <span v-if="row.detail" class="hm-card-detail">{{ row.detail }}</span>
        </div>
      </WearCard></WearListItem
    >
    <WearListItem effect="surface"
      ><ManagerRow
        icon="info"
        actionable
        :label="t('status.sysInfoTitle')"
        @click="
          navigation.open({
            route: 'status',
            section: 'system',
            title: t('status.sysInfoTitle'),
          })
        "
    /></WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="folder"
        actionable
        :label="t('status.activeMounts')"
        @click="
          navigation.open({
            route: 'status',
            section: 'mounts',
            title: t('status.activeMounts'),
          })
        "
    /></WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="power"
        tone="variant"
        actionable
        :label="t('common.reboot')"
        @click="reboot"
    /></WearListItem>
    <template #edge
      ><WearEdgeButton
        :disabled="loading"
        :aria-label="t('common.refresh')"
        @click="refresh"
        ><template #icon><ManagerIcon name="refresh" /></template></WearEdgeButton
    ></template>
  </WearPage>
</template>
