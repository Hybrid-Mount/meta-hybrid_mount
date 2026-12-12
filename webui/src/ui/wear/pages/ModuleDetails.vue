<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, ref } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearAlert,
  WearButton,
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
import ModuleIdentity from "../components/ModuleIdentity.vue";
import WearPage from "../components/WearPage.vue";
import CapabilityStatus from "../components/CapabilityStatus.vue";
import { modeLabels, useWearNavigation, type WearScreen } from "../navigation";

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
        label: t(modeLabels[value]),
        select: () => {
          draft.default_mode = value;
        },
      })),
    ],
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
  <WearPage class="hm-module-details" :title="screen.title" hide-heading>
    <WearListItem v-if="!module"
      ><WearText>{{ t("modules.empty") }}</WearText></WearListItem
    >
    <template v-if="module">
      <WearListItem>
        <div class="hm-panel" role="heading" aria-level="1" :aria-label="screen.title">
          <ModuleIdentity :module="module" detail />
        </div>
      </WearListItem>
      <WearListItem effect="none">
        <section class="hm-panel hm-runtime">
          <div class="hm-card-pair">
            <strong>{{ t("runtime.title") }}</strong>
            <span class="hm-badge" :data-active="!!runtime.module.value?.active">{{
              t(runtime.module.value?.active ? "runtime.active" : "runtime.inactive")
            }}</span>
          </div>
          <p>
            {{ runtime.working.value ? t("runtime.busy") : t("runtime.description") }}
          </p>
          <div class="hm-runtime-actions">
            <WearButton
              compact
              v-if="runtime.module.value?.active"
              :disabled="runtime.reloadDisabled.value"
              @click="runtime.run('reload')"
              >{{ t("runtime.reload") }}</WearButton
            >
            <WearButton
              compact
              :variant="runtime.module.value?.active ? 'tonal' : 'filled'"
              :disabled="runtime.disabled.value"
              @click="runtime.run(runtime.module.value?.active ? 'unload' : 'load')"
            >
              {{ t(runtime.module.value?.active ? "runtime.unload" : "runtime.load") }}
            </WearButton>
          </div>
        </section>
      </WearListItem>
      <WearListItem v-if="runtime.reason.value" class="hm-supporting-text"
        ><WearText role="bodySmall">{{ runtime.reason.value }}</WearText></WearListItem
      >
      <WearListItem v-if="runtime.actionError.value" effect="surface"
        ><WearAlert tone="error">{{ runtime.actionError.value }}</WearAlert></WearListItem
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
              : t(modeLabels[screen.draft.default_mode])
          "
          @click="chooseMode"
      /></WearListItem>
      <CapabilityStatus />
      <WearListItem effect="surface">
        <ManagerRow
          icon="file"
          actionable
          :disabled="saving || !sysStore.installState"
          :label="t('config.rulesTitle')"
          :detail="String(Object.keys(draft.paths).length)"
          @click="
            navigation.open({ route: 'paths', title: t('config.rulesTitle'), draft })
          "
        />
      </WearListItem>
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
      <WearListItem v-if="module.description" effect="surface">
        <ManagerRow
          icon="info"
          :label="t('modules.descriptionLabel')"
          :detail="module.description"
        />
      </WearListItem>
      <WearListItem class="hm-supporting-text"
        ><WearText role="bodySmall">{{ t("config.applyHint") }}</WearText></WearListItem
      >
    </template>
    <template v-if="module" #edge
      ><WearEdgeButton
        :disabled="saving"
        :aria-label="t(saving ? 'common.saving' : 'modules.save')"
        @click="save"
        >{{ t(saving ? "common.saving" : "modules.save") }}</WearEdgeButton
      ></template
    >
  </WearPage>
</template>
