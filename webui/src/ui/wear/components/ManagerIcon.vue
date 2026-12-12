<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { managerIcons, type ManagerIconName } from "../icons";
defineProps<{ name: ManagerIconName }>();
</script>
<template>
  <svg
    class="hm-manager-icon"
    :class="{ 'hm-directional-icon': name === 'back' }"
    viewBox="0 0 24 24"
    aria-hidden="true"
  >
    <path :d="managerIcons[name]" />
  </svg>
</template>
