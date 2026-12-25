// SPDX-License-Identifier: Apache-2.0
import { onBeforeUnmount, ref } from "vue";

interface WearEnvironment {
  version: 1;
  scale: number;
  round: boolean;
  hourCycle?: "h12" | "h23";
}

function isEnvironment(value: unknown): value is WearEnvironment {
  const info = value as Partial<WearEnvironment> | null;
  return (
    info?.version === 1 &&
    typeof info.scale === "number" &&
    Number.isFinite(info.scale) &&
    info.scale > 0 &&
    typeof info.round === "boolean" &&
    (info.hourCycle === undefined || info.hourCycle === "h12" || info.hourCycle === "h23")
  );
}

export function useWearHost() {
  const bridge = window.wearWebUi;
  const state = ref<WearEnvironment>({ version: 1, scale: 1, round: true });

  function update(event: Event) {
    const info: unknown = (event as CustomEvent).detail;
    if (isEnvironment(info)) state.value = info;
  }

  try {
    const snapshot = bridge?.getWearOSEnvironmentInfo?.();
    const info: unknown = snapshot && JSON.parse(snapshot);
    if (isEnvironment(info)) state.value = info;
  } catch {
    // Keep the defaults until the manager provides a valid environment event.
  }

  function setScaleEnabled(enabled: boolean) {
    try {
      bridge?.setScaleForWebViewEnable?.(enabled);
    } catch {
      // WearScaffold also handles the manager's current scale.
    }
  }

  window.addEventListener("wear-environment-change", update);
  setScaleEnabled(false);
  onBeforeUnmount(() => {
    window.removeEventListener("wear-environment-change", update);
    setScaleEnabled(true);
  });
  return {
    state,
    nativeBack: Boolean(bridge),
    resetRotaryTarget() {
      try {
        bridge?.resetRotaryTarget?.();
      } catch {
        // Navigation can continue without rotary input.
      }
    },
  };
}
