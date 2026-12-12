<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import type { WearScreen } from "../navigation";
import StatusDetails from "./StatusDetails.vue";
import ModuleDetails from "./ModuleDetails.vue";
import PathPage from "./PathPage.vue";
import FilterPage from "./FilterPage.vue";
import SearchPage from "./SearchPage.vue";
import ModulesPage from "./ModulesPage.vue";
import ChoicePage from "./ChoicePage.vue";
import AddPathPage from "./AddPathPage.vue";
import RulesPage from "./RulesPage.vue";
import ContributorsPage from "./ContributorsPage.vue";
import InstallStatusPage from "./InstallStatusPage.vue";

defineProps<{ screen: WearScreen }>();
</script>

<template>
  <StatusDetails v-if="screen.route === 'status'" :screen="screen" />
  <ModuleDetails v-if="screen.route === 'module'" :screen="screen" />
  <PathPage v-if="screen.route === 'path'" :screen="screen" />
  <FilterPage v-if="screen.route === 'filters'" :screen="screen" />
  <SearchPage v-if="screen.route === 'search'" :screen="screen" />
  <ModulesPage v-if="screen.route === 'search-results'" :screen="screen" />
  <ChoicePage v-if="screen.route === 'choice'" :screen="screen" />
  <AddPathPage v-if="screen.route === 'add-path'" :screen="screen" />
  <RulesPage v-if="screen.route === 'paths'" :screen="screen" />
  <ContributorsPage v-if="screen.route === 'contributors'" />
  <InstallStatusPage v-if="screen.route === 'install-status'" />
</template>
