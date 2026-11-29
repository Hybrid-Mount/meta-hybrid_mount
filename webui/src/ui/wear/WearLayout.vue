<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref, shallowRef, watch } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearMaterialTheme,
  WearScaffold,
  WearTimeText,
  WearPager,
  WearNavigation,
  WearAlertDialog,
  wearColorRoles,
  type WearColorSchemeInput,
} from "@hanhanawa/wear-m3e-vue";
import "@hanhanawa/wear-m3e-vue/style.css";
import "./wear.css";
import { uiStore } from "../../lib/stores/uiStore";
import { provideWearNavigation, type WearScreen } from "./navigation";
import { useWearHost } from "./host";
import StatusPage from "./pages/StatusPage.vue";
import ConfigPage from "./pages/ConfigPage.vue";
import ModulesPage from "./pages/ModulesPage.vue";
import InfoPage from "./pages/InfoPage.vue";
import DetailScreen from "./pages/DetailScreen.vue";
import ManagerIcon from "./components/ManagerIcon.vue";

const { t, locale } = useI18n();
const navigation = provideWearNavigation(t("common.appName"));
const pageEntries = computed(() =>
  navigation.entries.value.filter((entry) => entry.route !== "confirm"),
);
const confirmation = computed(() => {
  const screen = navigation.screens.get(navigation.entries.value.at(-1)!.id)!;
  return screen.route === "confirm" ? screen : undefined;
});
const dialogContent = shallowRef<Extract<WearScreen, { route: "confirm" }>>();
watch(confirmation, (screen) => {
  if (screen) dialogContent.value = screen;
});
function confirm() {
  if (!confirmation.value || navigation.pending.value) return;
  navigation.back();
  confirmation.value.confirm();
}
const host = useWearHost();
const backStyle = computed(() => ({
  "--hm-back-progress": host.backProgress.value ?? 0,
  "--hm-back-direction": host.backDirection.value,
}));
const page = ref(0);
const pages = computed(() =>
  ["status", "config", "modules", "info"].map((id) => ({ id, label: t(`tabs.${id}`) })),
);
const labels = computed(() => ({
  previous: t("wear.previous"),
  next: t("wear.next"),
  position: (index: number, count: number, label: string) =>
    t("wear.pagePosition", { index, count, label }),
}));
const direction = computed(() =>
  /^(ar|fa|he|ur)(-|$)/.test(locale.value) ? "rtl" : "ltr",
);
const colors = ref<WearColorSchemeInput>({});
const toast = ref("");
let toastTimer = 0;
const colorLink = document.querySelector('link[data-manager-colors="true"]');

function readColors() {
  const style = getComputedStyle(document.documentElement);
  colors.value = Object.fromEntries(
    wearColorRoles
      .map((role) => [
        role,
        style.getPropertyValue(`--wear-manager-${role}`).trim() ||
          style.getPropertyValue(`--${role}`).trim(),
      ])
      .filter(([, value]) => value),
  );
}

onMounted(() => {
  document.documentElement.classList.add("wear-active");
  readColors();
  colorLink?.addEventListener("load", readColors);
  if (!import.meta.env.DEV) return;
  uiStore.setToastHandler((message) => {
    toast.value = message;
    window.clearTimeout(toastTimer);
    toastTimer = window.setTimeout(() => (toast.value = ""), 2600);
  });
});

onBeforeUnmount(() => {
  document.documentElement.classList.remove("wear-active");
  colorLink?.removeEventListener("load", readColors);
  if (!import.meta.env.DEV) return;
  window.clearTimeout(toastTimer);
  uiStore.setToastHandler();
});
</script>

<template>
  <WearMaterialTheme
    :colors="colors"
    font-family="system-ui, -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif"
  >
    <WearScaffold
      class="hm-manager-app"
      :host-scale="host.state.value.scale"
      :round="host.state.value.round"
      :dir="direction"
    >
      <template #time
        ><WearTimeText
          :locale="locale"
          :hour-cycle="host.state.value.hourCycle"
          :arc="host.state.value.round"
          scroll-away
      /></template>
      <WearNavigation
        :data-native-backing="!confirmation && host.backProgress.value !== null"
        :data-native-back-completed="host.backCompleted.value"
        :style="backStyle"
        :model-value="pageEntries"
        :back-label="t('wear.back')"
        :swipe-enabled="!host.nativeBack"
        :show-back-button="false"
        @update:model-value="navigation.back"
      >
        <template #main>
          <WearPager
            v-model="page"
            :pages="pages"
            :labels="labels"
            :label="t('common.appName')"
            :dir="direction"
          >
            <template #status><StatusPage /></template>
            <template #config><ConfigPage /></template>
            <template #modules><ModulesPage /></template>
            <template #info><InfoPage /></template>
          </WearPager>
        </template>
        <template #default="{ entry }"
          ><DetailScreen :screen="navigation.screens.get(entry.id)!"
        /></template>
      </WearNavigation>
      <WearAlertDialog
        class="hm-confirm-dialog"
        role="alertdialog"
        aria-modal="true"
        :data-native-backing="host.backProgress.value !== null"
        :data-native-back-completed="host.backCompleted.value"
        :style="backStyle"
        :model-value="!!confirmation"
        :title="dialogContent?.title"
        :confirm-label="dialogContent?.confirmLabel"
        :cancel-label="t('common.cancel')"
        :confirm-disabled="navigation.pending.value"
        @confirm="confirm"
        @cancel="navigation.back"
      >
        <template #icon><ManagerIcon name="warning" /></template>
        {{ dialogContent?.body }}
      </WearAlertDialog>
      <div v-if="toast" class="hm-wear-toast" role="status">{{ toast }}</div>
    </WearScaffold>
  </WearMaterialTheme>
</template>
