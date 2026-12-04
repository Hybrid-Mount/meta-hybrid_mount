<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, onMounted, reactive, watch } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearAlert,
  WearText,
  WearEdgeButton,
} from "@hanhanawa/wear-m3e-vue";
import { moduleStore } from "../../../lib/stores/moduleStore";
import { sysStore } from "../../../lib/stores/sysStore";
import { runtimeStore } from "../../../lib/stores/runtimeStore";
import { uiStore } from "../../../lib/stores/uiStore";
import { matchesModuleFilter } from "../../../lib/moduleFilter";
import { moduleDiagnosticSummary } from "../../../lib/mountDiagnostics";
import type { Module, ModuleRule } from "../../../lib/types";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import ManagerText from "../components/ManagerText.vue";
import WearPage from "../components/WearPage.vue";
import LoadFailurePage from "../components/LoadFailurePage.vue";
import { useWearNavigation, type ModuleSearch, type WearScreen } from "../navigation";

const props = defineProps<{
  screen?: Extract<WearScreen, { route: "search-results" }>;
}>();
const { t } = useI18n();
const navigation = useWearNavigation();
const search =
  props.screen?.search ??
  reactive<ModuleSearch>({ query: "", filters: { mode: "active" } });
const title = computed(() => t(props.screen ? "wear.searchModules" : "tabs.modules"));
const drafts = reactive<Record<string, { rule: ModuleRule; saved: ModuleRule }>>({});
const loading = computed(() => moduleStore.loading || runtimeStore.loading);
watch(
  () => moduleStore.modules.map((module) => ({ id: module.id, rules: module.rules })),
  (modules) => {
    for (const module of modules) {
      const draft = drafts[module.id];
      if (!draft) continue;
      const unchanged =
        draft.rule.default_mode === draft.saved.default_mode &&
        Object.keys(draft.rule.paths).length === Object.keys(draft.saved.paths).length &&
        Object.entries(draft.rule.paths).every(
          ([path, mode]) => draft.saved.paths[path] === mode,
        );
      if (unchanged) {
        draft.rule.default_mode = module.rules.default_mode;
        draft.rule.paths = { ...module.rules.paths };
      }
      draft.saved = {
        default_mode: module.rules.default_mode,
        paths: { ...module.rules.paths },
      };
    }
  },
);
const filtered = computed(() =>
  moduleStore.modules.filter(
    (module) =>
      matchesModuleFilter(module, search.filters.mode) &&
      [module.name, module.id, module.author].some((value) =>
        value.toLowerCase().includes(props.screen ? search.query.toLowerCase() : ""),
      ),
  ),
);
const errors = computed(
  () =>
    moduleStore.modules.filter(
      (module) => module.mount_error || moduleDiagnosticSummary(module),
    ).length,
);
const modeLabels = computed(() => ({
  overlay: t("config.modeOverlay"),
  magic: t("config.modeMagic"),
  vfs: t("config.modeVfs"),
  ignore: t("config.modeIgnore"),
}));
const filterLabel = computed(() => {
  if (search.filters.mode === "active") return t("modules.filterActive");
  if (search.filters.mode === "all") return t("modules.filterAll");
  return modeLabels.value[search.filters.mode];
});
const moduleKey = (module: Module) => module.id;
function open(module: Module) {
  if (props.screen) {
    props.screen.openModule(module);
    return;
  }
  drafts[module.id] ??= {
    rule: { default_mode: module.rules.default_mode, paths: { ...module.rules.paths } },
    saved: { default_mode: module.rules.default_mode, paths: { ...module.rules.paths } },
  };
  navigation.open({
    route: "module",
    title: module.name || module.id,
    moduleId: module.id,
    draft: drafts[module.id].rule,
  });
}
function editSearch() {
  navigation.open({
    route: "search",
    title: t("wear.searchModules"),
    search,
    openModule: props.screen?.openModule ?? open,
  });
}
async function clearErrors() {
  const count = await sysStore.clearMountErrors();
  uiStore.showToast(t("modules.clearedCount", { count }));
}
onMounted(() =>
  Promise.all([
    sysStore.ensureStatusLoaded(),
    moduleStore.ensureModulesLoaded(),
    runtimeStore.loadRuntimeStatus(),
  ]),
);
</script>

<template>
  <LoadFailurePage
    v-if="moduleStore.loadError && !moduleStore.modules.length"
    :title="title"
    :back="!!screen"
    :reason="t('wear.modulesUnavailable')"
    :detail="moduleStore.loadError"
    :loading="loading"
    @retry="runtimeStore.refresh"
  />
  <WearPage
    v-else
    :title="title"
    :back="!!screen"
    :loading="loading"
    :loading-label="t('modules.scanning')"
    :items="filtered"
    :item-key="moduleKey"
  >
    <template #before-items>
      <WearListItem effect="surface"
        ><ManagerRow
          icon="search"
          actionable
          :class="{ 'hm-search-action': !!screen }"
          :label="screen ? search.query : t('wear.searchModules')"
          :detail="
            screen
              ? undefined
              : [filterLabel, t('status.moduleCount', { count: filtered.length })].join(
                  ' · ',
                )
          "
          :aria-label="screen ? search.query : t('wear.searchModules')"
          @click="editSearch"
      /></WearListItem>
      <WearListItem v-if="moduleStore.loadError" effect="surface"
        ><WearAlert tone="error"
          >{{ t("modules.scanError")
          }}<span class="hm-wear-line">{{ moduleStore.loadError }}</span></WearAlert
        ></WearListItem
      >
    </template>
    <template #item="{ item: module }">
      <ManagerRow
        icon="module"
        large-icon
        actionable
        :data-mounted="module.is_mounted"
        :tone="module.is_mounted ? 'variant' : 'tonal'"
        :label="module.name || module.id"
        @click="open(module)"
      >
        <template #detail>
          <ManagerText
            :class="{
              'hm-wear-error': module.mount_error || moduleDiagnosticSummary(module),
            }"
            :text="
              [
                ...(module.blacklisted || module.mode !== 'vfs' || sysStore.vfsSupported
                  ? [
                      module.blacklisted
                        ? t('modules.blacklisted')
                        : modeLabels[module.mode],
                    ]
                  : []),
                t(module.is_mounted ? 'wear.mounted' : 'wear.notMounted'),
                ...(module.mount_error || moduleDiagnosticSummary(module)
                  ? [t('modules.mountError')]
                  : []),
              ].join(' · ')
            "
          />
        </template>
      </ManagerRow>
    </template>
    <WearListItem v-if="!loading && !moduleStore.loadError && !filtered.length"
      ><div v-if="screen" class="hm-search-empty">
        <ManagerIcon name="searchOff" />
        <WearText role="titleMedium">{{ t("modules.empty") }}</WearText>
      </div>
      <WearText v-else>{{ t("modules.empty") }}</WearText></WearListItem
    >
    <WearListItem v-if="errors && !screen" effect="surface"
      ><ManagerRow
        icon="delete"
        actionable
        :label="t('modules.clearErrors')"
        @click="clearErrors"
    /></WearListItem>
    <template #edge>
      <WearEdgeButton v-if="screen" :aria-label="t('wear.back')" @click="navigation.back">
        <template #icon><ManagerIcon name="back" /></template>
      </WearEdgeButton>
      <WearEdgeButton
        v-else
        :disabled="runtimeStore.busy || runtimeStore.loading"
        :aria-label="t('common.refresh')"
        @click="runtimeStore.refresh"
        ><template #icon><ManagerIcon name="refresh" /></template></WearEdgeButton
    ></template>
  </WearPage>
</template>
