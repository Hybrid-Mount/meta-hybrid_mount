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
  uniqueActiveMounts,
  groupActiveMounts,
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
    .map((key) => t(key === "config.modeMagic" ? "modules.modeShortMagic" : key))
    .join(" · "),
);
const mounted = computed(
  () => moduleStore.modules.filter((module) => module.is_mounted).length,
);
const mounts = computed(() => uniqueActiveMounts(sysStore.state?.active_mounts ?? []));
const groups = computed(() => groupActiveMounts(mounts.value));
const errors = computed(() =>
  collectStatusErrors(sysStore.state, {
    loadError: sysStore.loadError,
    moduleScanError: moduleStore.loadError,
  }),
);
const installIssue = computed(() => {
  const install = sysStore.installState;
  if (!install) return "";
  if (!install.installed) return t("status.installIncomplete");
  return install.compatible ? "" : t("status.incompatible");
});
const status = computed(() => {
  if (errors.value.length) return "abnormal";
  if (installIssue.value) return "abnormal";
  if (!sysStore.state || sysStore.state.timestamp <= 0) return "notReady";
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
    <WearListItem class="hm-status-summary" effect="surface">
      <WearCard
        class="hm-wear-hero"
        :data-status="status"
        :actionable="errors.length > 0"
        @click="
          errors.length &&
          navigation.open({
            route: 'status',
            section: 'errors',
            title: t('common.statusErrors'),
          })
        "
      >
        <div class="hm-health-row">
          <span class="hm-badge hm-health">
            <ManagerIcon v-if="status === 'abnormal'" name="error" />
            {{ t(`status.${status}`) }}
          </span>
        </div>
        <strong v-if="installIssue || backend" class="hm-hero-backend">{{
          installIssue || backend
        }}</strong>
        <span class="hm-hero-version"
          >v{{ sysStore.version
          }}<template v-if="sysStore.state && sysStore.state.timestamp > 0">
            · {{ t("status.mountTargetCount", { count: mounts.length }) }}</template
          ></span
        >
      </WearCard>
    </WearListItem>
    <WearListItem class="hm-status-summary">
      <div class="hm-metrics-grid">
        <WearCard class="hm-metric-card">
          <span class="hm-card-pair">
            <span>{{ t("wear.mountedModules") }}</span>
            <strong>{{ moduleStore.hasLoaded ? mounted : "…" }}</strong>
          </span>
        </WearCard>
        <WearCard class="hm-metric-card">
          <span class="hm-card-pair">
            <span>{{ t("wear.mountSource") }}</span>
            <strong>{{ sysStore.installState?.mount_source || "-" }}</strong>
          </span>
        </WearCard>
      </div>
    </WearListItem>
    <WearListItem
      ><WearListSubHeader>{{ t("status.modeStats") }}</WearListSubHeader></WearListItem
    >
    <WearListItem effect="surface"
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
        icon="folder"
        :detail="groups.map((group) => group.root + ' · ' + group.count).join(' / ')"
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
        icon="info"
        :aria-label="t('status.sysInfoTitle')"
        :detail="sysStore.device.model"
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
        icon="power"
        tone="primary"
        actionable
        :label="t('common.reboot')"
        @click="reboot"
    /></WearListItem>
    <template #edge
      ><WearEdgeButton
        :disabled="loading"
        :aria-label="t('common.refresh')"
        @click="refresh"
        >{{ t("common.refresh") }}</WearEdgeButton
      ></template
    >
  </WearPage>
</template>
