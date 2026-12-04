<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, onMounted } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearCard,
  WearEdgeButton,
  WearText,
} from "@hanhanawa/wear-m3e-vue";
import { configStore } from "../../../lib/stores/configStore";
import { sysStore } from "../../../lib/stores/sysStore";
import { uiStore } from "../../../lib/stores/uiStore";
import type { AppConfig } from "../../../lib/types";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import WearPage from "../components/WearPage.vue";
import LoadFailurePage from "../components/LoadFailurePage.vue";
import CapabilityStatus from "../components/CapabilityStatus.vue";
import { useWearNavigation } from "../navigation";

const { t } = useI18n();
const navigation = useWearNavigation();
const busy = computed(() => configStore.loading || configStore.saving);
const modeLabels = computed(() => ({
  overlay: t("config.modeOverlay"),
  magic: t("config.modeMagic"),
  vfs: t("config.modeVfs"),
}));
const language = computed(
  () =>
    uiStore.availableLanguages.find((item) => item.code === uiStore.lang)?.display ??
    uiStore.lang,
);
function update(patch: Partial<AppConfig>) {
  configStore.setConfig({ ...configStore.config, ...patch });
}
function mode() {
  if (!sysStore.installState) return;
  navigation.open({
    route: "choice",
    title: t("config.defaultMode"),
    value: configStore.config.default_mode,
    options: sysStore.defaultMountModes.map((value) => ({
      value,
      label: modeLabels.value[value],
      select: () => update({ default_mode: value }),
    })),
  });
}
function chooseLanguage() {
  navigation.open({
    route: "choice",
    title: t("common.language"),
    value: uiStore.lang,
    options: uiStore.availableLanguages.map((item) => ({
      value: item.code,
      label: item.display,
      select: () => {
        void uiStore.setLang(item.code);
      },
    })),
  });
}
async function save() {
  const ok = await configStore.saveConfig();
  uiStore.showToast(t(ok ? "config.saveSuccess" : "config.saveFailed"));
}
function reset() {
  navigation.open({
    route: "confirm",
    title: t("common.reset"),
    body: t("config.resetConfirm"),
    confirmLabel: t("common.reset"),
    confirm: async () => {
      const ok = await configStore.resetConfig();
      uiStore.showToast(t(ok ? "config.resetSuccess" : "config.resetFailed"));
    },
  });
}
onMounted(() =>
  Promise.all([sysStore.ensureStatusLoaded(), configStore.ensureConfigLoaded()]),
);
</script>

<template>
  <LoadFailurePage
    v-if="configStore.loading || !configStore.hasLoaded"
    :title="t('tabs.config')"
    :reason="t('wear.configUnavailable')"
    :loading="configStore.loading"
    @retry="configStore.loadConfig"
  />
  <WearPage v-else :title="t('tabs.config')">
    <WearListItem effect="surface">
      <WearCard
        class="hm-config-card"
        actionable
        :aria-label="t('wear.mountSettings')"
        :disabled="busy || !configStore.hasLoaded"
        @click="
          navigation.open({ route: 'mount-config', title: t('wear.mountSettings') })
        "
      >
        <template #icon><ManagerIcon name="folder" /></template>
        <template #title>{{ t("wear.mountSettings") }}</template>
        <span class="hm-card-detail hm-card-path">{{
          configStore.config.moduledir
        }}</span>
        <div class="hm-card-pair">
          <span>{{ t("wear.storageMode") }}</span><strong>{{
            t(
              configStore.config.overlay_mode === "tmpfs"
                ? "config.overlayTmpfs"
                : "config.overlayExt4",
            )
          }}</strong>
        </div>
      </WearCard>
    </WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="storage"
        actionable
        :disabled="busy || !sysStore.installState"
        :label="t('config.defaultMode')"
        :detail="modeLabels[configStore.config.default_mode]"
        @click="mode"
    /></WearListItem>
    <CapabilityStatus />
    <WearListItem class="hm-supporting-text"
      ><WearText role="bodySmall">{{ t("config.applyHint") }}</WearText></WearListItem
    >
    <WearListItem effect="surface"
      ><ManagerRow
        icon="reset"
        actionable
        :label="t('common.reset')"
        :disabled="busy"
        @click="reset"
    /></WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="language"
        actionable
        :label="t('common.language')"
        :detail="language"
        @click="chooseLanguage"
    /></WearListItem>
    <template #edge
      ><WearEdgeButton
        :disabled="busy || !configStore.hasLoaded"
        :aria-label="t(configStore.saving ? 'common.saving' : 'config.save')"
        @click="save"
        ><template #icon><ManagerIcon name="save" /></template></WearEdgeButton
    ></template>
  </WearPage>
</template>
