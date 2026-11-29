<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearRadioGroup,
  WearRadioButton,
  WearText,
} from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import ManagerRow from "../components/ManagerRow.vue";
import WearPage from "../components/WearPage.vue";
import { useWearNavigation, type WearScreen } from "../navigation";

const props = defineProps<{ screen: Extract<WearScreen, { route: "path" }> }>();
const { t } = useI18n();
const draft = props.screen.draft;
const navigation = useWearNavigation();
function remove() {
  delete draft.paths[props.screen.path];
  navigation.back();
}
</script>

<template>
  <WearRadioGroup
    class="hm-wear-fill"
    :label="screen.title"
    :model-value="screen.draft.paths[screen.path]"
  >
    <WearPage :title="screen.title" back>
      <WearListItem
        ><WearText>{{ screen.path }}</WearText></WearListItem
      >
      <WearListItem v-for="mode in sysStore.mountModes" :key="mode" effect="content"
        ><WearRadioButton :value="mode" @change="draft.paths[screen.path] = mode">{{
          t(
            {
              overlay: "config.modeOverlay",
              magic: "config.modeMagic",
              vfs: "config.modeVfs",
              ignore: "config.modeIgnore",
            }[mode],
          )
        }}</WearRadioButton></WearListItem
      >
      <WearListItem effect="surface"
        ><ManagerRow
          icon="delete"
          actionable
          :label="t('modules.removePath')"
          @click="remove"
      /></WearListItem>
    </WearPage>
  </WearRadioGroup>
</template>
