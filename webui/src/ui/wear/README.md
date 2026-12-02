# Wear WebUI

The Wear package renders four independent pages with `@hanhanawa/wear-m3e-vue`.
Phone pages stay in `ui/md3` and `ui/miuix`; the Wear build rejects either dependency.
Business data, mount diagnostics and runtime actions use the existing shared stores.

## Run and verify

From `webui`:

```sh
corepack pnpm install --frozen-lockfile
WEBUI_FLAVOR=wear corepack pnpm dev
corepack pnpm lint
corepack pnpm test
corepack pnpm test:wear
WEBUI_FLAVOR=normal corepack pnpm build
WEBUI_FLAVOR=wear corepack pnpm build
```

Development uses `api.mock.ts`. Production uses the existing KernelSU/APatch bridge.
The browser regression script starts its own Vite server and uses the installed
component archive. Screenshots go to `/tmp/hybrid-wear-browser`, or `WEAR_ARTIFACTS`.
The Wear build uses the public npm package `@hanhanawa/wear-m3e-vue` at the exact version
pinned in `webui/package.json`. Update that pin and regenerate the lockfile with the
project's pnpm version, then run the Wear tests and build above.

## Manager integration

The four main pages mount at startup so the destination is drawn during the first swipe.
The layout follows the Mobile MD3 hierarchy using Wear Vue cards: a backend hero and
module/source metrics, grouped mount settings and a project header. Module rows
follow the Manager's large-icon buttons with two lines: name, then mount mode and
mount state. Blacklist and error details remain in the same scrolling secondary line.
Module details retain the version in the identity row, followed by author, ID and
description, then runtime actions and mount rules.
System details and installation capabilities use one tonal row per value.
The scroll fade sits above the entire list viewport, including plain mount paths.
Mount settings and installation capabilities open as separate history entries. Configuration
and module rules keep using their existing shared stores and save operations.
Edge buttons use action icons with localized accessible labels: Refresh on status and
module lists, Save on configuration and module rules, Confirm on text inputs, and
Back or Back to top on other pages.
List icons use rounded square containers from the Mobile MD3 visual style. Text
inputs wrap long values in a screen-sized editing area while retaining single-line
values, required-field checks and Enter-to-confirm behavior.
Search follows the Manager's input, icon action, Advanced search entry and history
layout. Advanced search opens the existing mount filters without losing the input
draft. Empty queries cannot be submitted. The latest ten distinct searches persist
locally; tapping a history row searches again, and a left swipe or 400ms hold reveals
its delete action. Swiping alone never deletes a query. Submit replaces the input
with a separate results page; editing an existing search returns to those results.
Back from results restores the main module list with an empty search input. Each results
page retains its query for browser Forward; mount filters remain shared. Module details
opened from results share the main list's unsaved rule drafts.
Initial load failures use the Manager repository layout: a centered warning icon,
failure title and reason, with retry in the edge button. Contributors, configuration,
modules and system status share this layout; refreshing an existing module/status
snapshot retains its content and diagnostic message. Only the centered spinner is visible
until every request in the refresh finishes, including module scans and boot guards.

All dimensions use `--wear-unit` to compensate for host scaling. Time clearance follows
the Manager's label line height plus 20dp on round screens (12dp on square screens).
Page headers retain Compose M3's 16dp top/12dp bottom padding and 48dp minimum height.
Headers use 17sp/21sp,
row labels retain the library's label tokens, and card details use 12sp/17sp. The
metric grid falls back to one column when the available logical width or text size
cannot fit both values. Rounded AndroidX Material icons remain shared with the
previous Wear layout.
Font weights follow Mobile MD3: 500 for headings and item names, 400 for supporting
text, and 600 for the project name and dashboard values.
Wear uses the same system font stack as Mobile MD3 for text, time, inputs and paths:
`system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif`.
Fonts resolve on the device; no web font is bundled. Synthetic font weights are disabled.

The updated BakaSU Wear WebView exposes `wearWebUi.getEnvironment()`:

```json
{ "version": 1, "scale": 0.6, "round": true, "hourCycle": "h23" }
```

It dispatches `wear-environment-change` with the same object in `event.detail`
when zoom or shape changes. `host.ts` validates this external boundary and passes
its values to `WearScaffold`. A regular unscaled browser uses scale `1`.
An older Manager that scales its WebView without exposing this contract must be
updated to obtain physically correct touch and text sizes.

Android owns text zoom, edge-back, the top pull for WebView tools, and crown input.
On API 36+, the Manager forwards predictive back through `wear-back-gesture` events:
`{phase: "progress" | "commit" | "cancel", progress: 0..1, edge: 0 | 1}`.
WebUI uses progress to reveal the retained previous page; cancellation restores the
current screen, and the host's `goBack()` commits history exactly once. Dialogs use
the same gesture, and reduced motion disables the spatial preview.
Committed gestures skip the subsequent navigation/dialog exit animation, keeping the
revealed page in place instead of replaying the return transition.
The WebUI leaves those gestures to the host and does not apply a second font scale
or rotary conversion. Center horizontal gestures change the main page; vertical
input scrolls its current list. The clock follows the host's `hourCycle` when provided. Manager semantic colors
are read from the existing `internal/colors.css` stylesheet. Its
`--wear-manager-*` roles carry the actual Wear palette and card opacity;
legacy `--primary` and other roles remain available to existing WebUIs.

`navigation.ts` owns the page stack and browser history. Main-page changes do not
push history. Detail, input, choice and confirmation screens do; page Back and
Android `WebView.goBack()` restore the same prior screen. Confirmations keep a history
entry for Back, but render through `WearAlertDialog` above the current page. The
modal blocks background input and restores focus and scroll position when dismissed.
The component navigation retains previous screens, scroll positions and focus.
Module rule drafts live in `ModulesPage` so entering and leaving a detail does not
lose unsaved edits. Refresh updates unedited drafts from the latest rules and preserves
local edits; a successful save establishes the new comparison baseline.
Saving configuration and runtime operations retain their
existing, separate business semantics.

Browser checks run in CI and exercise round host models at 192/240 dp and scale 0.6/0.8/1.
A Wear AVD still needs a functioning WebView provider in both the app and its
isolated renderer. A browser pass does not establish AVD or ARM device acceptance.
