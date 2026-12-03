<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, ref } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearAlert,
  WearListSubHeader,
  WearText,
  WearEdgeButton,
} from "@hanhanawa/wear-m3e-vue";
import { moduleStore } from "../../../lib/stores/moduleStore";
import { sysStore } from "../../../lib/stores/sysStore";
import { uiStore } from "../../../lib/stores/uiStore";
import { moduleDiagnosticSummary } from "../../../lib/mountDiagnostics";
import { useRuntimeModule } from "../../../lib/useRuntimeModule";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import WearPage from "../components/WearPage.vue";
import CapabilityStatus from "../components/CapabilityStatus.vue";
import { useWearNavigation, type WearScreen } from "../navigation";

const props = defineProps<{ screen: Extract<WearScreen, { route: "module" }> }>();
const { t } = useI18n();
const draft = props.screen.draft;
const navigation = useWearNavigation();
const saving = ref(false);
const module = computed(() =>
  moduleStore.modules.find((item) => item.id === props.screen.moduleId),
);
const diagnostic = computed(() =>
  module.value ? moduleDiagnosticSummary(module.value) : "",
);
const runtime = useRuntimeModule(() => props.screen.moduleId);
const modeLabels = computed(() => ({
  overlay: t("config.modeOverlay"),
  magic: t("config.modeMagic"),
  vfs: t("config.modeVfs"),
  ignore: t("config.modeIgnore"),
}));
function chooseMode() {
  if (!sysStore.installState) return;
  navigation.open({
    route: "choice",
    title: t("config.moduleDefault"),
    value: draft.default_mode ?? "inherit",
    options: [
      {
        value: "inherit",
        label: t("config.inherit"),
        select: () => {
          draft.default_mode = null;
        },
      },
      ...sysStore.mountModes.map((value) => ({
        value,
        label: modeLabels.value[value],
        select: () => {
          draft.default_mode = value;
        },
      })),
    ],
  });
}
function addPath() {
  navigation.open({
    route: "text",
    title: t("config.addPathRule"),
    value: "",
    placeholder: t("config.pathPlaceholder"),
    requiredMessage: t("wear.pathRequired"),
    save: (value) => {
      const path = value.replace(/^\/+/, "");
      if (!path) return t("wear.pathRequired");
      draft.paths[path] = "overlay";
    },
  });
}
async function save() {
  saving.value = true;
  const ok = await moduleStore.saveModuleRules(props.screen.moduleId, {
    default_mode: draft.default_mode,
    paths: { ...draft.paths },
  });
  saving.value = false;
  uiStore.showToast(t(ok ? "modules.saveSuccess" : "modules.saveFailed"));
}
</script>

<template>
  <WearPage class="hm-module-details" :title="screen.title" back>
    <template v-if="module" #header>
      <WearListItem effect="surface"
        ><ManagerRow
          class="hm-module-header"
          icon="module"
          large-icon
          role="heading"
          aria-level="1"
          :aria-label="screen.title"
          :label="screen.title"
          :detail="`${module.version || '-'} · ${t(module.is_mounted ? 'wear.mounted' : 'wear.notMounted')}`"
      /></WearListItem>
    </template>
    <WearListItem v-if="!module"
      ><WearText>{{ t("modules.empty") }}</WearText></WearListItem
    >
    <template v-if="module">
      <WearListItem
        ><WearListSubHeader>{{
          t("wear.moduleInformation")
        }}</WearListSubHeader></WearListItem
      >
      <WearListItem effect="surface"
        ><ManagerRow
          icon="people"
          :label="t('modules.authorLabel')"
          :detail="module.author || t('modules.unknownLabel')"
      /></WearListItem>
      <WearListItem effect="surface"
        ><ManagerRow icon="file" :label="t('wear.moduleId')" :detail="module.id"
      /></WearListItem>
      <WearListItem v-if="module.description" effect="surface"
        ><ManagerRow
          icon="info"
          :label="t('modules.descriptionLabel')"
          :detail="module.description"
      /></WearListItem>
      <WearListItem v-if="module.blacklisted" effect="surface"
        ><WearAlert>{{ t("modules.blacklistReason") }}</WearAlert></WearListItem
      >
      <WearListItem
        v-if="diagnostic || module.mount_error || module.suggest_ignore"
        effect="surface"
        ><WearAlert tone="error"
          ><span v-if="diagnostic"
            >{{ t(module.is_mounted ? "modules.partialMount" : "modules.skippedMount") }}:
            {{ diagnostic }}</span
          ><span v-if="module.mount_error" class="hm-wear-line">{{
            module.mount_error
          }}</span
          ><span v-if="module.suggest_ignore" class="hm-wear-line">{{
            t("modules.suggestIgnore")
          }}</span></WearAlert
        ></WearListItem
      >
      <WearListItem
        ><WearListSubHeader>{{ t("runtime.title") }}</WearListSubHeader></WearListItem
      >
      <WearListItem effect="surface"
        ><ManagerRow
          icon="status"
          :label="t(runtime.module.value?.active ? 'runtime.active' : 'runtime.inactive')"
          :detail="runtime.working.value ? t('runtime.busy') : t('runtime.description')"
      /></WearListItem>
      <WearListItem v-if="runtime.module.value?.active" effect="surface"
        ><ManagerRow
          icon="refresh"
          tone="variant"
          actionable
          :label="t('runtime.reload')"
          :disabled="runtime.reloadDisabled.value"
          @click="runtime.run('reload')"
      /></WearListItem>
      <WearListItem effect="surface"
        ><ManagerRow
          icon="power"
          tone="variant"
          actionable
          :label="t(runtime.module.value?.active ? 'runtime.unload' : 'runtime.load')"
          :disabled="runtime.disabled.value"
          @click="runtime.run(runtime.module.value?.active ? 'unload' : 'load')"
      /></WearListItem>
      <WearListItem v-if="runtime.reason.value" class="hm-supporting-text"
        ><WearText role="bodySmall">{{ runtime.reason.value }}</WearText></WearListItem
      >
      <WearListItem v-if="runtime.actionError.value" effect="surface"
        ><WearAlert tone="error">{{ runtime.actionError.value }}</WearAlert></WearListItem
      >
      <WearListItem
        ><WearListSubHeader>{{
          t("modules.rulesLabel")
        }}</WearListSubHeader></WearListItem
      >
      <WearListItem effect="surface"
        ><ManagerRow
          icon="tune"
          actionable
          :disabled="saving || !sysStore.installState"
          :label="t('config.moduleDefault')"
          :detail="
            screen.draft.default_mode === null
              ? t('config.inherit')
              : modeLabels[screen.draft.default_mode]
          "
          @click="chooseMode"
      /></WearListItem>
      <CapabilityStatus />
      <WearListItem
        v-for="(mode, path) in screen.draft.paths"
        :key="path"
        effect="surface"
        ><ManagerRow
          icon="file"
          actionable
          :disabled="saving || !sysStore.installState"
          :label="String(path)"
          :detail="modeLabels[mode]"
          @click="
            sysStore.installState &&
            navigation.open({
              route: 'path',
              title: t('config.rulesTitle'),
              path: String(path),
              draft: screen.draft,
            })
          "
      /></WearListItem>
      <WearListItem effect="surface"
        ><ManagerRow
          icon="add"
          actionable
          :disabled="saving"
          :label="t('config.addPathRule')"
          @click="addPath"
      /></WearListItem>
      <WearListItem class="hm-supporting-text"
        ><WearText role="bodySmall">{{ t("config.applyHint") }}</WearText></WearListItem
      >
    </template>
    <template #edge
      ><WearEdgeButton
        :disabled="saving || !module"
        :aria-label="t(saving ? 'common.saving' : 'modules.save')"
        @click="save"
        ><template #icon><ManagerIcon name="save" /></template></WearEdgeButton
    ></template>
  </WearPage>
</template>
