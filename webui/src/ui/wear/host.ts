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
  const bridge = (
    window as Window & {
      wearWebUi?: { getEnvironment: () => string; resetRotaryTarget?: () => void };
    }
  ).wearWebUi;
  const state = ref<WearEnvironment>(
    bridge
      ? environment(JSON.parse(bridge.getEnvironment()))
      : { version: 1, scale: 1, round: true },
  );
  function update(event: Event) {
    state.value = environment((event as CustomEvent<unknown>).detail);
  }
  window.addEventListener("wear-environment-change", update);
  onBeforeUnmount(() => {
    window.removeEventListener("wear-environment-change", update);
  });
  return {
    state,
    nativeBack: Boolean(bridge),
    resetRotaryTarget: () => bridge?.resetRotaryTarget?.(),
  };
}
