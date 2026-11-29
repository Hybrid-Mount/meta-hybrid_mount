<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { computed } from "vue";
import { useI18n } from "vue-i18n";
import { WearListItem, WearSwitchButton } from "@hanhanawa/wear-m3e-vue";
import { configStore } from "../../../lib/stores/configStore";
import type { AppConfig } from "../../../lib/types";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import ManagerText from "../components/ManagerText.vue";
import WearPage from "../components/WearPage.vue";
import { useWearNavigation } from "../navigation";

const { t } = useI18n();
const navigation = useWearNavigation();
const busy = computed(() => configStore.loading || configStore.saving);
function update(patch: Partial<AppConfig>) {
  configStore.setConfig({ ...configStore.config, ...patch });
}
function overlay() {
  const values = configStore.config.tmpfs_xattr_supported
    ? (["tmpfs", "ext4"] as const)
    : (["ext4"] as const);
  navigation.open({
    route: "choice",
    title: t("config.overlayMode"),
    value: configStore.config.overlay_mode,
    options: values.map((value) => ({
      value,
      label: t(value === "tmpfs" ? "config.overlayTmpfs" : "config.overlayExt4"),
      select: () => update({ overlay_mode: value }),
    })),
  });
}
function directory() {
  navigation.open({
    route: "text",
    title: t("config.moduledir"),
    value: configStore.config.moduledir,
    save: (value) => update({ moduledir: value }),
  });
}
</script>

<template>
  <WearPage :title="t('wear.mountSettings')" back>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="folder"
        actionable
        :disabled="busy || !configStore.hasLoaded"
        :label="t('config.moduledir')"
        :detail="configStore.config.moduledir"
        @click="directory"
    /></WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="storage"
        actionable
        :disabled="busy || !configStore.hasLoaded"
        :label="t('config.overlayMode')"
        :detail="
          t(
            configStore.config.overlay_mode === 'tmpfs'
              ? 'config.overlayTmpfs'
              : 'config.overlayExt4',
          )
        "
        @click="overlay"
    /></WearListItem>
    <WearListItem effect="content"
      ><WearSwitchButton
        :disabled="busy || !configStore.hasLoaded"
        :model-value="configStore.config.disable_umount"
        @update:model-value="update({ disable_umount: $event })"
        ><template #icon><ManagerIcon name="security" /></template>
        <ManagerText :text="t('config.disableUmount')" />
        <template #detail
          ><ManagerText :text="t('config.disableUmountDesc')" :lines="2"
        /></template> </WearSwitchButton
    ></WearListItem>
  </WearPage>
</template>
