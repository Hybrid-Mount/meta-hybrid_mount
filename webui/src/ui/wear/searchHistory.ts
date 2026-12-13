// SPDX-License-Identifier: Apache-2.0
import { ref } from "vue";

const key = "wear_search_history:installed-modules";

function readHistory(): string[] {
  try {
    const saved: unknown = JSON.parse(localStorage.getItem(key) ?? "[]");
    if (!Array.isArray(saved)) return [];
    return [
      ...new Set(
        saved
          .filter((query): query is string => typeof query === "string" && !!query.trim())
          .map((query) => query.trim()),
      ),
    ].slice(0, 10);
  } catch {
    return [];
  }
}

const queries = ref(readHistory());

function save(recent: string[]) {
  localStorage.setItem(key, JSON.stringify(recent));
  queries.value = recent;
}

export const searchHistory = {
  get queries() {
    return queries.value;
  },
  record(query: string) {
    save([query, ...queries.value.filter((previous) => previous !== query)].slice(0, 10));
  },
  remove(query: string) {
    save(queries.value.filter((previous) => previous !== query));
  },
};
