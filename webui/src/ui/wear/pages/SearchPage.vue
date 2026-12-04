<!-- SPDX-License-Identifier: Apache-2.0 -->
<script setup lang="ts">
import { onBeforeUnmount, reactive, ref, watch } from "vue";
import { useI18n } from "vue-i18n";
import {
  WearListItem,
  WearListSubHeader,
  WearFilledTonalIconButton,
  WearSwipeToReveal,
  WearText,
} from "@hanhanawa/wear-m3e-vue";
import ManagerRow from "../components/ManagerRow.vue";
import ManagerIcon from "../components/ManagerIcon.vue";
import WearPage from "../components/WearPage.vue";
import { searchHistory } from "../searchHistory";
import { useWearNavigation, type WearScreen } from "../navigation";

const props = defineProps<{ screen: Extract<WearScreen, { route: "search" }> }>();
const { t } = useI18n();
const navigation = useWearNavigation();
const search = props.screen.search;
const query = ref(search.query);
const input = ref<HTMLInputElement>();
const revealed = ref("");
let holdTimer = 0;
let gesture: { x: number; y: number; query: string; claimed: boolean } | undefined;

function submit(value: string) {
  const term = value.trim();
  if (!term) return;
  searchHistory.record(term);
  input.value!.blur();
  const previous = navigation.entries.value.at(-2)!;
  if (previous.route === "search-results") {
    search.query = term;
    navigation.back();
    return;
  }
  navigation.replace({
    ...props.screen,
    route: "search-results",
    search: reactive({ query: term, filters: search.filters }),
  });
}

function start(event: PointerEvent, previous: string) {
  window.clearTimeout(holdTimer);
  gesture = undefined;
  if ((event.target as HTMLElement).closest(".wear-reveal-actions, .wear-reveal-access"))
    return;
  gesture = { x: event.clientX, y: event.clientY, query: previous, claimed: false };
  holdTimer = window.setTimeout(() => {
    gesture!.claimed = true;
    revealed.value = previous;
  }, 400);
}

function move(event: PointerEvent) {
  if (!gesture || gesture.claimed) return;
  const dx = event.clientX - gesture.x;
  const dy = event.clientY - gesture.y;
  if (Math.hypot(dx, dy) < 8) return;
  window.clearTimeout(holdTimer);
  if (Math.abs(dy) >= Math.abs(dx)) {
    gesture = undefined;
    return;
  }
  if (dx < 0 || revealed.value === gesture.query) {
    gesture.claimed = true;
    revealed.value = dx < 0 ? gesture.query : "";
  }
}

function touchMove(event: TouchEvent) {
  if (!gesture?.claimed) return;
  event.preventDefault();
  event.stopPropagation();
}

function touchStart(event: TouchEvent) {
  const element = (event.currentTarget as HTMLElement).closest(".wear-frame")!;
  const frame = element.getBoundingClientRect();
  const x = event.touches[0].clientX;
  const backEdge =
    getComputedStyle(element).direction === "rtl" ? frame.right - x : x - frame.left;
  if (!revealed.value && backEdge < frame.width * 0.15) {
    endHold();
    gesture = undefined;
    return;
  }
  event.stopPropagation();
}

function click(event: MouseEvent) {
  if (!gesture?.claimed) return;
  event.preventDefault();
  event.stopPropagation();
  gesture = undefined;
}

function closeActions() {
  window.clearTimeout(holdTimer);
  revealed.value = "";
}

function endHold() {
  window.clearTimeout(holdTimer);
}

watch(() => navigation.entries.value.at(-1)!.id, closeActions);
onBeforeUnmount(() => window.clearTimeout(holdTimer));
</script>

<template>
  <WearPage :title="screen.title" back @scroll.capture="closeActions">
    <WearListItem effect="none">
      <form class="hm-search-form" @submit.prevent="submit(query)">
        <input
          ref="input"
          v-model="query"
          class="hm-wear-input"
          :aria-label="screen.title"
          :placeholder="t('wear.searchInput')"
          autocomplete="off"
          autocapitalize="off"
          spellcheck="false"
          enterkeyhint="search"
        />
        <WearFilledTonalIconButton
          type="submit"
          :disabled="!query.trim()"
          :aria-label="t('wear.search')"
        >
          <template #icon><ManagerIcon name="search" /></template>
        </WearFilledTonalIconButton>
      </form>
    </WearListItem>
    <WearListItem effect="surface">
      <ManagerRow
        class="hm-search-action"
        icon="tune"
        :label="t('wear.searchAdvanced')"
        actionable
        @click="
          navigation.open({
            route: 'filters',
            title: t('wear.searchAdvanced'),
            search,
          })
        "
      />
    </WearListItem>
    <WearListItem>
      <WearListSubHeader>{{ t("wear.searchHistory") }}</WearListSubHeader>
    </WearListItem>
    <WearListItem v-if="!searchHistory.queries.length" effect="content">
      <div class="hm-search-empty">
        <ManagerIcon name="history" />
        <WearText role="titleMedium">{{ t("wear.searchHistoryEmpty") }}</WearText>
      </div>
    </WearListItem>
    <WearListItem
      v-for="previous in searchHistory.queries"
      :key="previous"
      effect="surface"
    >
      <div
        class="hm-search-history-row"
        data-wear-gesture-ignore
        @pointerdown="start($event, previous)"
        @pointermove="move"
        @pointerup="endHold"
        @pointercancel="endHold"
        @touchstart.capture="touchStart"
        @touchmove.capture="touchMove"
        @click.capture="click"
        @contextmenu.prevent
      >
        <WearSwipeToReveal
          :model-value="revealed === previous"
          :primary-label="t('wear.deleteHistory')"
          :more-label="t('wear.historyActions')"
          :close-label="t('wear.closeActions')"
          @update:model-value="revealed = $event ? previous : ''"
          @primary="searchHistory.remove(previous)"
        >
          <template #primary><ManagerIcon name="delete" /></template>
          <ManagerRow
            class="hm-search-action"
            icon="history"
            :label="previous"
            actionable
            @click="submit(previous)"
          />
        </WearSwipeToReveal>
      </div>
    </WearListItem>
  </WearPage>
</template>
