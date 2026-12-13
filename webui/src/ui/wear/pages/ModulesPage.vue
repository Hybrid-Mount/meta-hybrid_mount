<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, onMounted, reactive, ref, watch } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearAlert,
  WearText,
  WearCard,
  WearFilledTonalIconButton,
  WearPullToRefresh,
  WearButton,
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
import ModuleIdentity from "../components/ModuleIdentity.vue";
import WearPage from "../components/WearPage.vue";
import LoadFailurePage from "../components/LoadFailurePage.vue";
import {
  shortModeLabels,
  useWearNavigation,
  type ModuleSearch,
  type WearScreen,
} from "../navigation";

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
const refreshing = ref(false);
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
const filterLabels = {
  active: "modules.filterActive",
  all: "modules.filterAll",
  ...shortModeLabels,
};
const filterLabel = computed(() => t(filterLabels[search.filters.mode]));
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
async function refresh() {
  await runtimeStore.refresh();
  refreshing.value = false;
}
async function clearErrors() {
  const count = await sysStore.clearMountErrors();
  uiStore.showToast(t("modules.clearedCount", { count }));
}
onMounted(() =>
  Promise.all([
    sysStore.ensureStatusLoaded(),
    moduleStore.ensureModulesLoaded(),
    props.screen ? undefined : runtimeStore.loadRuntimeStatus(),
  ]),
);
</script>

<template>
  <LoadFailurePage
    v-if="moduleStore.loadError && !moduleStore.modules.length"
    :title="title"
    :reason="t('wear.modulesUnavailable')"
    :detail="moduleStore.loadError"
    :loading="loading"
    @retry="runtimeStore.refresh"
  />
  <WearPullToRefresh
    v-else
    v-model="refreshing"
    :label="t('common.refresh')"
    :loading-label="t('modules.scanning')"
    :disabled="runtimeStore.busy || loading"
    @refresh="refresh"
  >
    <WearPage
      :title="title"
      :loading="loading && !refreshing"
      :loading-label="t('modules.scanning')"
      :items="filtered"
      :item-key="moduleKey"
    >
      <template #before-items>
        <WearListItem v-if="screen" effect="surface">
          <ManagerRow
            icon="search"
            actionable
            class="hm-search-action"
            :label="search.query"
            @click="editSearch"
          />
        </WearListItem>
        <WearListItem v-else effect="surface">
          <div class="hm-search-form hm-module-tools">
            <WearButton
              variant="tonal"
              :aria-label="
                [
                  t('modules.filterLabel'),
                  filterLabel,
                  t('status.moduleCount', { count: filtered.length }),
                ].join(' ')
              "
              @click="
                navigation.open({
                  route: 'filters',
                  title: t('wear.searchAdvanced'),
                  search,
                })
              "
            >
              <span class="hm-module-filter-label">
                <span>{{ filterLabel }} ({{ filtered.length }})</span>
                <svg viewBox="0 0 8 12" aria-hidden="true" focusable="false">
                  <path d="M0 0 8 6 0 12Z" />
                </svg>
              </span>
            </WearButton>
            <WearFilledTonalIconButton
              :aria-label="t('wear.searchModules')"
              @click="editSearch"
            >
              <template #icon><ManagerIcon name="search" /></template>
            </WearFilledTonalIconButton>
          </div>
        </WearListItem>
        <WearListItem v-if="moduleStore.loadError" effect="surface"
          ><WearAlert tone="error"
            >{{ t("modules.scanError")
            }}<span class="hm-wear-line">{{ moduleStore.loadError }}</span></WearAlert
          ></WearListItem
        >
      </template>
      <template #item="{ item: module }">
        <WearCard
          class="hm-module-card"
          actionable
          :data-mounted="module.is_mounted"
          @click="open(module)"
        >
          <ModuleIdentity :module="module" />
        </WearCard>
      </template>
      <WearListItem v-if="!loading && !moduleStore.loadError && !filtered.length"
        ><div class="hm-search-empty">
          <ManagerIcon :name="screen ? 'searchOff' : 'module'" />
          <WearText role="titleMedium">{{ t("modules.empty") }}</WearText>
        </div>
      </WearListItem>
      <WearListItem v-if="errors && !screen" effect="surface"
        ><ManagerRow
          icon="delete"
          actionable
          :label="t('modules.clearErrors')"
          @click="clearErrors"
      /></WearListItem>
    </WearPage>
  </WearPullToRefresh>
</template>

<style scoped>
.hm-module-filter-label {
  display: flex;
  align-items: center;
  gap: calc(6 * var(--wear-unit));
}

.hm-module-filter-label > svg {
  flex: none;
  inline-size: calc(8 * var(--wear-unit));
  block-size: calc(12 * var(--wear-unit));
  margin-inline-start: auto;
  fill: currentColor;
}
</style>
