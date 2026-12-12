<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, onMounted, ref, useTemplateRef } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearSwitchButton,
  WearEdgeButton,
  WearText,
} from "@hanhanawa/wear-m3e-vue";
import { configStore } from "../../../lib/stores/configStore";
import { sysStore } from "../../../lib/stores/sysStore";
import { uiStore } from "../../../lib/stores/uiStore";
import type { AppConfig } from "../../../lib/types";
import ManagerRow from "../components/ManagerRow.vue";
import WearPage from "../components/WearPage.vue";
import LoadFailurePage from "../components/LoadFailurePage.vue";
import CapabilityStatus from "../components/CapabilityStatus.vue";
import { modeLabels, useWearNavigation } from "../navigation";

const { t } = useI18n();
const navigation = useWearNavigation();
const busy = computed(() => configStore.loading || configStore.saving);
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
      label: t(modeLabels[value]),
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
function overlay() {
  const values = configStore.config.tmpfs_xattr_supported
    ? (["tmpfs", "ext4"] as const)
    : (["ext4"] as const);
  navigation.open({
    route: "choice",
    title: t("config.overlayMode"),
    value: configStore.config.overlay_mode,
    hint: configStore.config.tmpfs_xattr_supported
      ? undefined
      : t("wear.tmpfsUnavailable"),
    options: values.map((value) => ({
      value,
      label: t(value === "tmpfs" ? "config.overlayTmpfs" : "config.overlayExt4"),
      select: () => update({ overlay_mode: value }),
    })),
  });
}
const directory = useTemplateRef<HTMLTextAreaElement>("directory");
const directoryDraft = ref<string>();
function finishDirectory() {
  const moduledir = directoryDraft.value?.replace(/[\r\n]/g, "").trim();
  if (moduledir && moduledir !== configStore.config.moduledir) update({ moduledir });
  directoryDraft.value = undefined;
}
function directoryKey(event: KeyboardEvent) {
  if (event.isComposing) return;
  event.preventDefault();
  if (event.key === "Escape") directoryDraft.value = undefined;
  directory.value!.blur();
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
  <WearPage v-else class="hm-config-screen" :title="t('tabs.config')">
    <WearListItem effect="surface"
      ><ManagerRow
        icon="storage"
        actionable
        :disabled="busy || !sysStore.installState"
        :label="t('config.defaultMode')"
        :detail="t(modeLabels[configStore.config.default_mode])"
        @click="mode"
    /></WearListItem>
    <CapabilityStatus />
    <WearListItem effect="surface"
      ><ManagerRow
        icon="settings"
        actionable
        :disabled="busy"
        :label="t('config.overlayMode')"
        :detail="
          t(
            configStore.config.overlay_mode === 'tmpfs'
              ? 'config.overlayTmpfs'
              : 'config.overlayExt4',
          )
        "
        @click="overlay"
    /></WearListItem>
    <WearListItem effect="content"
      ><WearSwitchButton
        :disabled="busy"
        :model-value="configStore.config.disable_umount"
        @update:model-value="update({ disable_umount: $event })"
      >
        {{ t("config.disableUmount") }}
        <template #detail>{{
          t(configStore.config.disable_umount ? "common.enabled" : "common.disabled")
        }}</template>
      </WearSwitchButton>
    </WearListItem>
    <WearListItem :effect="directoryDraft === undefined ? 'surface' : 'none'">
      <ManagerRow
        class="hm-directory"
        icon="folder"
        :label="t('config.moduledir')"
        @click="directory?.focus()"
      >
        <template #detail>
          <textarea
            ref="directory"
            :value="directoryDraft ?? configStore.config.moduledir"
            :aria-label="t('config.moduledir')"
            :disabled="busy"
            rows="1"
            autocomplete="off"
            autocapitalize="off"
            spellcheck="false"
            enterkeyhint="done"
            @focus="directoryDraft = configStore.config.moduledir"
            @input="directoryDraft = directory!.value"
            @keydown.enter.esc="directoryKey"
            @blur="finishDirectory"
          />
        </template>
      </ManagerRow>
    </WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="language"
        actionable
        :label="t('common.language')"
        :detail="language"
        @click="chooseLanguage"
    /></WearListItem>
    <WearListItem class="hm-supporting-text"
      ><WearText role="bodySmall">{{ t("config.applyHint") }}</WearText></WearListItem
    >
    <WearListItem effect="surface"
      ><ManagerRow
        icon="reset"
        tone="primary"
        actionable
        :label="t('common.reset')"
        :disabled="busy"
        @click="reset"
    /></WearListItem>
    <template #edge
      ><WearEdgeButton
        :disabled="busy"
        :aria-label="t(configStore.saving ? 'common.saving' : 'config.save')"
        @click="save"
        >{{ t(configStore.saving ? "common.saving" : "config.save") }}</WearEdgeButton
      ></template
    >
  </WearPage>
</template>
