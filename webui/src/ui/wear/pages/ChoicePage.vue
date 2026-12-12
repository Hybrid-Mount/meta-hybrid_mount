<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { ref } from "vue";
import { WearRadioGroup, WearRadioButton, WearListItem } from "@hanhanawa/wear-m3e-vue";
import WearPage from "../components/WearPage.vue";
import { useWearNavigation, type WearScreen } from "../navigation";

const props = defineProps<{ screen: Extract<WearScreen, { route: "choice" }> }>();
const selected = ref<string | number | undefined>(props.screen.value);
const navigation = useWearNavigation();
function choose(value: string | number | undefined) {
  const option = props.screen.options.find((option) => option.value === value);
  if (!option) return;
  option.select();
  selected.value = option.value;
  navigation.rememberFormValue(option.value);
  navigation.back();
}
</script>

<template>
  <WearRadioGroup
    class="hm-wear-fill"
    :label="screen.title"
    :model-value="selected"
    @update:model-value="choose"
  >
    <WearPage :title="screen.title">
      <WearListItem v-for="option in screen.options" :key="option.value" effect="content"
        ><WearRadioButton :value="option.value">{{
          option.label
        }}</WearRadioButton></WearListItem
      >
      <WearListItem v-if="screen.hint" class="hm-supporting-text">{{
        screen.hint
      }}</WearListItem>
    </WearPage>
  </WearRadioGroup>
</template>
