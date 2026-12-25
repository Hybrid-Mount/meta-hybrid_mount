<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { defineAsyncComponent } from "vue";
import { uiStore } from "./lib/stores/uiStore";
import { isRunningInWearOS } from "./lib/wearLayout";

const onWatch = isRunningInWearOS();
const WearApp = defineAsyncComponent(() => import("./ui/wear/App.vue"));
const MiuixApp = defineAsyncComponent(() => import("./ui/miuix/App.vue"));
const Md3App = defineAsyncComponent(() => import("./ui/md3/App.vue"));
</script>

<template>
  <WearApp v-if="onWatch" />
  <Md3App v-else-if="uiStore.uiStyle === 'md3'" />
  <MiuixApp v-else />
</template>
