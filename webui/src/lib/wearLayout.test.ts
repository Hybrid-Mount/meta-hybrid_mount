// SPDX-License-Identifier: Apache-2.0

import { afterEach, describe, expect, it, vi } from "vitest";
import { isRunningInWearOS } from "./wearLayout";

describe("Wear layout selection", () => {
  afterEach(() => vi.unstubAllGlobals());

  it("selects Wear only for a local watch WebView", () => {
    vi.stubGlobal("window", { ksu: { isRunningInWearOS: () => true } });
    expect(isRunningInWearOS()).toBe(true);
  });

  it.each([false, undefined, "true", 1])("uses the phone layout for %j", (value) => {
    vi.stubGlobal("window", {
      ksu: { isRunningInWearOS: () => value },
      wearWebUi: {},
    });
    expect(isRunningInWearOS()).toBe(false);
  });

  it("falls back when the manager lacks the API or the bridge fails", () => {
    vi.stubGlobal("window", {});
    expect(isRunningInWearOS()).toBe(false);
    window.ksu = {};
    expect(isRunningInWearOS()).toBe(false);
    window.ksu.isRunningInWearOS = () => {
      throw new Error("Bridge unavailable");
    };
    expect(isRunningInWearOS()).toBe(false);
  });
});
