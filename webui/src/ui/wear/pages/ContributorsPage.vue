<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { onMounted, ref } from "vue";
import { useI18n } from "vue-i18n";
import { WearListItem } from "@hanhanawa/wear-m3e-vue";
import {
  loadGitHubContributors,
  type GitHubContributor,
} from "../../../lib/contributors";
import { API } from "../../../lib/api";
import ManagerText from "../components/ManagerText.vue";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import WearPage from "../components/WearPage.vue";
import LoadFailurePage from "../components/LoadFailurePage.vue";

const { t } = useI18n();
const contributors = ref<GitHubContributor[]>([]);
const failedAvatars = ref(new Set<string>());
const loading = ref(false);
const failed = ref(false);
async function load() {
  loading.value = true;
  try {
    contributors.value = await loadGitHubContributors();
    failed.value = false;
  } catch {
    failed.value = true;
  } finally {
    loading.value = false;
  }
}
onMounted(load);
</script>

<template>
  <LoadFailurePage
    v-if="failed"
    :title="t('info.contributors')"
    :reason="t('wear.contributorsUnavailable')"
    :loading="loading"
    @retry="load"
  />
  <WearPage
    class="hm-info-screen"
    v-else
    :title="t('info.contributors')"
    :loading="loading"
    :loading-label="t('info.loading')"
  >
    <WearListItem
      v-for="contributor in contributors"
      :key="contributor.login"
      effect="surface"
      ><ManagerRow
        class="hm-contributor-row"
        icon="people"
        actionable
        :label="contributor.name || contributor.login"
        @click="API.openLink(contributor.html_url)"
      >
        <template #detail>
          <ManagerText
            :text="
              contributor.bio ||
              (contributor.name ? '@' + contributor.login : t('info.noBio'))
            "
          />
        </template>
        <template #icon>
          <img
            v-if="contributor.avatar_url && !failedAvatars.has(contributor.login)"
            :src="contributor.avatar_url"
            alt=""
            decoding="async"
            @error="failedAvatars.add(contributor.login)"
          />
          <ManagerIcon v-else name="people" />
        </template> </ManagerRow
    ></WearListItem>
  </WearPage>
</template>
