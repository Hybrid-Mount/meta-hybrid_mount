<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { ref, useId } from "vue";
import { useI18n } from "vue-i18n";
import { WearListItem, WearEdgeButton, WearAlert } from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import type { MountMode } from "../../../lib/types";
import ManagerRow from "../components/ManagerRow.vue";
import WearPage from "../components/WearPage.vue";
import { modeLabels, useWearNavigation, type WearScreen } from "../navigation";

const props = defineProps<{
  screen: Extract<WearScreen, { route: "add-path" }>;
}>();
const { t } = useI18n();
const navigation = useWearNavigation();
const draft = props.screen.draft;
const value = ref(props.screen.value);
const mode = ref<MountMode>(draft.paths[props.screen.value] ?? "overlay");

function chooseMode() {
  navigation.open({
    route: "choice",
    title: t("config.mode"),
    value: mode.value,
    options: sysStore.mountModes.map((value) => ({
      value,
      label: t(modeLabels[value]),
      select: () => {
        mode.value = value;
      },
    })),
  });
}
const error = ref("");
const form = useId();
function save() {
  const path = value.value.trim().replace(/^\/+/, "");
  if (!path) {
    error.value = t("wear.pathRequired");
    return;
  }
  draft.paths[path] = mode.value;
  navigation.rememberFormValue(path);
  navigation.back();
}
function edit(event: Event) {
  const input = event.target as HTMLTextAreaElement;
  value.value = input.value.replace(/[\r\n]/g, "");
  input.value = value.value;
}
function submit(event: KeyboardEvent) {
  if (event.isComposing) return;
  event.preventDefault();
  (event.currentTarget as HTMLTextAreaElement).form!.requestSubmit();
}
</script>

<template>
  <WearPage :title="screen.title">
    <WearListItem effect="none">
      <form :id="form" novalidate @submit.prevent="save">
        <textarea
          :value="value"
          class="hm-wear-input hm-text-input"
          rows="2"
          :aria-label="screen.title"
          :placeholder="t('config.pathPlaceholder')"
          required
          :aria-invalid="!!error"
          :aria-describedby="error ? `${form}-error` : undefined"
          autocomplete="off"
          autocapitalize="off"
          spellcheck="false"
          enterkeyhint="done"
          @input="edit"
          @keydown.enter="submit"
        />
      </form>
    </WearListItem>
    <WearListItem v-if="error" effect="surface"
      ><WearAlert :id="`${form}-error`" tone="error" role="alert">{{
        error
      }}</WearAlert></WearListItem
    >
    <WearListItem effect="surface">
      <ManagerRow
        actionable
        icon="tune"
        :label="t('config.mode')"
        :detail="t(modeLabels[mode])"
        @click="chooseMode"
      />
    </WearListItem>
    <template #edge
      ><WearEdgeButton type="submit" :form="form">{{
        t("config.addPathRule")
      }}</WearEdgeButton></template
    >
  </WearPage>
</template>
