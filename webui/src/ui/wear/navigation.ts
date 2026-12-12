// SPDX-License-Identifier: Apache-2.0
import { inject, onBeforeUnmount, provide, shallowRef, type InjectionKey } from "vue";
import type { Module, ModuleRule, MountMode } from "../../lib/types";
import type { ModuleFilter } from "../../lib/moduleFilter";

export const modeLabels = {
  overlay: "config.modeOverlay",
  magic: "config.modeMagic",
  vfs: "config.modeVfs",
  ignore: "config.modeIgnore",
};

export const shortModeLabels = {
  overlay: "modules.modeShortOverlay",
  magic: "modules.modeShortMagic",
  vfs: "config.modeVfs",
  ignore: "modules.modeShortIgnore",
};

export interface ModuleSearch {
  query: string;
  filters: { mode: ModuleFilter };
}

export type WearScreen = { title: string } & (
  | { route: "main" }
  | { route: "status"; section: "system" | "mounts" | "errors" }
  | { route: "module"; moduleId: string; draft: ModuleRule }
  | { route: "path"; path: string; draft: ModuleRule }
  | { route: "filters"; search: ModuleSearch }
  | {
      route: "search";
      search: ModuleSearch;
      openModule: (module: Module) => void;
    }
  | {
      route: "search-results";
      search: ModuleSearch;
      openModule: (module: Module) => void;
    }
  | { route: "paths"; draft: ModuleRule }
  | {
      route: "add-path";
      draft: ModuleRule;
      value: string;
      form: { mode: MountMode };
    }
  | { route: "contributors" }
  | { route: "install-status" }
  | {
      route: "choice";
      hint?: string;
      value: string;
      options: { value: string; label: string; select: () => void }[];
    }
  | {
      route: "confirm";
      tone?: "primary" | "error";
      body: string;
      confirmLabel: string;
      confirm: () => void;
    }
);

const navigationKey: InjectionKey<ReturnType<typeof provideWearNavigation>> =
  Symbol("wear-navigation");

export function provideWearNavigation(title: string) {
  const session = crypto.randomUUID();
  const screens = new Map<string, WearScreen>();
  screens.set("main", { route: "main", title });
  const entries = shallowRef([{ id: "main", route: "main", label: title }]);
  const pending = shallowRef(false);
  const initialUrl = location.pathname + location.search;
  history.replaceState({ wearSession: session, entries: entries.value }, "", initialUrl);

  function open(screen: WearScreen) {
    if (pending.value) return;
    const id = crypto.randomUUID();
    screens.set(id, screen);
    const next = [...entries.value, { id, route: screen.route, label: screen.title }];
    history.pushState(
      { wearSession: session, entries: next },
      "",
      `${initialUrl}#wear-${id}`,
    );
    entries.value = next;
  }

  function rememberFormValue(value: string) {
    const id = entries.value.at(-1)?.id;
    if (!id) return;
    const screen = screens.get(id);
    if (screen?.route === "add-path" || screen?.route === "choice") {
      screens.set(id, { ...screen, value });
    }
  }

  function back() {
    if (pending.value || entries.value.length === 1) return;
    pending.value = true;
    history.back();
  }

  function replace(screen: WearScreen) {
    if (pending.value) return;
    const id = crypto.randomUUID();
    screens.set(id, screen);
    const next = [
      ...entries.value.slice(0, -1),
      { id, route: screen.route, label: screen.title },
    ];
    history.replaceState(
      { wearSession: session, entries: next },
      "",
      `${initialUrl}#wear-${id}`,
    );
    entries.value = next;
  }

  function pop(event: PopStateEvent) {
    pending.value = false;
    if (event.state?.wearSession !== session) return;
    entries.value = event.state.entries;
  }

  window.addEventListener("popstate", pop);
  onBeforeUnmount(() => window.removeEventListener("popstate", pop));
  const navigation = {
    entries,
    screens,
    pending,
    open,
    back,
    replace,
    rememberFormValue,
  };
  provide(navigationKey, navigation);
  return navigation;
}

export function useWearNavigation() {
  return inject(navigationKey)!;
}
