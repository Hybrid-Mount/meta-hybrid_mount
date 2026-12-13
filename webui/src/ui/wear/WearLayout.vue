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
  WearCurvedText,
  useLogicalSize,
  segmentPath,
  wearColorRoles,
  wearTypeScale,
  type WearColorSchemeInput,
} from "@hanhanawa/wear-m3e-vue";
import "@fontsource-variable/roboto-flex";
import fontLicense from "@fontsource-variable/roboto-flex/LICENSE?url";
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
const page = ref(0);
watch([page, () => navigation.entries.value.at(-1)?.id], host.resetRotaryTarget, {
  flush: "sync",
});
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
const toastRoot = ref<HTMLElement>();
const toastMeasure = ref<SVGTextElement>();
const toastSize = useLogicalSize(toastRoot);
const toastDiameter = computed(() =>
  Math.min(toastSize.width.value, toastSize.height.value),
);
const toastLines = ref<{ text: string; radius: number; width: number }[]>([]);
const toastBackground = computed(() => {
  const radius = toastDiameter.value / 2 - 21 - (toastLines.value.length - 1) * 10;
  const sweep =
    Math.max(0, ...toastLines.value.map((line) => line.width / line.radius)) *
    (180 / Math.PI);
  return segmentPath(
    { kind: "arc", startAngle: 90 - sweep / 2, sweep },
    [toastDiameter.value / 2, toastDiameter.value / 2],
    radius,
  );
});
let toastTimer = 0;
const colorLink = document.querySelector('link[data-manager-colors="true"]');

function layoutToast() {
  if (!toastMeasure.value || !toastDiameter.value) return;
  const measure = (text: string) => {
    toastMeasure.value!.textContent = text;
    return toastMeasure.value!.getComputedTextLength();
  };
  const outerRadius = toastDiameter.value / 2 - 16;
  const maxSweep = (160 * Math.PI) / 180;
  const radii =
    measure(toast.value) <= outerRadius * maxSweep
      ? [outerRadius]
      : [outerRadius - 20, outerRadius];
  const segmenter = new Intl.Segmenter(locale.value, { granularity: "grapheme" });
  let remaining = toast.value.trim();
  toastLines.value = radii.map((radius, index) => {
    const characters = Array.from(segmenter.segment(remaining), (part) => part.segment);
    const suffix =
      index === radii.length - 1 && measure(remaining) > radius * maxSweep ? "…" : "";
    const overflow = characters.findIndex(
      (_, end) =>
        measure(characters.slice(0, end + 1).join("") + suffix) > radius * maxSweep,
    );
    const end = overflow < 0 ? characters.length : overflow;
    const wordEnd = characters
      .slice(0, end)
      .reduce((last, character, index) => (/\s/u.test(character) ? index : last), 0);
    const count =
      index === 0 && radii.length > 1 && wordEnd > end * (2 / 3) ? wordEnd : end;
    const text = characters.slice(0, count).join("").trimEnd() + suffix;
    remaining = characters.slice(count).join("").trimStart();
    return { text, radius, width: measure(text) };
  });
}

watch([toast, toastDiameter, locale], layoutToast, { flush: "post" });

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
  void document.fonts.ready.then(layoutToast);
  uiStore.setToastHandler((message) => {
    toast.value = message;
    window.clearTimeout(toastTimer);
    toastTimer = window.setTimeout(() => (toast.value = ""), 4000);
  });
});

onBeforeUnmount(() => {
  document.documentElement.classList.remove("wear-active");
  colorLink?.removeEventListener("load", readColors);
  window.clearTimeout(toastTimer);
  uiStore.setToastHandler();
});
</script>

<template>
  <Teleport to="head"><link rel="license" :href="fontLicense" /></Teleport>
  <WearMaterialTheme
    :colors="colors"
    font-family="'Roboto Flex Variable', 'Noto Sans SC', 'Noto Sans CJK SC', system-ui, sans-serif"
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
        :data-tone="dialogContent?.tone"
        role="alertdialog"
        aria-modal="true"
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
      <Transition name="hm-toast">
        <div
          v-if="toast"
          ref="toastRoot"
          class="hm-wear-toast"
          role="status"
          aria-atomic="true"
          :aria-label="toast"
        >
          <svg
            class="hm-toast-surface"
            :viewBox="`0 0 ${toastDiameter} ${toastDiameter}`"
            aria-hidden="true"
            focusable="false"
          >
            <path
              :d="toastBackground ?? undefined"
              :stroke-width="28 + (toastLines.length - 1) * 20"
            />
            <text
              ref="toastMeasure"
              class="hm-toast-measure"
              :font-size="wearTypeScale.arcSmall.size"
              :font-weight="wearTypeScale.arcSmall.weight"
              :letter-spacing="wearTypeScale.arcSmall.trackingBottom"
            />
          </svg>
          <WearCurvedText
            v-for="(line, index) in toastLines"
            :key="index"
            :text="line.text"
            :radius="line.radius"
            position="bottom"
            size="small"
            aria-hidden="true"
          />
        </div>
      </Transition>
    </WearScaffold>
  </WearMaterialTheme>
</template>
