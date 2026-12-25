import assert from "node:assert/strict";
import { mkdir } from "node:fs/promises";
import { join } from "node:path";
import { chromium } from "playwright";
import { createServer } from "vite";

const server = await createServer({
  server: { host: "127.0.0.1", port: 0 },
  logLevel: "error",
  plugins: [
    {
      name: "wear-browser-install-state-fixture",
      enforce: "post",
      transform(source, id) {
        if (!id.endsWith("/src/lib/api.mock.ts")) return;
        return (
          source +
          `
;const originalWearTestInstallState = MockAPI.getInstallState;
MockAPI.getInstallState = async () => {
  while (window.wearTestInstall === "pending") {
    await new Promise((resolve) => setTimeout(resolve, 20));
  }
  const setting = window.wearTestInstall;
  if (setting === "failure") throw new Error("install state unavailable");
  const state = await originalWearTestInstallState();
  if (setting === "unsupported") return { ...state, vfs_supported: false };
  if (setting === "incomplete") return { ...state, installed: false };
  if (setting === "incompatible") return { ...state, compatible: false };
  return state;
};`
        );
      },
    },
  ],
});
await server.listen();
const origin = server.resolvedUrls.local[0].replace(/\/$/, "");
const output = process.env.WEAR_ARTIFACTS ?? "/tmp/hybrid-wear-browser";
await mkdir(output, { recursive: true });
const browser = await chromium.launch({ args: ["--no-sandbox"] });

async function center(locator) {
  await locator.evaluate((element) => element.scrollIntoView({ block: "center" }));
  await locator.page().waitForTimeout(100);
}

async function setup(
  diameter,
  scale,
  locale = "en-US",
  reducedMotion = "no-preference",
  install,
) {
  const page = await browser.newPage({
    viewport: { width: diameter, height: diameter },
    deviceScaleFactor: 2,
    hasTouch: true,
    isMobile: true,
    reducedMotion,
  });
  page.setDefaultTimeout(10000);
  const errors = [];
  page.on("pageerror", (error) => errors.push(error.message));
  await page.addInitScript(
    ({ scale, locale, install }) => {
      window.wearTestInstall = install;
      localStorage.setItem("locale", locale);
      window.ksu = { isRunningInWearOS: () => true };
      window.wearRotaryResets = 0;
      window.wearWebUi = {
        resetRotaryTarget: () => window.wearRotaryResets++,
        getWearOSEnvironmentInfo: () =>
          JSON.stringify({ version: 1, scale, round: true, hourCycle: "h23" }),
        setScaleForWebViewEnable: (enabled) => (window.wearScaleEnabled = enabled),
      };
    },
    { scale, locale, install },
  );
  await page.route("https://mui.kernelsu.org/**", (route) =>
    route.fulfill({
      contentType: "text/css",
      body: ":root{--primary:#b8e986;--onPrimary:#102008;--background:#000;--onBackground:#fff}",
    }),
  );
  await page.route("https://api.github.com/**", (route) =>
    route.fulfill({ contentType: "application/json", body: "[]" }),
  );
  await page.route(`${origin}/__host-model`, (route) =>
    route.fulfill({
      contentType: "text/html",
      body: `<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1"><style>html,body{margin:0;background:#000;overflow:clip}iframe{border:0;width:${diameter / scale}px;height:${diameter / scale}px;transform:scale(${scale});transform-origin:0 0;border-radius:50%}</style><iframe src="/"></iframe>`,
    }),
  );
  await page.goto(`${origin}/__host-model`);
  const frame = page.frames().find((item) => item.parentFrame());
  if (install === "pending" || install === "failure") {
    await frame.locator(".wear-pager").waitFor();
  } else {
    await frame.locator(".hm-wear-hero").first().waitFor();
    await frame.waitForFunction(() => !document.querySelector(".hm-wear-loading"));
  }
  return { page, frame, errors };
}

async function selectPage(frame, page, index) {
  const pager = frame.locator(".wear-pager");
  await pager.focus();
  await page.keyboard.press("Home");
  // The pager has arrow navigation, so read the active index instead of assuming Home.
  const current = Number(
    await frame
      .locator(".wear-pane[data-active=true]")
      .getAttribute("data-wear-page-index"),
  );
  for (let step = current; step < index; step++) await page.keyboard.press("ArrowRight");
  for (let step = current; step > index; step--) await page.keyboard.press("ArrowLeft");
  await frame.waitForFunction(
    (index) =>
      document
        .querySelector(`.wear-pane[data-wear-page-index="${index}"]`)
        ?.getAttribute("data-active") === "true",
    index,
  );
  await page.waitForTimeout(450);
}

async function click(frame, name) {
  if (name === "Back") {
    await frame.evaluate(() => history.back());
    await frame.page().waitForTimeout(250);
    return;
  }
  if (["Save Config", "Save Changes", "Add path rule"].includes(name)) {
    await frame.evaluate(() => {
      const viewport = [...document.querySelectorAll(".wear-list-viewport")].find(
        (element) => !element.closest("[inert]"),
      );
      viewport.scrollTop = viewport.scrollHeight;
    });
    await frame.page().waitForTimeout(350);
  }
  const control = frame.getByRole("button", { name, exact: true });
  await center(control);
  await control.click();
}

async function openRules(frame) {
  const rules = frame.getByRole("button", { name: /^Path Rules / });
  await center(rules);
  await rules.click();
  await settled(frame);
}

async function settled(frame) {
  await frame.waitForFunction(
    () =>
      !document.querySelector(
        ".wear-navigation-transition-enter-active,.wear-navigation-transition-leave-active",
      ),
  );
}
async function historyGesture(page, row, gesture) {
  await center(row);
  await page.waitForTimeout(250);
  const box = await row.boundingBox(),
    x = box.x + box.width * (gesture === "right-edge" ? 0.95 : 0.75),
    y = box.y + box.height / 2;
  const touch = await page.context().newCDPSession(page);
  await touch.send("Input.dispatchTouchEvent", {
    type: "touchStart",
    touchPoints: [{ x, y }],
  });
  if (gesture === "hold") await page.waitForTimeout(500);
  if (gesture === "left" || gesture === "right-edge") {
    for (const fraction of [0.6, 0.4, 0.2, 0.05]) {
      await touch.send("Input.dispatchTouchEvent", {
        type: "touchMove",
        touchPoints: [{ x: box.x + box.width * fraction, y }],
      });
      await page.waitForTimeout(45);
    }
  }
  await touch.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
  await touch.detach();
  await page.waitForTimeout(300);
}
try {
  for (const style of ["md3", "miuix"]) {
    const page = await browser.newPage();
    await page.route("https://**", (route) => route.abort());
    await page.addInitScript((style) => {
      localStorage.setItem("uiStyle", style);
      if (style === "md3") return;
      window.ksu = { isRunningInWearOS: () => false };
      window.wearWebUi = {
        getWearOSEnvironmentInfo: () => (window.wearCalled = true),
        setScaleForWebViewEnable: () => (window.wearCalled = true),
      };
    }, style);
    await page.goto(origin);
    await page.locator(style === "md3" ? ".bottom-nav" : ".miuix-swipe-track").waitFor();
    assert.equal(await page.locator(".wear-app").count(), 0);
    assert.equal(await page.evaluate(() => window.wearCalled), undefined);
    await page.close();
  }
  console.log("PASS phone layouts on unsupported managers and remote watch sessions");

  {
    const { page, frame, errors } = await setup(240, 1);
    const clock = frame.locator(".wear-time time");
    assert.equal(await frame.evaluate(() => window.wearScaleEnabled), false);
    assert.doesNotMatch(await clock.textContent(), /[AP]M/);
    await frame.evaluate(() => {
      for (const scale of [0.8, -1]) {
        window.dispatchEvent(
          new CustomEvent("wear-environment-change", {
            detail: { version: 1, scale, round: false, hourCycle: "h12" },
          }),
        );
      }
    });
    assert.match(await clock.textContent(), /[AP]M/);
    assert.equal(await frame.locator(".wear-frame").getAttribute("data-round"), "false");
    assert.equal(
      await frame
        .locator(".wear-app")
        .evaluate((el) => el.style.getPropertyValue("--wear-unit")),
      "1.25px",
    );
    assert.deepEqual(errors, []);
    await page.close();
  }
  console.log("PASS BakaSU page scaling, clock and environment updates");

  for (const [install, reason, locale, installTitle] of [
    [
      "incomplete",
      "The installation environment is incomplete",
      "en-US",
      "Install State",
    ],
    ["incompatible", "不兼容", "zh-CN", "安装状态"],
  ]) {
    const { page, frame, errors } = await setup(192, 0.6, locale, "reduce", install);
    await frame.evaluate(async () => {
      const { MockAPI } = await import("/src/lib/api.mock.ts");
      const { sysStore } = await import("/src/lib/stores/sysStore.ts");
      const getStatus = MockAPI.getStatus;
      MockAPI.getStatus = async () => ({
        ...(await getStatus()),
        mount_error_modules: [],
        mount_error_reasons: {},
      });
      await sysStore.loadStatus();
    });
    const hero = frame.locator(".hm-wear-hero");
    assert.equal(await hero.getAttribute("data-status"), "abnormal");
    assert.equal(await hero.evaluate((card) => card.tagName), "ARTICLE");
    await hero.getByText(reason, { exact: true }).waitFor();
    await selectPage(frame, page, 3);
    const installButton = frame.getByRole("button", {
      name: new RegExp("^" + installTitle),
    });
    await center(installButton);
    await installButton.click();
    await frame.getByRole("heading", { name: installTitle, exact: true }).waitFor();
    await frame
      .locator('.wear-navigation-entry[data-active="true"] .wear-surface-detail')
      .filter({ hasText: reason })
      .waitFor();
    assert.deepEqual(errors, []);
    await page.close();
  }
  console.log(
    "PASS installation issues are explained in both the hero and install details",
  );

  {
    const { page, frame, errors } = await setup(192, 0.6, "en-US", "reduce", "pending");
    const globalMode = frame.getByRole("button", { name: /^Default Backend / });
    await selectPage(frame, page, 1);
    await globalMode.waitFor();
    assert.equal(await globalMode.isDisabled(), true);
    await selectPage(frame, page, 2);
    const module = frame.getByRole("button", { name: /^Hosts Redirect/ });
    await center(module);
    await module.click();
    const moduleMode = frame.getByRole("button", { name: /^Module default / });
    await moduleMode.waitFor();
    assert.equal(await moduleMode.isDisabled(), true);
    await frame.evaluate(() => {
      window.wearTestInstall = "supported";
    });
    await center(moduleMode);
    await moduleMode.click();
    await frame.getByRole("radio", { name: "VFS", exact: true }).waitFor();
    await click(frame, "Back");
    await click(frame, "Back");
    await selectPage(frame, page, 1);
    await center(globalMode);
    await globalMode.click();
    await frame.getByRole("radio", { name: "VFS", exact: true }).waitFor();
    assert.deepEqual(errors, []);
    await page.close();
  }

  {
    const { page, frame, errors } = await setup(192, 0.6, "en-US", "reduce", "failure");
    await selectPage(frame, page, 1);
    const globalMode = frame.getByRole("button", { name: /^Default Backend / });
    await globalMode.waitFor();
    assert.equal(await globalMode.isDisabled(), true);
    const retry = frame.getByRole("button", {
      name: /^Retry Couldn't read system status/,
    });
    await frame.evaluate(() => {
      window.wearTestInstall = "unsupported";
    });
    await center(retry);
    await retry.click();
    await center(globalMode);
    await globalMode.click();
    await frame.getByRole("radio", { name: "Magic Mount", exact: true }).waitFor();
    assert.equal(await frame.getByRole("radio", { name: "VFS", exact: true }).count(), 0);
    assert.deepEqual(errors, []);
    await page.close();
  }
  console.log(
    "PASS backend choices wait for install capabilities and recover after retry",
  );

  {
    const { page, frame, errors } = await setup(192, 0.6, "en-US", "reduce");
    await selectPage(frame, page, 1);
    await click(frame, "Default Backend OverlayFS");
    await frame.getByRole("radio", { name: "Magic Mount", exact: true }).click();
    await frame
      .getByRole("button", { name: "Default Backend Magic Mount", exact: true })
      .waitFor();
    await settled(frame);
    await frame.evaluate(() => history.forward());
    const selected = frame.getByRole("radio", { name: "Magic Mount", exact: true });
    await selected.waitFor();
    assert.equal(await selected.isChecked(), true);
    await click(frame, "Back");
    await settled(frame);
    const editor = frame.getByRole("textbox", { name: "Module Directory" });
    await editor.fill("  /data/adb/forward-test  ");
    await editor.press("Enter");
    assert.equal(await editor.inputValue(), "/data/adb/forward-test");
    await editor.fill("/data/adb/uncommitted");
    await editor.press("Escape");
    await frame.evaluate(() => history.forward());
    await selected.waitFor();
    await click(frame, "Back");
    await settled(frame);
    assert.equal(await editor.inputValue(), "/data/adb/forward-test");
    assert.deepEqual(errors, []);
    await page.close();
  }
  console.log(
    "PASS Forward restores committed text and radio values, not canceled edits",
  );
  {
    const { page, frame, errors } = await setup(240, 0.6);
    await selectPage(frame, page, 2);
    const module = frame.getByRole("button", { name: /^YouTube ReVanced/ });
    await center(module);
    await module.click();
    await settled(frame);
    await click(frame, "Back");
    await settled(frame);
    await frame.evaluate(async () => {
      const { API } = await import("/src/lib/api.ts");
      const { moduleStore } = await import("/src/lib/stores/moduleStore.ts");
      const scan = API.scanModules;
      window.refreshedRule = {
        default_mode: "overlay",
        paths: { "system/etc/new-rule": "magic" },
      };
      API.scanModules = async () =>
        (await scan()).map((module) =>
          module.id === "youtube-revanced"
            ? { ...module, rules: structuredClone(window.refreshedRule) }
            : module,
        );
      API.saveModuleRules = async (id, rules) => {
        window.savedRule = { id, rules };
      };
      window.refreshRules = async (rules) => {
        window.refreshedRule = rules;
        await moduleStore.loadModules();
      };
      await moduleStore.loadModules();
    });
    await center(module);
    await module.click();
    await settled(frame);
    await frame
      .getByRole("button", { name: "Module default OverlayFS", exact: true })
      .waitFor();
    await openRules(frame);
    assert.equal(
      await frame
        .getByRole("button", { name: "system/etc/new-rule Magic Mount", exact: true })
        .count(),
      1,
    );
    assert.equal(
      await frame
        .getByRole("button", { name: "system/etc/hosts OverlayFS", exact: true })
        .count(),
      0,
    );
    await click(frame, "Back");
    await settled(frame);
    await click(frame, "Module default OverlayFS");
    await settled(frame);
    const vfs = frame.getByRole("radio", { name: "VFS", exact: true });
    await center(vfs);
    await vfs.click();
    await settled(frame);
    await click(frame, "Back");
    await settled(frame);
    await frame.evaluate(() =>
      window.refreshRules({
        default_mode: "magic",
        paths: { "system/etc/server-rule": "overlay" },
      }),
    );
    await center(module);
    await module.click();
    await settled(frame);
    await frame
      .getByRole("button", { name: "Module default VFS", exact: true })
      .waitFor();
    await openRules(frame);
    assert.equal(
      await frame
        .getByRole("button", { name: "system/etc/new-rule Magic Mount", exact: true })
        .count(),
      1,
    );
    await click(frame, "Back");
    await settled(frame);
    await click(frame, "Save Changes");
    await frame.getByRole("status").filter({ hasText: "Module rules saved" }).waitFor();
    assert.deepEqual(await frame.evaluate(() => window.savedRule), {
      id: "youtube-revanced",
      rules: { default_mode: "vfs", paths: { "system/etc/new-rule": "magic" } },
    });
    await frame.evaluate(() =>
      window.refreshRules({
        default_mode: "overlay",
        paths: { "system/etc/final-rule": "vfs" },
      }),
    );
    assert.equal(
      await frame
        .getByRole("button", { name: "Module default OverlayFS", exact: true })
        .count(),
      1,
    );
    await openRules(frame);
    assert.equal(
      await frame
        .getByRole("button", { name: "system/etc/final-rule VFS", exact: true })
        .count(),
      1,
    );
    await click(frame, "Back");
    await settled(frame);
    await click(frame, "Save Changes");
    await frame.waitForFunction(
      () => window.savedRule.rules.paths["system/etc/final-rule"] === "vfs",
    );
    assert.deepEqual(await frame.evaluate(() => window.savedRule.rules), {
      default_mode: "overlay",
      paths: { "system/etc/final-rule": "vfs" },
    });
    assert.deepEqual(errors, []);
    await page.close();
    console.log(
      "PASS refresh updates clean rule drafts, preserves edits and resets the baseline after save",
    );
  }

  for (const [index, method, fail] of [
    [0, "scanModules", false],
    [0, "getBootGuards", true],
    [2, "getRuntimeStatus", false],
  ]) {
    const { page, frame, errors } = await setup(240, 0.6);
    await selectPage(frame, page, index);
    await frame.evaluate(
      async ({ method, fail }) => {
        const { API } = await import("/src/lib/api.ts");
        const { sysStore } = await import("/src/lib/stores/sysStore.ts");
        const { moduleStore } = await import("/src/lib/stores/moduleStore.ts");
        const { runtimeStore } = await import("/src/lib/stores/runtimeStore.ts");
        const original = API[method];
        window.refreshStores = { sysStore, moduleStore, runtimeStore };
        window.refreshStarted = false;
        const pending = new Promise((resolve) => {
          window.finishRefresh = resolve;
        });
        API[method] = async () => {
          window.refreshStarted = true;
          await pending;
          if (fail) throw new Error("Controlled refresh failure");
          return original();
        };
      },
      { method, fail },
    );
    const active = frame.locator(".wear-pane[data-active=true]");
    if (index === 0) {
      await active.locator(".wear-list-viewport").evaluate((element) => {
        element.scrollTop = element.scrollHeight;
      });
      await page.waitForTimeout(350);
      await frame.getByRole("button", { name: "Refresh", exact: true }).click();
    }
    if (index === 2) {
      const tools = active.locator(".hm-module-tools");
      assert.equal(await tools.getByRole("button").count(), 2);
      await tools.getByRole("button", { name: /^Filter: Active/ }).click();
      await frame.getByRole("radio", { name: "All", exact: true }).click();
      await click(frame, "Back");
      await settled(frame);
      await tools.getByRole("button", { name: /^Filter: All/ }).waitFor();
      const touch = await page.context().newCDPSession(page);
      for (const distance of [35, 80]) {
        await touch.send("Input.dispatchTouchEvent", {
          type: "touchStart",
          touchPoints: [{ x: 120, y: 50 }],
        });
        await touch.send("Input.dispatchTouchEvent", {
          type: "touchMove",
          touchPoints: [{ x: 120, y: 50 + distance }],
        });
        await active.locator('.wear-refresh-progress[data-pulling="true"]').waitFor();
        await touch.send("Input.dispatchTouchEvent", {
          type: "touchEnd",
          touchPoints: [],
        });
        if (distance === 35)
          assert.equal(await frame.evaluate(() => window.refreshStarted), false);
      }
      await touch.detach();
    }
    await frame.waitForFunction(
      (method) =>
        window.refreshStarted &&
        !window.refreshStores.sysStore.loading &&
        (method === "scanModules" || !window.refreshStores.moduleStore.loading),
      method,
    );
    if (index === 2) {
      await active.locator('.wear-refresh-overlay[aria-hidden="false"]').waitFor();
      assert.ok(await active.locator(".wear-refresh-access").isDisabled());
      assert.ok(await active.locator(".hm-module-card").first().isVisible());
      await page.screenshot({ path: join(output, "module-refresh.png") });
    }
    if (index === 0) {
      const state = await frame
        .locator(".wear-pane[data-active=true] .wear-screen")
        .evaluate((screen) => ({
          busy: screen.getAttribute("aria-busy"),
          spinner: !!screen.querySelector(".hm-wear-loading"),
          disabled: screen.querySelector('[aria-label="Refresh"]').disabled,
          visibility: [
            ...screen.querySelectorAll(":scope > :not(.hm-wear-loading)"),
            ...document.querySelectorAll(".wear-time,.wear-page-indicator"),
          ].map((element) => getComputedStyle(element).visibility),
        }));
      assert.equal(state.busy, "true");
      assert.equal(state.spinner, true);
      assert.equal(state.disabled, true);
      assert.ok(state.visibility.every((value) => value === "hidden"));
    }
    await frame.evaluate(() => window.finishRefresh());
    await active
      .locator(".hm-wear-loading, .wear-refresh-access:disabled")
      .waitFor({ state: "detached" });
    if (index === 2) await active.getByRole("button", { name: /^Filter: All/ }).waitFor();
    assert.equal(
      await frame.getByRole("button", { name: "Refresh", exact: true }).isDisabled(),
      false,
    );
    assert.deepEqual(errors, []);
    await page.close();
  }
  console.log(
    "PASS refresh stays busy until slow module, guard and runtime requests settle",
  );

  for (const diameter of [192, 240]) {
    for (const locale of ["zh-CN", "en-US"]) {
      const { page, frame, errors } = await setup(diameter, 0.6, locale);
      const zh = locale === "zh-CN";
      const search = zh ? "搜索模块" : "Search modules",
        submit = zh ? "搜索" : "Search",
        advanced = zh ? "高级搜索" : "Advanced search";
      const recent = () =>
        frame.locator(".wear-navigation-entry[data-active=true] .hm-search-history-row");
      const history = () =>
        frame.evaluate(() =>
          JSON.parse(localStorage.getItem("wear_search_history:installed-modules")),
        );
      await selectPage(frame, page, 2);
      await click(frame, search);
      await settled(frame);
      assert.equal(await frame.getByRole("radio").count(), 0);
      assert.equal(
        await frame.getByRole("button", { name: submit, exact: true }).isDisabled(),
        true,
      );
      assert.equal(
        await frame.getByRole("textbox").getAttribute("placeholder"),
        zh ? "输入搜索内容" : "Enter a search term",
      );
      await page.screenshot({ path: join(output, `search-${diameter}-${locale}.png`) });
      await frame.getByRole("textbox").fill("   ");
      assert.equal(
        await frame.getByRole("button", { name: submit, exact: true }).isDisabled(),
        true,
      );
      await frame.getByRole("textbox").fill("hosts");
      await click(frame, advanced);
      await settled(frame);
      const all = frame.getByRole("radio", { name: zh ? "全部" : "All", exact: true });
      await center(all);
      await all.click();
      assert.equal(await all.isChecked(), true);
      await click(frame, "Back");
      await settled(frame);
      assert.equal(await frame.getByRole("textbox").inputValue(), "hosts");
      await frame.getByRole("textbox").press("Enter");
      await settled(frame);
      assert.equal(await frame.evaluate(() => history.state.entries.length), 2);
      await frame.getByRole("button", { name: /^Hosts Redirect/ }).waitFor();
      assert.equal(
        await frame.getByRole("button", { name: /^YouTube ReVanced/ }).count(),
        0,
      );
      await page.screenshot({ path: join(output, `results-${diameter}-${locale}.png`) });
      await click(frame, "hosts");
      await settled(frame);
      assert.equal(await frame.evaluate(() => history.state.entries.length), 3);
      await frame.getByRole("textbox").fill("no-such-wear-module");
      await click(frame, submit);
      await settled(frame);
      assert.equal(await frame.evaluate(() => history.state.entries.length), 2);
      await frame
        .locator(".wear-navigation-entry[data-active=true] .hm-search-empty")
        .waitFor();
      await click(frame, "no-such-wear-module");
      await settled(frame);
      await click(frame, "hosts");
      await settled(frame);
      assert.equal(await frame.evaluate(() => history.state.entries.length), 2);
      assert.deepEqual(await history(), ["hosts", "no-such-wear-module"]);
      await center(frame.getByRole("button", { name: /^Hosts Redirect/ }));
      await frame.getByRole("button", { name: /^Hosts Redirect/ }).click();
      await settled(frame);
      await frame.getByRole("heading", { name: "Hosts Redirect", exact: true }).waitFor();
      await click(frame, "Back");
      await settled(frame);
      assert.equal(
        await frame.evaluate(() => history.state.entries.at(-1).route),
        "search-results",
      );
      await click(frame, "Back");
      await settled(frame);
      assert.equal(
        await frame.getByRole("button", { name: /^YouTube ReVanced/ }).count(),
        1,
      );
      await frame.evaluate(() => history.forward());
      await frame.waitForFunction(
        () => history.state.entries.at(-1).route === "search-results",
      );
      await settled(frame);
      assert.equal(
        await frame.getByRole("button", { name: "hosts", exact: true }).count(),
        1,
      );
      assert.equal(
        await frame.getByRole("button", { name: /^Hosts Redirect/ }).count(),
        1,
      );
      assert.equal(
        await frame.getByRole("button", { name: /^YouTube ReVanced/ }).count(),
        0,
      );
      await click(frame, "Back");
      await settled(frame);
      await click(frame, search);
      await settled(frame);
      assert.equal(await frame.getByRole("textbox").inputValue(), "");
      const noMatch = recent().filter({ hasText: "no-such-wear-module" });
      await historyGesture(page, noMatch, "right-edge");
      assert.equal(
        await noMatch.locator(".wear-reveal").getAttribute("data-open"),
        "true",
      );
      assert.deepEqual(await history(), ["hosts", "no-such-wear-module"]);
      await page.screenshot({
        path: join(output, `history-delete-${diameter}-${locale}.png`),
      });
      await noMatch
        .getByRole("button", { name: zh ? "删除" : "Delete", exact: true })
        .click();
      await noMatch.waitFor({ state: "detached" });
      assert.deepEqual(await history(), ["hosts"]);
      const hosts = recent().filter({ hasText: "hosts" });
      await historyGesture(page, hosts, "hold");
      assert.equal(await hosts.locator(".wear-reveal").getAttribute("data-open"), "true");
      assert.deepEqual(await history(), ["hosts"]);
      await hosts
        .getByRole("button", { name: zh ? "删除" : "Delete", exact: true })
        .click();
      await hosts.waitFor({ state: "detached" });
      assert.deepEqual(await history(), []);
      for (let i = 0; i < (diameter === 192 && zh ? 11 : 1); i++) {
        await frame.getByRole("textbox").fill(`query-${i}`);
        await click(frame, submit);
        await settled(frame);
        await click(frame, `query-${i}`);
        await settled(frame);
      }
      assert.deepEqual(
        await history(),
        diameter === 192 && zh
          ? Array.from({ length: 10 }, (_, i) => `query-${10 - i}`)
          : ["query-0"],
      );
      await page.reload();
      const reloaded = page.frames().find((f) => f.parentFrame());
      await reloaded.waitForFunction(
        () =>
          document.querySelector(".hm-wear-hero") &&
          !document.querySelector(".hm-wear-loading"),
      );
      await selectPage(reloaded, page, 2);
      await click(reloaded, search);
      await settled(reloaded);
      assert.equal(
        await reloaded.locator(".hm-search-history-row").count(),
        diameter === 192 && zh ? 10 : 1,
      );
      assert.deepEqual(errors, []);
      await page.close();
      console.log(
        "PASS Wear Manager search input, advanced, history, results, deletion and Back",
        diameter,
        locale,
      );
    }
  }
  for (const diameter of [192, 204, 240]) {
    const { page, frame, errors } = await setup(diameter, 0.6, "zh-CN");
    const active = frame.locator(".wear-pane[data-active=true]");
    const edge = active.locator(".wear-screen-edge button");
    const viewport = active.locator(".wear-list-viewport");
    for (const index of [0, 1, 2, 3]) {
      await selectPage(frame, page, index);
      const heading = await active.locator(".hm-page-heading").boundingBox();
      assert.ok(heading.y >= 37.5, `title inside clock clearance: ${heading.y}dp`);
      await page.screenshot({ path: join(output, `main-${index}-${diameter}.png`) });
      if (index >= 2) {
        assert.equal(await active.locator(".wear-screen-edge").count(), 0);
        continue;
      }
      assert.equal(await edge.getAttribute("data-collapsed"), "true");
      await viewport.evaluate((el) => {
        el.scrollTop = el.scrollHeight;
      });
      await edge.waitFor();
      assert.ok((await edge.boundingBox()).height >= 48);
      assert.equal(await frame.locator(".wear-page-indicator").isVisible(), false);
      await page.screenshot({ path: join(output, `edge-${index}-${diameter}.png`) });
      await viewport.evaluate((el) => {
        el.scrollTop = 0;
      });
      await edge.waitFor({ state: "hidden" });
    }
    assert.deepEqual(errors, []);
    await page.close();
  }
  console.log("PASS scroll-aware edge actions and no reserved edge on modules/info");

  {
    const { page, frame, errors } = await setup(240, 0.6);
    assert.deepEqual(
      await frame.locator(".wear-pane .hm-page-heading").allTextContents(),
      ["Hybrid Mount", "Config", "Modules", "Info"],
    );
    assert.match(
      await frame.locator('[data-wear-page-index="1"]').textContent(),
      /Default Backend.*OverlayFS/s,
    );
    assert.match(
      await frame.locator('[data-wear-page-index="2"]').textContent(),
      /Hosts Redirect/,
    );
    assert.match(
      await frame.locator('[data-wear-page-index="3"]').textContent(),
      /Hybrid Mount/,
    );
    const touch = await page.context().newCDPSession(page);
    await touch.send("Input.dispatchTouchEvent", {
      type: "touchStart",
      touchPoints: [{ x: 180, y: 120 }],
    });
    await touch.send("Input.dispatchTouchEvent", {
      type: "touchMove",
      touchPoints: [{ x: 40, y: 120 }],
    });
    await frame.locator('.wear-pager[data-dragging="true"]').waitFor();
    assert.equal(
      await frame
        .locator('.wear-pane[data-active="true"]')
        .getAttribute("data-wear-page-index"),
      "0",
    );
    const destination = await frame
      .locator('[data-wear-page-index="1"] .hm-config-screen .hm-manager-row')
      .first()
      .boundingBox();
    assert.ok(destination.x > 0 && destination.x < 240);
    await page.screenshot({ path: join(output, "first-swipe-in-progress.png") });
    await touch.send("Input.dispatchTouchEvent", {
      type: "touchEnd",
      touchPoints: [],
    });
    await frame.locator('[data-wear-page-index="1"][data-active="true"]').waitFor();
    assert.deepEqual(errors, []);
    await page.close();
    console.log("PASS all main pages loaded at startup and first swipe destination");
  }

  for (const diameter of [192, 240]) {
    for (const scale of [0.6, 0.8, 1]) {
      const { page, frame, errors } = await setup(diameter, scale);
      await selectPage(frame, page, 1);
      const backend = frame.getByRole("button", {
        name: "Default Backend OverlayFS",
        exact: true,
      });
      await center(backend);
      const target = await backend.evaluate(
        (element) => element.getBoundingClientRect().height,
      );
      assert.ok(
        target * scale >= 47.9,
        `target ${target * scale}dp at ${diameter}/${scale}`,
      );
      assert.equal(
        await frame.locator("md-dialog, md-switch, md-outlined-text-field").count(),
        0,
      );
      const history = await frame.evaluate(() => window.history.length);
      await backend.click();
      await frame.getByRole("radio", { name: "Magic Mount", exact: true }).waitFor();
      assert.equal(await frame.evaluate(() => window.history.length), history + 1);
      await frame.getByRole("radio", { name: "Magic Mount", exact: true }).click();
      await frame
        .getByRole("button", { name: "Default Backend Magic Mount", exact: true })
        .waitFor();
      await settled(frame);
      await click(frame, "Overlay Storage Mode Ext4 image");
      await frame.getByRole("radio", { name: "Tmpfs", exact: true }).click();
      await frame
        .getByRole("button", { name: "Overlay Storage Mode Tmpfs", exact: true })
        .waitFor();
      await settled(frame);
      const draft = "/data/adb/wear-draft/modules-with-a-long-directory-name-for-testing";
      const directory = frame.getByRole("textbox", { name: "Module Directory" });
      const beforeEdit = await frame.evaluate(() => window.history.length);
      await center(directory);
      await frame.locator(".hm-directory .wear-surface-title").click();
      assert.ok(await directory.evaluate((el) => el === document.activeElement));
      await directory.fill(draft);
      await directory.press("Enter");
      assert.equal(await frame.evaluate(() => window.history.length), beforeEdit);
      assert.ok(await directory.evaluate((el) => el !== document.activeElement));
      await selectPage(frame, page, 0);
      await selectPage(frame, page, 1);
      assert.equal(await directory.inputValue(), draft);
      assert.match(await frame.locator(".hm-config-screen").textContent(), /Tmpfs/);
      await click(frame, "Save Config");
      await frame
        .getByRole("status")
        .filter({ hasText: "Configuration saved" })
        .waitFor();
      await click(frame, "Reset");
      await frame.getByRole("alertdialog").waitFor();
      await frame.evaluate(() => history.back());
      await frame.getByRole("alertdialog").waitFor({ state: "hidden" });
      assert.equal(await directory.inputValue(), draft);
      assert.match(await frame.locator(".hm-config-screen").textContent(), /Tmpfs/);
      await frame
        .locator('.wear-pane[data-active="true"] .wear-list-viewport')
        .evaluate((element) => {
          element.scrollTop = 0;
        });
      await page.waitForTimeout(450);
      const clock = await frame
        .locator(".wear-time svg text")
        .evaluate((element) => element.getBoundingClientRect().y);
      assert.ok(clock >= 0, `clipped clock: ${clock}`);
      assert.ok(
        await directory.evaluate((element) => {
          const lineHeight = parseFloat(getComputedStyle(element).lineHeight);
          return (
            element.offsetHeight > lineHeight &&
            element.scrollHeight <= element.clientHeight + 1 &&
            element.scrollWidth === element.clientWidth
          );
        }),
        `long path wraps without overflow at ${diameter}dp / ${scale}`,
      );
      await frame.locator(".hm-wear-toast").waitFor({ state: "detached" });
      await page.screenshot({ path: join(output, `config-${diameter}-${scale}.png`) });
      assert.deepEqual(errors, []);
      await page.close();
      console.log(
        `PASS size, selection, drafts, history and clock: ${diameter}dp / ${scale}`,
      );
    }
  }

  for (const diameter of [192, 240]) {
    for (const locale of ["zh-CN", "en-US"]) {
      const { page, frame, errors } = await setup(diameter, 0.6, locale);
      const status = frame.locator('.wear-pane[data-active="true"]');
      const hero = status.locator(".hm-wear-hero");
      const statusErrors = locale === "zh-CN" ? "出现问题" : "Something went wrong";
      const cardBackground = (card) =>
        card
          .locator(".wear-card-face")
          .evaluate((face) => getComputedStyle(face).backgroundColor);
      const neutralBackground = await cardBackground(
        status.locator(".hm-metric-card").first(),
      );
      assert.equal(await hero.getAttribute("data-status"), "abnormal");
      const badge = hero.locator(".hm-health");
      await badge.locator(".hm-manager-icon").waitFor();
      const abnormalBackground = await cardBackground(hero);
      assert.notEqual(abnormalBackground, neutralBackground);
      assert.equal(await status.getByText(statusErrors, { exact: true }).count(), 0);
      await page.screenshot({
        path: join(output, `status-abnormal-${diameter}-${locale}.png`),
      });
      await status
        .getByRole("button", {
          name: locale === "zh-CN" ? /运行异常/ : /Needs attention/,
        })
        .click();
      await frame.getByRole("heading", { name: statusErrors, exact: true }).waitFor();
      await frame
        .getByText(locale === "zh-CN" ? "模块挂载失败" : "A module failed to mount", {
          exact: false,
        })
        .waitFor();
      const errorBackground = await frame
        .locator('.wear-alert[data-tone="error"] .wear-surface-visual')
        .evaluate((face) => getComputedStyle(face).backgroundColor);
      assert.equal(abnormalBackground, errorBackground);
      await click(frame, "Back");
      await settled(frame);
      await frame.evaluate(async () => {
        const { MockAPI } = await import("/src/lib/api.mock.ts");
        const { sysStore } = await import("/src/lib/stores/sysStore.ts");
        const getStatus = MockAPI.getStatus;
        MockAPI.getStatus = async () => ({
          ...(await getStatus()),
          storage_mode: "ext4",
          mount_error_modules: [],
          mount_error_reasons: {},
        });
        await sysStore.loadStatus();
      });
      await status.getByRole("heading", { name: "Hybrid Mount", exact: true }).waitFor();
      assert.equal(await hero.getAttribute("data-status"), "working");
      assert.equal(await badge.locator(".hm-manager-icon").count(), 0);
      assert.equal(
        await badge.evaluate((el) => getComputedStyle(el).borderRadius.endsWith("%")),
        false,
      );
      assert.equal(await hero.evaluate((card) => card.tagName), "ARTICLE");
      assert.notEqual(await cardBackground(hero), neutralBackground);
      assert.match(
        await hero.locator(".hm-hero-version").textContent(),
        /v6\.0\.0-mock.*2/,
      );
      const [modules, source] = await Promise.all(
        (await status.locator(".hm-metric-card").all()).map((card) => card.boundingBox()),
      );
      assert.equal(modules.y, source.y, `metric columns at ${diameter}dp ${locale}`);
      assert.ok(modules.x > 0 && source.x + source.width < diameter);
      const longest =
        locale === "zh-CN" ? "Ext4 镜像 · Magic · VFS" : "Ext4 image · Magic · VFS";
      const backend = hero.locator(".hm-hero-backend");
      assert.equal(await backend.textContent(), longest);
      const lines = await backend.evaluate((element) =>
        Math.round(
          element.offsetHeight / parseFloat(getComputedStyle(element).lineHeight),
        ),
      );
      assert.ok(
        lines <= (diameter === 192 ? 3 : 2),
        `${lines} backend lines at ${diameter}dp ${locale}`,
      );
      await page.screenshot({ path: join(output, `status-${diameter}-${locale}.png`) });
      await frame.evaluate(async () => {
        const { sysStore } = await import("/src/lib/stores/sysStore.ts");
        sysStore.state.failed_stage = "mount";
      });
      assert.equal(await hero.getAttribute("data-status"), "abnormal");
      assert.equal(await hero.evaluate((card) => card.tagName), "ARTICLE");
      assert.equal(await cardBackground(hero), errorBackground);
      assert.deepEqual(errors, []);
      await page.close();
      console.log("PASS compact status summary", diameter, locale);
    }
  }

  for (const locale of ["zh-CN", "en-US"]) {
    const { page, frame, errors } = await setup(192, 0.6, locale, "reduce");
    await selectPage(frame, page, 1);
    const backend = frame.getByRole("button", {
      name: locale === "zh-CN" ? "默认后端 OverlayFS" : "Default Backend OverlayFS",
      exact: true,
    });
    await center(backend);
    await backend.click();
    await frame.getByRole("radio", { name: "Magic Mount", exact: true }).waitFor();
    await page.keyboard.press("Escape");
    await backend.waitFor();
    assert.equal(
      await backend.evaluate((element) => document.activeElement === element),
      true,
    );
    await frame.evaluate(() => {
      document.querySelector(".wear-app").style.setProperty("--wear-font-scale", "1.5");
    });
    await center(backend);
    const overflow = await backend.evaluate(
      (element) => element.scrollWidth > element.clientWidth + 1,
    );
    assert.equal(overflow, false);
    const transform = await frame
      .locator('.wear-pane[data-active="true"] .wear-list-item')
      .nth(1)
      .evaluate((element) =>
        getComputedStyle(element).getPropertyValue("--wear-item-scale"),
      );
    assert.equal(Number(transform), 1);
    await page.screenshot({ path: join(output, `large-text-${locale}.png`) });
    await frame.evaluate(() =>
      window.dispatchEvent(
        new CustomEvent("wear-environment-change", {
          detail: { version: 1, scale: 0.8, round: false },
        }),
      ),
    );
    await frame.waitForFunction(
      () => document.querySelector(".wear-frame").dataset.round === "false",
    );
    assert.equal(
      await frame
        .locator(".wear-app")
        .evaluate((element) => getComputedStyle(element).getPropertyValue("--wear-unit")),
      "1.25px",
    );
    assert.equal(await frame.locator(".wear-time svg").count(), 0);
    assert.deepEqual(errors, []);
    await page.close();
  }
  console.log(
    "PASS Escape and focus restoration, large text, reduced motion and host changes",
  );

  {
    const { page, frame, errors } = await setup(240, 0.6);
    const reboot = frame.getByRole("button", { name: "Reboot", exact: true });
    const dialog = frame.getByRole("alertdialog");
    const commands = [];
    page.on("console", (message) => {
      if (message.text() === "[MockAPI] reboot") commands.push(message.text());
    });
    await center(reboot);
    const scroll = await frame
      .locator('.wear-pane[data-active="true"] .wear-list-viewport')
      .evaluate((element) => element.scrollTop);
    const resets = await frame.evaluate(() => window.wearRotaryResets);
    await reboot.click();
    await dialog.waitFor();
    assert.equal(await frame.evaluate(() => window.wearRotaryResets), resets + 1);
    assert.equal(await dialog.evaluate((element) => element.matches(":modal")), true);
    assert.equal(await frame.locator(".wear-navigation-entry").count(), 1);
    await page.keyboard.press("Escape");
    await dialog.waitFor({ state: "hidden" });
    assert.equal(await frame.evaluate(() => window.wearRotaryResets), resets + 2);
    assert.equal(
      await reboot.evaluate((element) => document.activeElement === element),
      true,
    );
    assert.equal(
      await frame
        .locator('.wear-pane[data-active="true"] .wear-list-viewport')
        .evaluate((element) => element.scrollTop),
      scroll,
    );
    await reboot.click();
    await dialog.waitFor();
    await frame.evaluate(() => history.back());
    await dialog.waitFor({ state: "hidden" });
    assert.deepEqual(commands, []);
    await reboot.click();
    await dialog.waitFor();
    await dialog.getByRole("button", { name: "Reboot", exact: true }).click();
    await dialog.waitFor({ state: "hidden" });
    assert.deepEqual(commands, ["[MockAPI] reboot"]);
    assert.deepEqual(errors, []);
    await page.close();
    console.log("PASS modal confirmation, focus, scroll, Back and one-shot action");
  }

  {
    const { page, frame, errors } = await setup(240, 0.6);
    await click(frame, "System Details");
    await settled(frame);
    const resets = await frame.evaluate(() => window.wearRotaryResets);
    const preview = await frame.locator(".wear-navigation").evaluate(async (element) => {
      const current = element.querySelector(':scope > [data-active="true"]');
      for (const phase of ["progress", "cancel", "commit"]) {
        window.dispatchEvent(
          new CustomEvent("wear-back-gesture", {
            detail: { phase, progress: 0.5, edge: 0 },
          }),
        );
      }
      await new Promise((resolve) => requestAnimationFrame(resolve));
      const transform = new DOMMatrix(getComputedStyle(current).transform);
      return {
        shift: transform.m41,
        scale: transform.m11,
        depth: history.state.entries.length,
      };
    });
    assert.ok(Math.abs(preview.shift) < 1);
    assert.ok(Math.abs(preview.scale - 1) < 0.01);
    assert.equal(preview.depth, 2);
    await frame.evaluate(() => history.back());
    await settled(frame);
    assert.equal(await frame.evaluate(() => history.state.entries.length), 1);
    assert.equal(await frame.evaluate(() => window.wearRotaryResets), resets + 1);
    await selectPage(frame, page, 1);
    assert.equal(await frame.evaluate(() => window.wearRotaryResets), resets + 2);
    const pane = frame.locator('.wear-pane[data-wear-page-index="2"]');
    const style = await pane.evaluate((e) => ({
      scale: new DOMMatrix(getComputedStyle(e).transform).m11,
      scrim: getComputedStyle(e, "::after").content,
    }));
    assert.deepEqual(style, { scale: 1, scrim: "none" });
    await selectPage(frame, page, 2);
    const viewport = frame.locator('.wear-pane[data-active="true"] .wear-list-viewport');
    await frame.evaluate(async () => {
      const { API } = await import("/src/lib/api.ts");
      const { moduleStore } = await import("/src/lib/stores/moduleStore.ts");
      const sample = (await API.scanModules()).find(
        (module) => module.id === "hosts-redirect",
      );
      API.scanModules = async () =>
        Array.from({ length: 120 }, (_, i) => ({
          ...sample,
          id: "test-module-" + i,
          name: "Test Module " + String(i).padStart(3, "0"),
        }));
      await moduleStore.loadModules();
    });
    const module = (name) =>
      frame.getByRole("button", { name: new RegExp("^Test Module " + name) });
    await module("000").waitFor();
    const rowStyle = (locator) =>
      locator
        .locator(".wear-button-icon")
        .evaluate((e) => getComputedStyle(e).backgroundColor);
    assert.equal(
      await rowStyle(frame.getByRole("button", { name: "Search modules", exact: true })),
      "rgba(0, 0, 0, 0)",
    );
    await module("000").locator(".hm-badge").waitFor();
    assert.ok((await viewport.locator(".wear-virtual-row").count()) < 24);
    await viewport.evaluate((e) => {
      e.scrollTop = e.scrollHeight;
    });
    await module("119").waitFor();
    assert.ok((await viewport.locator(".wear-virtual-row").count()) < 24);
    await center(module("119"));
    await module("119").click();
    await frame.getByRole("heading", { name: "Test Module 119" }).waitFor();
    await frame.evaluate(() => history.back());
    await settled(frame);
    await module("119").waitFor();
    assert.deepEqual(errors, []);
    await page.close();
    console.log(
      "PASS ordinary Back, rotary resets, light pager and bounded module rendering",
    );
  }

  const { page, frame, errors } = await setup(240, 0.6);
  await selectPage(frame, page, 2);
  await frame.getByRole("button", { name: /^Hosts Redirect/ }).waitFor();
  const module = frame.getByRole("button", { name: /^Hosts Redirect/ });
  await center(module);
  await module.click();
  await frame.getByRole("heading", { name: "Hosts Redirect" }).waitFor();
  await click(frame, "Unload");
  await frame.getByRole("button", { name: "Load", exact: true }).waitFor();
  await click(frame, "Load");
  await frame.getByRole("button", { name: "Unload", exact: true }).waitFor();
  await openRules(frame);
  await click(frame, "Add path rule");
  const editor = frame.getByRole("textbox");
  assert.equal(await editor.inputValue(), "");
  await click(frame, "Add path rule");
  await frame
    .getByRole("alert")
    .filter({ hasText: "Enter a relative file path" })
    .waitFor();
  assert.equal(await editor.getAttribute("aria-invalid"), "true");
  assert.equal(await editor.evaluate((e) => e.form.noValidate), true);
  await frame.getByRole("textbox").fill("/system/etc/wear-test");
  await click(frame, "Mode OverlayFS");
  await settled(frame);
  const magic = frame.getByRole("radio", { name: "Magic Mount", exact: true });
  await center(magic);
  await magic.click();
  await settled(frame);
  assert.equal(await frame.getByRole("textbox").inputValue(), "/system/etc/wear-test");
  await click(frame, "Add path rule");
  await settled(frame);
  await frame.evaluate(() => history.forward());
  await editor.waitFor();
  assert.equal(await editor.inputValue(), "system/etc/wear-test");
  await frame.getByRole("button", { name: "Mode Magic Mount" }).waitFor();
  await click(frame, "Back");
  await settled(frame);
  await click(frame, "system/etc/wear-test Magic Mount");
  await settled(frame);
  assert.equal(await magic.isChecked(), true);
  const vfs = frame.getByRole("radio", { name: "VFS", exact: true });
  await center(vfs);
  await vfs.click();
  assert.equal(await vfs.isChecked(), true);
  await click(frame, "Back");
  await click(frame, "Back");
  await click(frame, "Back");
  await center(module);
  await module.click();
  await settled(frame);
  await openRules(frame);
  assert.equal(
    await frame.getByRole("button", { name: "system/etc/wear-test VFS" }).count(),
    1,
  );
  await click(frame, "Back");
  await settled(frame);
  await click(frame, "Save Changes");
  await frame.getByRole("status").filter({ hasText: "Module rules saved" }).waitFor();
  await click(frame, "Back");
  await click(frame, "Search modules");
  await frame
    .locator(".wear-navigation-transition-enter-active")
    .waitFor({ state: "detached" });
  await frame.getByRole("textbox").fill("hosts");
  await click(frame, "Search");
  await frame.getByRole("button", { name: /^Hosts Redirect/ }).waitFor();
  assert.equal(await frame.getByRole("button", { name: /^YouTube ReVanced/ }).count(), 0);
  assert.equal(await frame.getByRole("button", { name: /^Hosts Redirect/ }).count(), 1);
  await click(frame, "Back");
  await frame.getByRole("heading", { name: "Modules", exact: true }).waitFor();
  await selectPage(frame, page, 1);
  const viewport = frame.locator('.wear-pane[data-active="true"] .wear-list-viewport');
  await viewport.evaluate((element) => {
    element.scrollTop = 0;
  });
  await page.mouse.move(120, 120);
  await page.mouse.wheel(0, 120);
  await frame.waitForFunction(
    () =>
      document.querySelector('.wear-pane[data-active="true"] .wear-list-viewport')
        .scrollTop > 0,
  );
  assert.equal(
    await frame
      .locator('.wear-pane[data-active="true"]')
      .getAttribute("data-wear-page-index"),
    "1",
  );
  await selectPage(frame, page, 3);
  const install = frame.getByRole("button", { name: /^Install State/ });
  await center(install);
  await install.click();
  await frame.getByRole("heading", { name: "Install State", exact: true }).waitFor();
  assert.match(
    await frame.locator('.wear-navigation-entry[data-active="true"]').textContent(),
    /CLI binary/,
  );
  await click(frame, "Back");
  await frame.locator(".hm-brand-header").waitFor();
  assert.deepEqual(errors, []);
  await page.close();
  console.log(
    "PASS runtime load/unload, path drafts, rule save, search and wheel scrolling",
  );
} finally {
  await browser.close();
  await server.close();
}
