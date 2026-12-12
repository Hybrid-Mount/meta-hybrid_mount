<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { reactive } from "vue";
import { useI18n } from "vue-i18n";
import { WearEdgeButton, WearListItem } from "@hanhanawa/wear-m3e-vue";
import ManagerRow from "../components/ManagerRow.vue";
import WearPage from "../components/WearPage.vue";
import { modeLabels, useWearNavigation, type WearScreen } from "../navigation";

defineProps<{ screen: Extract<WearScreen, { route: "paths" }> }>();
const { t } = useI18n();
const navigation = useWearNavigation();
</script>

<template>
  <WearPage :title="screen.title">
    <WearListItem
      v-if="!Object.keys(screen.draft.paths).length"
      class="hm-supporting-text"
    >
      {{ t("config.moduleDefault") }} ·
      {{
        screen.draft.default_mode
          ? t(modeLabels[screen.draft.default_mode])
          : t("config.inherit")
      }}
    </WearListItem>
    <WearListItem v-for="(mode, path) in screen.draft.paths" :key="path" effect="surface">
      <ManagerRow
        icon="file"
        class="hm-path-row"
        actionable
        :label="String(path)"
        :detail="t(modeLabels[mode])"
        @click="
          navigation.open({
            route: 'path',
            title: screen.title,
            path: String(path),
            draft: screen.draft,
          })
        "
      />
    </WearListItem>
    <template #edge>
      <WearEdgeButton
        @click="
          navigation.open({
            route: 'add-path',
            value: '',
            form: reactive({ mode: 'overlay' }),
            title: t('config.addPathRule'),
            draft: screen.draft,
          })
        "
      >
        {{ t("config.addPathRule") }}
      </WearEdgeButton>
    </template>
  </WearPage>
</template>
