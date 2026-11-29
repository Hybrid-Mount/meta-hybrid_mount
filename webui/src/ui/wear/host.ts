// SPDX-License-Identifier: Apache-2.0
import { onBeforeUnmount, ref } from "vue";

interface WearEnvironment {
  version: 1;
  scale: number;
  round: boolean;
  hourCycle?: "h12" | "h23";
}

function environment(value: unknown): WearEnvironment {
  if (
    typeof value !== "object" ||
    value === null ||
    !("version" in value) ||
    value.version !== 1 ||
    !("scale" in value) ||
    typeof value.scale !== "number" ||
    !Number.isFinite(value.scale) ||
    value.scale <= 0 ||
    !("round" in value) ||
    typeof value.round !== "boolean" ||
    ("hourCycle" in value && value.hourCycle !== "h12" && value.hourCycle !== "h23")
  )
    throw new TypeError("Invalid Wear WebView environment");
  return {
    version: 1,
    scale: value.scale,
    round: value.round,
    ...("hourCycle" in value ? { hourCycle: value.hourCycle as "h12" | "h23" } : {}),
  };
}

export function useWearHost() {
  const bridge = (window as Window & { wearWebUi?: { getEnvironment: () => string } })
    .wearWebUi;
  const state = ref<WearEnvironment>(
    bridge
      ? environment(JSON.parse(bridge.getEnvironment()))
      : { version: 1, scale: 1, round: true },
  );
  const backProgress = ref<number | null>(null);
  const backCompleted = ref(false);
  const backDirection = ref(1);
  function update(event: Event) {
    state.value = environment((event as CustomEvent<unknown>).detail);
  }
  function backGesture(event: Event) {
    const value: unknown = (event as CustomEvent<unknown>).detail;
    if (
      typeof value !== "object" ||
      value === null ||
      !("phase" in value) ||
      !["progress", "commit", "cancel"].includes(String(value.phase)) ||
      !("progress" in value) ||
      typeof value.progress !== "number" ||
      !Number.isFinite(value.progress) ||
      value.progress < 0 ||
      value.progress > 1 ||
      !("edge" in value) ||
      (value.edge !== 0 && value.edge !== 1)
    )
      throw new TypeError("Invalid Wear back gesture");
    if (value.phase === "cancel") {
      backCompleted.value = false;
      backProgress.value = null;
      return;
    }
    if (value.phase === "commit") {
      backProgress.value = 1;
      return;
    }
    backCompleted.value = false;
    backDirection.value = value.edge === 0 ? 1 : -1;
    backProgress.value = value.progress;
  }
  function resetBack() {
    backCompleted.value = backProgress.value === 1;
    backProgress.value = null;
  }
  window.addEventListener("wear-environment-change", update);
  window.addEventListener("wear-back-gesture", backGesture);
  window.addEventListener("popstate", resetBack);
  onBeforeUnmount(() => {
    window.removeEventListener("wear-environment-change", update);
    window.removeEventListener("wear-back-gesture", backGesture);
    window.removeEventListener("popstate", resetBack);
  });
  return {
    state,
    nativeBack: Boolean(bridge),
    backProgress,
    backDirection,
    backCompleted,
  };
}
