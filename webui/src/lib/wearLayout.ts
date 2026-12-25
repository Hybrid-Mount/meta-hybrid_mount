// SPDX-License-Identifier: Apache-2.0

// BakaSU reports where the WebView runs, including remote sessions from a phone.
export function isRunningInWearOS(): boolean {
  try {
    return window.ksu?.isRunningInWearOS?.() === true;
  } catch {
    return false;
  }
}
