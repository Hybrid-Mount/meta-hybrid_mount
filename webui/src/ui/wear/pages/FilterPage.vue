<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed } from "vue";
import { useI18n } from "vue-i18n";
import { WearListItem, WearRadioGroup, WearRadioButton } from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import type { ModuleFilter } from "../../../lib/moduleFilter";
import ManagerText from "../components/ManagerText.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import type { ManagerIconName } from "../icons";
import WearPage from "../components/WearPage.vue";
import type { WearScreen } from "../navigation";

const props = defineProps<{ screen: Extract<WearScreen, { route: "filters" }> }>();
const { t } = useI18n();
const filters = props.screen.search.filters;
const options = computed<{ value: ModuleFilter; label: string; icon: ManagerIconName }[]>(
  () => [
    { value: "active", label: t("modules.filterActive"), icon: "status" },
    { value: "all", label: t("modules.filterAll"), icon: "module" },
    ...sysStore.mountModes.map((value) => ({
      value,
      icon: (
        { overlay: "storage", magic: "folder", vfs: "memory", ignore: "close" } as const
      )[value],
      label: t(
        {
          overlay: "config.modeOverlay",
          magic: "config.modeMagic",
          vfs: "config.modeVfs",
          ignore: "config.modeIgnore",
        }[value],
      ),
    })),
  ],
);
</script>

<template>
  <WearRadioGroup
    class="hm-wear-fill"
    :label="t('modules.filterLabel')"
    :model-value="screen.search.filters.mode"
  >
    <WearPage :title="screen.title" back>
      <WearListItem v-for="option in options" :key="option.value" effect="content"
        ><WearRadioButton :value="option.value" @change="filters.mode = option.value"
          ><template #icon><ManagerIcon :name="option.icon" /></template
          ><ManagerText :text="option.label" /></WearRadioButton
      ></WearListItem>
    </WearPage>
  </WearRadioGroup>
</template>
