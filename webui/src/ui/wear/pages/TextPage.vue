<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { ref, useId } from "vue";
import { useI18n } from "vue-i18n";
import { WearListItem, WearEdgeButton, WearAlert } from "@hanhanawa/wear-m3e-vue";
import WearPage from "../components/WearPage.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import { useWearNavigation, type WearScreen } from "../navigation";

const props = defineProps<{ screen: Extract<WearScreen, { route: "text" }> }>();
const { t } = useI18n();
const navigation = useWearNavigation();
const value = ref(props.screen.value);
const error = ref("");
const form = useId();
function save() {
  const committed = value.value.trim();
  error.value =
    !committed && props.screen.required !== false
      ? (props.screen.requiredMessage ?? t("wear.fieldRequired"))
      : (props.screen.save(committed) ?? "");
  if (error.value) return;
  navigation.rememberFormValue(committed);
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
  <WearPage :title="screen.title" back>
    <WearListItem effect="none">
      <form :id="form" novalidate @submit.prevent="save">
        <textarea
          :value="value"
          class="hm-wear-input hm-text-input"
          rows="2"
          :aria-label="screen.title"
          :placeholder="screen.placeholder"
          :required="screen.required !== false"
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
    <template #edge
      ><WearEdgeButton type="submit" :form="form" :aria-label="t('wear.confirm')"
        ><template #icon><ManagerIcon name="check" /></template></WearEdgeButton
    ></template>
  </WearPage>
</template>
