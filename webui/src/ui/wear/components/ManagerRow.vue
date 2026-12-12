<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { WearButton, WearStatusCard } from "@hanhanawa/wear-m3e-vue";
import ManagerIcon from "./ManagerIcon.vue";
import type { ManagerIconName } from "../icons";
withDefaults(
  defineProps<{
    label: string;
    detail?: string;
    icon: ManagerIconName;
    actionable?: boolean;
    disabled?: boolean;
    tone?: "tonal" | "primary" | "variant" | "error";
  }>(),
  { tone: "tonal" },
);
</script>
<template>
  <component
    :is="actionable ? WearButton : WearStatusCard"
    class="hm-manager-row"
    :variant="tone === 'tonal' ? 'tonal' : 'filled'"
    :tone="tone === 'primary' ? 'primary' : 'tonal'"
    :data-tone="tone"
    :data-icon="icon"
    :disabled="disabled"
  >
    <template #icon
      ><slot name="icon"><ManagerIcon :name="icon" /></slot
    ></template>
    {{ label }}
    <template v-if="detail || $slots.detail" #detail
      ><slot name="detail">{{ detail }}</slot></template
    >
  </component>
</template>
