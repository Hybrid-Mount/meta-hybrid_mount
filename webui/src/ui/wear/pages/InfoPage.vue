<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { onMounted } from "vue";
import { useI18n } from "vue-i18n";
import { WearListItem, WearText } from "@hanhanawa/wear-m3e-vue";
import { sysStore } from "../../../lib/stores/sysStore";
import { API } from "../../../lib/api";
import { REPOSITORY_URL, TELEGRAM_URL } from "../../../lib/constants";
import DynamicLogo from "../../../components/DynamicLogo.vue";
import ManagerRow from "../components/ManagerRow.vue";
import WearPage from "../components/WearPage.vue";
import { useWearNavigation } from "../navigation";

const { t } = useI18n();
const navigation = useWearNavigation();
onMounted(sysStore.ensureStatusLoaded);
</script>

<template>
  <WearPage class="hm-info-screen" :title="t('tabs.info')">
    <WearListItem
      ><div class="hm-brand-mark">
        <div class="hm-brand-logo"><DynamicLogo /></div></div
    ></WearListItem>
    <WearListItem
      ><div class="hm-brand-header">
        <WearText as="strong" role="titleLarge">{{ t("common.appName") }}</WearText>
        <WearText class="hm-brand-version" role="titleSmall"
          >v{{ sysStore.version }}</WearText
        >
        <WearText class="hm-brand-device" role="labelSmall">{{
          sysStore.device.model
        }}</WearText>
      </div></WearListItem
    >
    <WearListItem class="hm-group-start" effect="surface"
      ><ManagerRow
        icon="link"
        actionable
        :label="t('info.projectLink')"
        detail="GitHub"
        @click="API.openLink(REPOSITORY_URL)"
    /></WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="people"
        actionable
        :label="t('wear.telegram')"
        :detail="t('common.appName')"
        @click="API.openLink(TELEGRAM_URL)"
    /></WearListItem>
    <WearListItem effect="surface"
      ><ManagerRow
        icon="people"
        actionable
        :label="t('info.contributors')"
        @click="
          navigation.open({ route: 'contributors', title: t('info.contributors') })
        "
    /></WearListItem>
    <WearListItem class="hm-group-start" effect="surface"
      ><ManagerRow
        icon="status"
        actionable
        :label="t('info.installTitle')"
        :detail="t('wear.installSummary')"
        @click="
          navigation.open({ route: 'install-status', title: t('info.installTitle') })
        "
    /></WearListItem>
    <WearListItem class="hm-supporting-text"
      ><WearText role="bodySmall"
        >{{ t("info.license") }}: GPL-3.0-only / Apache-2.0</WearText
      ></WearListItem
    >
  </WearPage>
</template>
