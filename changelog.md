
## v6.3.0



### <!-- 1 --> Features

- `vfs` Port upstream kernel fixes and add Android 17 LKM target

- `webui` Add a Wear OS layout and improve module scan feedback

- `wear` Publish dedicated ARM Wear package alongside normal releases

- `wear` Include x86_64 in build and installation

- `mount` Add Lua 5.5.1 custom mount hooks Load scripts from /data/adb/hybrid-mount/lua/ at boot. API 1 lets before() and after() queue bind_mount, overlay_mount and vfs_mount requests around the regular module mounts. Let API 2 scripts skip modules, block or remove paths, replace sources and use change_mount(path, mode) to route a module file or subtree to VFS, OverlayFS or Magic Mount. Save these edits in the boot ledger so VFS hot load and reload apply the same path rules. Thanks to the meta-magic_mount-rs contributors for the versioned Lua script headers and boot callbacks that inspired this implementation. https://github.com/Tools-cx-app/meta-magic_mount-rs/commit/f01a8a9dafc8cea3c9af38edaac51fa993cea629

- `vfs` Support NoMount 24 and sync VFS fixes through 06873ee3 Negotiate multi-page batches with a read-only probe. Preserve the hm1 ABI while correcting directory iteration, proxy sizes and rule materialization. Refresh all eight arm64 modules and their digests.



### <!-- 2 --> Fixes

- `xtask` Avoid string allocations in ZIP assertions

- `vfs` Harden rule registration, runtime status and prebuilt packaging Defer xattr table reclamation, reject virtual backing sources and rebuild all eight GKI targets. Verify shipped modules before packaging, correct hot-operation eligibility and stale module state, and streamline the project documentation.

- `ci` Run Cargo dependency audit without Checks API

- `webui` Detect Wear devices through Android shell

- `deps` Remove vulnerable minimatch from WebUI tooling

- `deps` Update url to address RUSTSEC-2026-0592

- `module` Use getevent -qlc 1 for volume key detection (#529) This PR fixes an issue where volume key selection during fresh installation does not respond on Android 9 and earlier, causing the setup prompt to always time out and fall back to the default OverlayFS mode. On Android 9 and below, `getevent` buffers its stdout when redirected to a pipe, so terminating `getevent -l` via `timeout` drops pending key events before the script can capture them. Updating the call to `getevent -qlc 1` allows `getevent` to exit cleanly and flush its output immediately upon receiving an event, enabling the existing polling loop to reliably detect volume key presses across Android versions. Tested and verified working on Android 8.1.

- `deps` Bump tokio from 1.54.1 to 1.54.2 in the crates-patch group (#536) Bumps the crates-patch group with 1 update: [tokio](https://github.com/tokio-rs/tokio). Updates `tokio` from 1.54.1 to 1.54.2 <details> <summary>Release notes</summary> <p><em>Sourced from <a href="https://github.com/tokio-rs/tokio/releases">tokio's releases</a>.</em></p> <blockquote> <h2>Tokio v1.54.2</h2> <h1>1.54.2 (December 11th, 2026)</h1> <h3>Fixed</h3> <ul> <li>rt: abort if dropping a caught panic payload panics (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8869">#8869</a>)</li> <li>rt: handle panicking join wakers in task harness (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8867">#8867</a>)</li> <li>rt: handle panicking <code>LocalSet</code> waker in <code>wake_by_val</code> (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8870">#8870</a>)</li> <li>rt: keep <code>current_thread</code> driver when a waker panics during park (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8880">#8880</a>)</li> <li>rt: keep <code>JOIN_WAKER</code> consistent when replacing waker panics (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8868">#8868</a>)</li> </ul> <h3>Fixed (unstable)</h3> <ul> <li>io: release cancelled <code>io_uring</code> resources outside the ring lock (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8785">#8785</a>)</li> <li>rt: fix <code>io_uring</code> shutdown errors (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8634">#8634</a>)</li> </ul> <p><a href="https://redirect.github.com/tokio-rs/tokio/issues/8634">#8634</a>: <a href="https://redirect.github.com/tokio-rs/tokio/pull/8634">tokio-rs/tokio#8634</a> <a href="https://redirect.github.com/tokio-rs/tokio/issues/8785">#8785</a>: <a href="https://redirect.github.com/tokio-rs/tokio/pull/8785">tokio-rs/tokio#8785</a> <a href="https://redirect.github.com/tokio-rs/tokio/issues/8867">#8867</a>: <a href="https://redirect.github.com/tokio-rs/tokio/pull/8867">tokio-rs/tokio#8867</a> <a href="https://redirect.github.com/tokio-rs/tokio/issues/8868">#8868</a>: <a href="https://redirect.github.com/tokio-rs/tokio/pull/8868">tokio-rs/tokio#8868</a> <a href="https://redirect.github.com/tokio-rs/tokio/issues/8869">#8869</a>: <a href="https://redirect.github.com/tokio-rs/tokio/pull/8869">tokio-rs/tokio#8869</a> <a href="https://redirect.github.com/tokio-rs/tokio/issues/8870">#8870</a>: <a href="https://redirect.github.com/tokio-rs/tokio/pull/8870">tokio-rs/tokio#8870</a> <a href="https://redirect.github.com/tokio-rs/tokio/issues/8880">#8880</a>: <a href="https://redirect.github.com/tokio-rs/tokio/pull/8880">tokio-rs/tokio#8880</a></p> </blockquote> </details> <details> <summary>Commits</summary> <ul> <li><a href="https://github.com/tokio-rs/tokio/commit/6eb667dfcfb290b906e40949bb2eccf27a6212fc"><code>6eb667d</code></a> chore: prepare Tokio v1.54.2 (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8904">#8904</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/3236e2d32516fafcd08853c10db0d78b9ebc6d69"><code>3236e2d</code></a> Merge 'tokio-1.53.4' into 'tokio-1.54.x' (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8903">#8903</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/4184a654c19d0abd5e8a6ba5c8f1c4820b5acdb9"><code>4184a65</code></a> chore: prepare Tokio v1.53.4 (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8902">#8902</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/8431ca2e312bc43544928059c1c1f032fa5e8e5e"><code>8431ca2</code></a> Merge 'tokio-1.51.7' into 'tokio-1.53.x' (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8901">#8901</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/f285e0215ffe334fe135fdfa0ed757a364de9ba6"><code>f285e02</code></a> chore: prepare Tokio v1.51.7 (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8900">#8900</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/9d7d6cc42b1a70fc716d70f01670eee579245a5c"><code>9d7d6cc</code></a> ci: update serde_json in Cargo.lock (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8906">#8906</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/d4bd70649617552125439d94ed04304624f75d78"><code>d4bd706</code></a> rt: keep current_thread driver when a waker panics during park (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8880">#8880</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/65c329b2eee0eb62dec4754749f0f9cf30e5874b"><code>65c329b</code></a> rt: handle panicking <code>LocalSet</code> waker in <code>wake_by_val</code> (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8870">#8870</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/9350ba3213cdb066b88c9327cd116da84c4f761e"><code>9350ba3</code></a> rt: handle panicking join wakers in task harness (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8867">#8867</a>)</li> <li><a href="https://github.com/tokio-rs/tokio/commit/82e70af0bf9c6cf5012461e9ac0dfcba179435d9"><code>82e70af</code></a> rt: keep JOIN_WAKER consistent when replacing waker panics (<a href="https://redirect.github.com/tokio-rs/tokio/issues/8868">#8868</a>)</li> <li>Additional commits viewable in <a href="https://github.com/tokio-rs/tokio/compare/tokio-1.54.1...tokio-1.54.2">compare view</a></li> </ul> </details> <br /> [![Dependabot compatibility score](https://dependabot-badges.githubapp.com/badges/compatibility_score?dependency-name=tokio&package-manager=cargo&previous-version=1.54.1&new-version=1.54.2)](https://docs.github.com/en/github/managing-security-vulnerabilities/about-dependabot-security-updates#about-compatibility-scores) Dependabot will resolve any conflicts with this PR as long as you don't alter it yourself. You can also trigger a rebase manually by commenting `@dependabot rebase`. [//]: # (dependabot-automerge-start) [//]: # (dependabot-automerge-end) --- <details> <summary>Dependabot commands and options</summary> <br /> You can trigger Dependabot actions by commenting on this PR: - `@dependabot rebase` will rebase this PR - `@dependabot recreate` will recreate this PR, overwriting any edits that have been made to it - `@dependabot show <dependency name> ignore conditions` will show all of the ignore conditions of the specified dependency - `@dependabot ignore <dependency name> major version` will close this group update PR and stop Dependabot creating any more for the specific dependency's major version (unless you unignore this specific dependency's major version or upgrade to it yourself) - `@dependabot ignore <dependency name> minor version` will close this group update PR and stop Dependabot creating any more for the specific dependency's minor version (unless you unignore this specific dependency's minor version or upgrade to it yourself) - `@dependabot ignore <dependency name>` will close this group update PR and stop Dependabot creating any more for the specific dependency (unless you unignore this specific dependency or upgrade to it yourself) - `@dependabot unignore <dependency name>` will remove all of the ignore conditions of the specified dependency - `@dependabot unignore <dependency name> <ignore condition>` will remove the ignore condition of the specified dependency and ignore conditions </details> Signed-off-by: dependabot[bot] <support@github.com> Co-authored-by: dependabot[bot] <49699333+dependabot[bot]@users.noreply.github.com>

- `deps` Bump the webui-compatible group in /webui with 4 updates (#537) Bumps the webui-compatible group in /webui with 4 updates: [vue-i18n](https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n), [@types/node](https://github.com/DefinitelyTyped/DefinitelyTyped/tree/HEAD/types/node), [eslint](https://github.com/eslint/eslint) and [playwright](https://github.com/microsoft/playwright). Updates `vue-i18n` from 11.4.27 to 11.5.0 <details> <summary>Release notes</summary> <p><em>Sourced from <a href="https://github.com/intlify/vue-i18n/releases">vue-i18n's releases</a>.</em></p> <blockquote> <h2>v11.5.0</h2> <!-- raw HTML omitted --> <h2>Build</h2> <p>v11.5.0 is built with <a href="https://rolldown.rs">Rolldown</a> instead of Rollup (<a href="https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n/issues/2969">#2969</a>). The API and the type definitions do not change.</p> <ul> <li>The minified browser builds (<code>*.global.prod.js</code> and <code>*.esm-browser.prod.js</code>) are about 1.9% larger in total (about 1.5% with gzip).</li> <li>In the development CJS build of <code>@intlify/shared</code>, <code>mark</code> and <code>measure</code> are now getters, and cannot be reassigned.</li> </ul> <p>If you see any difference in behavior, please open an issue.</p> <h2>What's Changed</h2> <h3>🐛 Bug Fixes</h3> <ul> <li>fix(vue-i18n-core): do not overwrite the datetime formats with the number formats in the devtools inspector by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2978">intlify/vue-i18n#2978</a></li> </ul> <h3>📝️ Documentations</h3> <ul> <li>docs: show how to use the ES module build with an import map by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2976">intlify/vue-i18n#2976</a></li> </ul> <p><strong>Full Changelog</strong>: <a href="https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0">https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0</a></p> <h2>v11.5.0-beta.1</h2> <!-- raw HTML omitted --> <h2>Build</h2> <p>v11.5.0-beta.1 is built with <a href="https://rolldown.rs">Rolldown</a> instead of Rollup (<a href="https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n/issues/2969">#2969</a>). The API and the type definitions do not change.</p> <ul> <li>The minified browser builds (<code>*.global.prod.js</code> and <code>*.esm-browser.prod.js</code>) are about 1.9% larger in total (about 1.5% with gzip).</li> <li>In the development CJS build of <code>@intlify/shared</code>, <code>mark</code> and <code>measure</code> are now getters, and cannot be reassigned.</li> </ul> <p>If you see any difference in behavior, please open an issue.</p> <h2>What's Changed</h2> <h3>🐛 Bug Fixes</h3> <ul> <li>fix(vue-i18n-core): do not overwrite the datetime formats with the number formats in the devtools inspector by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2978">intlify/vue-i18n#2978</a></li> </ul> <h3>📝️ Documentations</h3> <ul> <li>docs: show how to use the ES module build with an import map by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2976">intlify/vue-i18n#2976</a></li> </ul> <p><strong>Full Changelog</strong>: <a href="https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0-beta.1">https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0-beta.1</a></p> <h2>v11.4.29</h2> <!-- raw HTML omitted --> <p><strong><code>escapeParameter</code> in local scopes</strong>: The local scopes (<code>useI18n()</code> with options, the <code>&lt;i18n&gt;</code> custom blocks of single-file components, and the <code>i18n</code> component option in the Legacy API) did not use <code>escapeParameter</code> (<code>escapeParameterHtml</code> in the Legacy API) of <code>createI18n()</code>, so the parameters of their translations were not escaped. They now use the setting of the global scope when they do not set it themselves, and a local scope with <code>escapeParameter: true</code> also escapes the parameters of the global messages that it falls back to. If you render these translations as text (<code>{{ t(...) }}</code>, <code>v-t</code>), the escaped characters now show as character references, as in the global scope. Set <code>escapeParameter: false</code> (<code>escapeParameterHtml: false</code> in the <code>i18n</code> component option) in the local scope, or <code>escapeParameter: false</code> in the call, for them. (<a href="https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n/issues/2962">#2962</a>)</p> <p><strong><code>useI18n()</code> in the Legacy API mode</strong>: In the Legacy API mode, a component without the <code>i18n</code> option or <code>&lt;i18n&gt;</code> custom blocks that makes a local scope with <code>useI18n()</code> now gives that scope to <code>&lt;i18n-t&gt;</code>, <code>&lt;i18n-n&gt;</code>, <code>&lt;i18n-d&gt;</code>, <code>v-t</code>, and <code>useI18n({ useScope: 'parent' })</code> of its children, as in the Composition API mode. They used the global scope before. (<a href="https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n/issues/2964">#2964</a>)</p> <h2>What's Changed</h2> <!-- raw HTML omitted --> </blockquote> <p>... (truncated)</p> </details> <details> <summary>Changelog</summary> <p><em>Sourced from <a href="https://github.com/intlify/vue-i18n/blob/v11.5.0/CHANGELOG.md">vue-i18n's changelog</a>.</em></p> <blockquote> <h1>v11.5.0 (2026-12-13T10:27:52.705Z)</h1> <p>This changelog is generated by <a href="https://github.com/intlify/vue-i18n/releases/tag/v11.5.0">GitHub Releases</a></p> <!-- raw HTML omitted --> <h2>What's Changed</h2> <h3>🐛 Bug Fixes</h3> <ul> <li>fix(vue-i18n-core): do not overwrite the datetime formats with the number formats in the devtools inspector by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2978">intlify/vue-i18n#2978</a></li> </ul> <h3>📝️ Documentations</h3> <ul> <li>docs: show how to use the ES module build with an import map by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2976">intlify/vue-i18n#2976</a></li> </ul> <p><strong>Full Changelog</strong>: <a href="https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0">https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0</a></p> <h1>v11.5.0-beta.1 (2026-12-12T12:21:11.632Z)</h1> <p>This changelog is generated by <a href="https://github.com/intlify/vue-i18n/releases/tag/v11.5.0-beta.1">GitHub Releases</a></p> <!-- raw HTML omitted --> <h2>What's Changed</h2> <h3>🐛 Bug Fixes</h3> <ul> <li>fix(vue-i18n-core): do not overwrite the datetime formats with the number formats in the devtools inspector by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2978">intlify/vue-i18n#2978</a></li> </ul> <h3>📝️ Documentations</h3> <ul> <li>docs: show how to use the ES module build with an import map by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2976">intlify/vue-i18n#2976</a></li> </ul> <p><strong>Full Changelog</strong>: <a href="https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0-beta.1">https://github.com/intlify/vue-i18n/compare/v11.4.29...v11.5.0-beta.1</a></p> <h1>v11.4.29 (2026-12-11T04:47:36.011Z)</h1> <p>This changelog is generated by <a href="https://github.com/intlify/vue-i18n/releases/tag/v11.4.29">GitHub Releases</a></p> <!-- raw HTML omitted --> <h2>What's Changed</h2> <h3>🐛 Bug Fixes</h3> <ul> <li>fix(vue-i18n-core): use escapeParameter of the global scope in local scopes by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2962">intlify/vue-i18n#2962</a></li> <li>fix(vue-i18n-core): keep the local scope of useI18n() in the Legacy API mode by <a href="https://github.com/kazupon"><code>@​kazupon</code></a> in <a href="https://redirect.github.com/intlify/vue-i18n/pull/2964">intlify/vue-i18n#2964</a></li> </ul> <p><strong>Full Changelog</strong>: <a href="https://github.com/intlify/vue-i18n/compare/v11.4.28...v11.4.29">https://github.com/intlify/vue-i18n/compare/v11.4.28...v11.4.29</a></p> <!-- raw HTML omitted --> </blockquote> <p>... (truncated)</p> </details> <details> <summary>Commits</summary> <ul> <li><a href="https://github.com/intlify/vue-i18n/commit/a7fd927d5fa8cceaaae0be0f284e9a00b836f0db"><code>a7fd927</code></a> release: v11.5.0</li> <li><a href="https://github.com/intlify/vue-i18n/commit/354653dec4d8750b8acc53af730fa994fab7e2e2"><code>354653d</code></a> release: v11.5.0-beta.1</li> <li><a href="https://github.com/intlify/vue-i18n/commit/a1f699475ec9e53171cfc0dab2da107ccb91f187"><code>a1f6994</code></a> docs: show how to use the ES module build with an import map (<a href="https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n/issues/2976">#2976</a>)</li> <li><a href="https://github.com/intlify/vue-i18n/commit/b3a4370b30498e6d8a8b21050a0dcfdea407a389"><code>b3a4370</code></a> build: switch to rolldown (<a href="https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n/issues/2969">#2969</a>)</li> <li><a href="https://github.com/intlify/vue-i18n/commit/33b3ab50ea8f930f3f79602a8ce0b9da4faadf6d"><code>33b3ab5</code></a> chore: split type-only re-exports into export type (<a href="https://github.com/intlify/vue-i18n/tree/HEAD/packages/vue-i18n/issues/2966">#2966</a>)</li> <li><a href="https://github.com/intlify/vue-i18n/commit/c054926b83e2fe87adcc427ad37405aa5ce17176"><code>c054926</code></a> release: v11.4.29</li> <li><a href="https://github.com/intlify/vue-i18n/commit/5821edc4173c6b4e3b560c36a05f521e71637ad6"><code>5821edc</code></a> release: v11.4.28</li> <li>See full diff in <a href="https://github.com/intlify/vue-i18n/commits/v11.5.0/packages/vue-i18n">compare view</a></li> </ul> </details> <br /> Updates `@types/node` from 26.6.11 to 26.6.12 <details> <summary>Commits</summary> <ul> <li>See full diff in <a href="https://github.com/DefinitelyTyped/DefinitelyTyped/commits/HEAD/types/node">compare view</a></li> </ul> </details> <br /> Updates `eslint` from 10.16.0 to 10.17.0 <details> <summary>Release notes</summary> <p><em>Sourced from <a href="https://github.com/eslint/eslint/releases">eslint's releases</a>.</em></p> <blockquote> <h2>v10.17.0</h2> <h2>Features</h2> <ul> <li><a href="https://github.com/eslint/eslint/commit/290ed4d276af2c263fb5dc3402bc7b6ec2749497"><code>290ed4d</code></a> feat: skip autofixes for rules suppressed in the suppressions file (<a href="https://redirect.github.com/eslint/eslint/issues/21358">#21358</a>) (sethamus)</li> <li><a href="https://github.com/eslint/eslint/commit/eb0edf1958bbc83d495c672bcc028dc7d285b7e4"><code>eb0edf1</code></a> feat: handle astral letters in <code>func-name-matching</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21498">#21498</a>) (sethamus)</li> <li><a href="https://github.com/eslint/eslint/commit/0360aa7980be6805660d9d3535e67758176a82ee"><code>0360aa7</code></a> feat: report <code>__proto__</code> in destructuring patterns in <code>no-proto</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21617">#21617</a>) (Pixel)</li> </ul> <h2>Bug Fixes</h2> <ul> <li><a href="https://github.com/eslint/eslint/commit/2bfbdbfac8be9ea3a1b7d625da0aeadf22fb7010"><code>2bfbdbf</code></a> fix: upgrade <code>eslint-scope</code> to version 9.1.3 (<a href="https://redirect.github.com/eslint/eslint/issues/21666">#21666</a>) (Francesco Trotta)</li> <li><a href="https://github.com/eslint/eslint/commit/2fbb04e9ba3566eb7160cd16c24c7805c0c07e5a"><code>2fbb04e</code></a> fix: separate <code>return</code> from <code>super()</code> in <code>constructor-super</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21644">#21644</a>) (Lê Văn Xuân Hoàn)</li> <li><a href="https://github.com/eslint/eslint/commit/3ee1e0c428240313b13bb70177531379dd92ce3a"><code>3ee1e0c</code></a> fix: prevent ASI issues in <code>arrow-body-style</code> autofix (<a href="https://redirect.github.com/eslint/eslint/issues/21528">#21528</a>) (Valentin)</li> <li><a href="https://github.com/eslint/eslint/commit/bb05bb18430439b577566b26b3915437e1683d15"><code>bb05bb1</code></a> fix: capitalized-comments autofix for HTML-like comments (<a href="https://redirect.github.com/eslint/eslint/issues/21648">#21648</a>) (Santhosh D)</li> <li><a href="https://github.com/eslint/eslint/commit/f1c75b611d862eadbab514df967d67db7f2e2210"><code>f1c75b6</code></a> fix: support <code>JSON</code> callbacks in <code>no-invalid-this</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21634">#21634</a>) (xbinaryx)</li> <li><a href="https://github.com/eslint/eslint/commit/5eb4e484b362db288e27ba3c2414ac306687fedf"><code>5eb4e48</code></a> fix: include --no-inline-config and --quiet in cache validity (<a href="https://redirect.github.com/eslint/eslint/issues/21448">#21448</a>) (bhabishnu)</li> <li><a href="https://github.com/eslint/eslint/commit/1a62ad452b1d7e5aa7bd523ea5c8f438d8a3f3e0"><code>1a62ad4</code></a> fix: match AST node type selectors case-insensitively (<a href="https://redirect.github.com/eslint/eslint/issues/21603">#21603</a>) (Lê Văn Xuân Hoàn)</li> <li><a href="https://github.com/eslint/eslint/commit/305477f809ca9818d9d2b2c8647a6359b5d2b337"><code>305477f</code></a> fix: handle AccessorProperty in astUtils (<a href="https://redirect.github.com/eslint/eslint/issues/21609">#21609</a>) (Shakil Ur Rehman)</li> <li><a href="https://github.com/eslint/eslint/commit/87b3e190dcb197971e4dce7741e5b9bbbeeca5a9"><code>87b3e19</code></a> fix: keep outer comma in no-unused-vars arrow param suggestion (<a href="https://redirect.github.com/eslint/eslint/issues/21544">#21544</a>) (Valentin)</li> <li><a href="https://github.com/eslint/eslint/commit/26d59893aad873e703ddd8f0b9e477c821e2f55e"><code>26d5989</code></a> fix: show whole astral character in <code>no-useless-escape</code> message (<a href="https://redirect.github.com/eslint/eslint/issues/21367">#21367</a>) (xbinaryx)</li> <li><a href="https://github.com/eslint/eslint/commit/36b6342136e7bbaad7b413d9107d21041fb11593"><code>36b6342</code></a> fix: handle <code>new</code> expressions in <code>no-shadow</code> <code>ignoreOnInitialization</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21630">#21630</a>) (bytedoe)</li> <li><a href="https://github.com/eslint/eslint/commit/95897cf4d34b1b962ff798d7b6e9708e0f1c055e"><code>95897cf</code></a> fix: preserve TypeScript <code>declare</code> in <code>one-var</code> autofix (<a href="https://redirect.github.com/eslint/eslint/issues/21525">#21525</a>) (Valentin)</li> <li><a href="https://github.com/eslint/eslint/commit/5e60b7028196e39a290ba84f189244b4670e71aa"><code>5e60b70</code></a> fix: prevent unsafe <code>eqeqeq</code> autofix for <code>typeof</code> comparisons (<a href="https://redirect.github.com/eslint/eslint/issues/21616">#21616</a>) (Pixel)</li> <li><a href="https://github.com/eslint/eslint/commit/8cdff472eda228ad2b3f98ec2f72f91f96cca74d"><code>8cdff47</code></a> fix: skip rule validation in inline comment when disabled with &quot;off&quot; (<a href="https://redirect.github.com/eslint/eslint/issues/21610">#21610</a>) (Lê Văn Xuân Hoàn)</li> <li><a href="https://github.com/eslint/eslint/commit/2c0c468a24da9c2f634fa1f756842858c392e6ad"><code>2c0c468</code></a> fix: preserve arrays in languageOptions in Config#toJSON() (<a href="https://redirect.github.com/eslint/eslint/issues/21614">#21614</a>) (Lê Văn Xuân Hoàn)</li> <li><a href="https://github.com/eslint/eslint/commit/c4c286beb47941702f2f424aff7c54dd59e241e1"><code>c4c286b</code></a> fix: add missing semicolon in <code>logical-assignment-operators</code> autofix (<a href="https://redirect.github.com/eslint/eslint/issues/21604">#21604</a>) (Pixel)</li> </ul> <h2>Documentation</h2> <ul> <li><a href="https://github.com/eslint/eslint/commit/aada8abbce6371a87fbc4b21426d7b3eec3f97b2"><code>aada8ab</code></a> docs: add fundraising campaign banner to every page (<a href="https://redirect.github.com/eslint/eslint/issues/21662">#21662</a>) (Nicholas C. Zakas)</li> <li><a href="https://github.com/eslint/eslint/commit/b171ea54e78584480fed819f703d6d5e76aa0426"><code>b171ea5</code></a> docs: clarify <code>varsIgnorePattern</code> does not apply to global comments (<a href="https://redirect.github.com/eslint/eslint/issues/21646">#21646</a>) (Francesco Trotta)</li> <li><a href="https://github.com/eslint/eslint/commit/438aa9fd57d51f9b09c3d34ad5850c5b2d676329"><code>438aa9f</code></a> docs: preserve message placeholders in formatter examples (<a href="https://redirect.github.com/eslint/eslint/issues/21605">#21605</a>) (Pixel)</li> </ul> <h2>Chores</h2> <ul> <li><a href="https://github.com/eslint/eslint/commit/58a47acb02ff40c153f5b297849b0bb03042558c"><code>58a47ac</code></a> chore: align AI disclosure templates (<a href="https://redirect.github.com/eslint/eslint/issues/21656">#21656</a>) (Nicholas C. Zakas)</li> <li><a href="https://github.com/eslint/eslint/commit/fe57bdc2c384c888f74a5fd3a0c415758848d107"><code>fe57bdc</code></a> chore: update the default visitor keys in <code>Traverser</code> JSDoc (<a href="https://redirect.github.com/eslint/eslint/issues/21649">#21649</a>) (electrohyun)</li> <li><a href="https://github.com/eslint/eslint/commit/44d2716c39750ffe37f710bad6cac7107f6bfb9a"><code>44d2716</code></a> test: cover <code>SourceCode#getTokenBefore()</code> and <code>getTokensBefore()</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21643">#21643</a>) (electrohyun)</li> <li><a href="https://github.com/eslint/eslint/commit/2b68d082ac8285475109cc616783ce643096967e"><code>2b68d08</code></a> chore: update ecosystem plugins (<a href="https://redirect.github.com/eslint/eslint/issues/21642">#21642</a>) (ESLint Bot)</li> <li><a href="https://github.com/eslint/eslint/commit/2426fdb68c6b699cae0298dc4af229ba4ebac27e"><code>2426fdb</code></a> perf: merge only new config entries in rules and languageOptions (<a href="https://redirect.github.com/eslint/eslint/issues/21568">#21568</a>) (Christopher Buss)</li> <li><a href="https://github.com/eslint/eslint/commit/8f5174c30536b9eef15fad4251d9ed86f6693414"><code>8f5174c</code></a> chore: update <code>source-code</code> paths in <code>eslint.config.js</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21636">#21636</a>) (electrohyun)</li> <li><a href="https://github.com/eslint/eslint/commit/f68846ebf88101e298516d8eda9d387856099ddb"><code>f68846e</code></a> chore: update dependency <code>@​eslint/json</code> to ^2.1.2 (<a href="https://redirect.github.com/eslint/eslint/issues/21632">#21632</a>) (renovate[bot])</li> <li><a href="https://github.com/eslint/eslint/commit/7c37fd625763ad25ec550e009a0515a287623624"><code>7c37fd6</code></a> ci: update <code>source-code</code> path in labeler (<a href="https://redirect.github.com/eslint/eslint/issues/21612">#21612</a>) (electrohyun)</li> <li><a href="https://github.com/eslint/eslint/commit/ad67ce7b42a8c6c76ea3c54fff304d98f1e32505"><code>ad67ce7</code></a> test: fix <code>getFirstTokens</code> type assertions (<a href="https://redirect.github.com/eslint/eslint/issues/21627">#21627</a>) (electrohyun)</li> <li><a href="https://github.com/eslint/eslint/commit/cff5495fe9b9086ade5b2bf75562cd473a8734df"><code>cff5495</code></a> perf: store the token index map in a typed array (<a href="https://redirect.github.com/eslint/eslint/issues/21555">#21555</a>) (Nicholas C. Zakas)</li> <li><a href="https://github.com/eslint/eslint/commit/a05e245adf44ef937a1233d9640cf8f73ededf39"><code>a05e245</code></a> chore: update team data url (<a href="https://redirect.github.com/eslint/eslint/issues/21628">#21628</a>) (Percy Ma)</li> <li><a href="https://github.com/eslint/eslint/commit/becfc826a9d5396b3f14c7542f035d5a82b81c56"><code>becfc82</code></a> chore: update ecosystem plugins (<a href="https://redirect.github.com/eslint/eslint/issues/21611">#21611</a>) (ESLint Bot)</li> <li><a href="https://github.com/eslint/eslint/commit/b70eefa6900a5c35851505a784aab902c4b2ddff"><code>b70eefa</code></a> ci: bump github/codeql-action from 4.39.4 to 4.39.5 (<a href="https://redirect.github.com/eslint/eslint/issues/21599">#21599</a>) (dependabot[bot])</li> </ul> </blockquote> </details> <details> <summary>Commits</summary> <ul> <li><a href="https://github.com/eslint/eslint/commit/730fb46b00b2ab6dc1b977b685972d8b6389950a"><code>730fb46</code></a> 10.17.0</li> <li><a href="https://github.com/eslint/eslint/commit/2199821eb47eca631b4cc02d6902565ca203892d"><code>2199821</code></a> Build: changelog update for 10.17.0</li> <li><a href="https://github.com/eslint/eslint/commit/2bfbdbfac8be9ea3a1b7d625da0aeadf22fb7010"><code>2bfbdbf</code></a> fix: upgrade <code>eslint-scope</code> to version 9.1.3 (<a href="https://redirect.github.com/eslint/eslint/issues/21666">#21666</a>)</li> <li><a href="https://github.com/eslint/eslint/commit/2fbb04e9ba3566eb7160cd16c24c7805c0c07e5a"><code>2fbb04e</code></a> fix: separate <code>return</code> from <code>super()</code> in <code>constructor-super</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21644">#21644</a>)</li> <li><a href="https://github.com/eslint/eslint/commit/aada8abbce6371a87fbc4b21426d7b3eec3f97b2"><code>aada8ab</code></a> docs: add fundraising campaign banner to every page (<a href="https://redirect.github.com/eslint/eslint/issues/21662">#21662</a>)</li> <li><a href="https://github.com/eslint/eslint/commit/290ed4d276af2c263fb5dc3402bc7b6ec2749497"><code>290ed4d</code></a> feat: skip autofixes for rules suppressed in the suppressions file (<a href="https://redirect.github.com/eslint/eslint/issues/21358">#21358</a>)</li> <li><a href="https://github.com/eslint/eslint/commit/3ee1e0c428240313b13bb70177531379dd92ce3a"><code>3ee1e0c</code></a> fix: prevent ASI issues in <code>arrow-body-style</code> autofix (<a href="https://redirect.github.com/eslint/eslint/issues/21528">#21528</a>)</li> <li><a href="https://github.com/eslint/eslint/commit/eb0edf1958bbc83d495c672bcc028dc7d285b7e4"><code>eb0edf1</code></a> feat: handle astral letters in <code>func-name-matching</code> (<a href="https://redirect.github.com/eslint/eslint/issues/21498">#21498</a>)</li> <li><a href="https://github.com/eslint/eslint/commit/58a47acb02ff40c153f5b297849b0bb03042558c"><code>58a47ac</code></a> chore: align AI disclosure templates (<a href="https://redirect.github.com/eslint/eslint/issues/21656">#21656</a>)</li> <li><a href="https://github.com/eslint/eslint/commit/bb05bb18430439b577566b26b3915437e1683d15"><code>bb05bb1</code></a> fix: capitalized-comments autofix for HTML-like comments (<a href="https://redirect.github.com/eslint/eslint/issues/21648">#21648</a>)</li> <li>Additional commits viewable in <a href="https://github.com/eslint/eslint/compare/v10.16.0...v10.17.0">compare view</a></li> </ul> </details> <br /> Updates `playwright` from 1.65.2 to 1.66.0 <details> <summary>Release notes</summary> <p><em>Sourced from <a href="https://github.com/microsoft/playwright/releases">playwright's releases</a>.</em></p> <blockquote> <h2>v1.66.0</h2> <h2>🔁 More control over retries</h2> <p><a href="https://playwright.dev/docs/api/class-testconfig#test-config-retries">testConfig.retries</a>, <a href="https://playwright.dev/docs/api/class-testproject#test-project-retries">testProject.retries</a> and the <code>retries</code> option of <a href="https://playwright.dev/docs/api/class-test#test-describe-configure">test.describe.configure()</a> now accept a list of rules that set the number of retries based on the error message. The largest matching <code>count</code> applies, and the latest failed attempt decides which rules match:</p> <pre lang="js"><code>// playwright.config.ts import { defineConfig } from '@playwright/test'; <p>export default defineConfig({<br /> retries: [<br /> { count: 1 },<br /> { count: 3, condition: /Target crashed|worker process exited unexpectedly/ },<br /> ],<br /> });<br /> </code></pre></p> <p>New <code>'deferred'</code> value for <a href="https://playwright.dev/docs/api/class-testconfig#test-config-retry-strategy">testConfig.retryStrategy</a> queues retries after tests that have not yet run. Unlike <code>'isolated'</code>, deferred retries can run in parallel, up to the configured worker limit:</p> <pre lang="js"><code>// playwright.config.ts import { defineConfig } from '@playwright/test'; <p>export default defineConfig({<br /> retries: 2,<br /> retryStrategy: 'deferred',<br /> });<br /> </code></pre></p> <p>Learn more about <a href="https://playwright.dev/docs/test-retries#conditional-retries">conditional retries</a> and <a href="https://playwright.dev/docs/test-retries#retry-strategy">retry strategies</a>.</p> <h2>🌐 Project-specific web servers</h2> <p>New <a href="https://playwright.dev/docs/api/class-testproject#test-project-web-server">testProject.webServer</a> starts a server only when its project, or a project that depends on it, is selected. Servers configured at the top level still start for the whole run:</p> <pre lang="js"><code>// playwright.config.ts import { defineConfig } from '@playwright/test'; <p>export default defineConfig({<br /> projects: [<br /> {<br /> name: 'local',<br /> webServer: {<br /> command: 'npm run start',<br /> url: 'http://localhost:3000',<br /> reuseExistingServer: !process.env.CI,<br /> },<br /> use: { baseURL: 'http://localhost:3000' },<br /> },<br /> &lt;/tr&gt;&lt;/table&gt;<br /> </code></pre></p> </blockquote> <p>... (truncated)</p> </details> <details> <summary>Commits</summary> <ul> <li><a href="https://github.com/microsoft/playwright/commit/3c14ce782706e0a5c474a7034e5eafbd4fe0b7a4"><code>3c14ce7</code></a> cherry-pick(<a href="https://redirect.github.com/microsoft/playwright/issues/44657">#44657</a>): feat(chromium): roll to 160.0.8195.19</li> <li><a href="https://github.com/microsoft/playwright/commit/41de39db8b6eddf5edf44b211d08af9bf179b668"><code>41de39d</code></a> cherry-pick(<a href="https://redirect.github.com/microsoft/playwright/issues/44652">#44652</a>): fix(routing): match encoded literals in URL globs</li> <li><a href="https://github.com/microsoft/playwright/commit/e50c7fa87b0df1dbf8820faf259faaaa843cb3bb"><code>e50c7fa</code></a> cherry-pick(<a href="https://redirect.github.com/microsoft/playwright/issues/44640">#44640</a>): devops: keep the Docker Node.js version in the NODE_VERS...</li> <li><a href="https://github.com/microsoft/playwright/commit/d24797a4fda55a884903b1e7881127ad62958ff0"><code>d24797a</code></a> docs: release notes for v1.66 (<a href="https://redirect.github.com/microsoft/playwright/issues/44633">#44633</a>)</li> <li><a href="https://github.com/microsoft/playwright/commit/19f4b9912045209c05df31d28834e166a1531331"><code>19f4b99</code></a> chore: mark v1.66.0</li> <li><a href="https://github.com/microsoft/playwright/commit/29b1028174c0ccb9654d2353504b0bf101b4e871"><code>29b1028</code></a> feat(firefox): roll to r1586 (<a href="https://redirect.github.com/microsoft/playwright/issues/44632">#44632</a>)</li> <li><a href="https://github.com/microsoft/playwright/commit/01d957d00167a1b8c6f43c90299e804747facca1"><code>01d957d</code></a> feat(mcp): include service worker console messages and requests (<a href="https://redirect.github.com/microsoft/playwright/issues/44622">#44622</a>)</li> <li><a href="https://github.com/microsoft/playwright/commit/773a9ad4fd58eb3ff211882dc90365619cc7ea6b"><code>773a9ad</code></a> fix(html-reporter): preserve attachment links on repeated steps (<a href="https://redirect.github.com/microsoft/playwright/issues/44616">#44616</a>)</li> <li><a href="https://github.com/microsoft/playwright/commit/623c32759321970077838b966d5a0cd35343dbd1"><code>623c327</code></a> fix(dashboard): release held keys when interaction ends (<a href="https://redirect.github.com/microsoft/playwright/issues/44555">#44555</a>)</li> <li><a href="https://github.com/microsoft/playwright/commit/dae625a2c20dceffb02c87c720de416fae04b8b8"><code>dae625a</code></a> fix(console): send service worker messages to page listeners (<a href="https://redirect.github.com/microsoft/playwright/issues/44624">#44624</a>)</li> <li>Additional commits viewable in <a href="https://github.com/microsoft/playwright/compare/v1.65.2...v1.66.0">compare view</a></li> </ul> </details> <br /> Dependabot will resolve any conflicts with this PR as long as you don't alter it yourself. You can also trigger a rebase manually by commenting `@dependabot rebase`. [//]: # (dependabot-automerge-start) [//]: # (dependabot-automerge-end) --- <details> <summary>Dependabot commands and options</summary> <br /> You can trigger Dependabot actions by commenting on this PR: - `@dependabot rebase` will rebase this PR - `@dependabot recreate` will recreate this PR, overwriting any edits that have been made to it - `@dependabot show <dependency name> ignore conditions` will show all of the ignore conditions of the specified dependency - `@dependabot ignore <dependency name> major version` will close this group update PR and stop Dependabot creating any more for the specific dependency's major version (unless you unignore this specific dependency's major version or upgrade to it yourself) - `@dependabot ignore <dependency name> minor version` will close this group update PR and stop Dependabot creating any more for the specific dependency's minor version (unless you unignore this specific dependency's minor version or upgrade to it yourself) - `@dependabot ignore <dependency name>` will close this group update PR and stop Dependabot creating any more for the specific dependency (unless you unignore this specific dependency or upgrade to it yourself) - `@dependabot unignore <dependency name>` will remove all of the ignore conditions of the specified dependency - `@dependabot unignore <dependency name> <ignore condition>` will remove the ignore condition of the specified dependency and ignore conditions </details> Signed-off-by: dependabot[bot] <support@github.com> Co-authored-by: dependabot[bot] <49699333+dependabot[bot]@users.noreply.github.com>

- `deps` Patch WebUI and Rust dependencies and support read-only audits (#528) Update vue-i18n and Intlify, cross-spawn, url, serde and serde_json. Use the same cargo-audit CLI as dev so the workflow needs no write access.

- `deps` Sync form_urlencoded with url 2.5.9 for locked builds (#535) Follow-up to #528. Cargo resolved form_urlencoded 1.2.3 when regenerating the workspace lockfile. This fixes the notify tool’s --locked build without changing the build flags. Verified with cargo metadata --locked --offline.



### <!-- 5 --> Miscellaneous

- `vfs` Refresh the prebuilt hybridmount modules

- Add Brazilian Portuguese (pt-BR) translation (#515) Added a Brazilian Portuguese (pt-BR) translation, keeping the terminology natural and consistent with other Android apps. Thanks for meta-hybrid_mount!

- `aoci` Add repository cognition index

- `aoci` Align Wear package cognition and Volume line endings

- `core` Separate mount orchestration from platform code Follow the fas-rs layout so boot and hot-mount flows can be traced through the framework. Keep argument parsing and output in cli, group the shared mount model and backends under mount, and put kernel and filesystem interfaces under platform. Move OverlayFS layer staging into its backend and track mount ownership in the runtime. Point xtask at the relocated VFS package table, document the new source layout, and update translated README links to the logo. Formatting, diff checks, both shell hook checks, the VFS source digest check and six packaging contract tests passed. Static checks accounted for all 14 named CLI routes and 611 Rust unit test declarations. Builds, Clippy, Rust unit tests and real-device verification were skipped.

- Add European Portuguese (pt-PT) translation (#532) This adds pt-PT (European Portuguese) strings for meta-hybrid_mount. Placeholders and formatting were kept intact. Happy to reword anything if needed.

- Refactor WebUI via Wear Vue components (#519) Rebuild the Wear WebUI for round screens with Wear Vue components, Roboto Flex, transforming lists and curved toasts. - Add search/history, mount filters, runtime details and shared path-rule drafts. - Preserve edits, focus and scroll across navigation; fix Forward selections, search transitions and toast-induced clock clipping. - Add loading/retry states, installation diagnostics and Wear Manager integration. - Upgrade minimatch and serde_json to resolve dependency audit failures. Validated with lint, 179 tests, type checking, phone/Wear builds, browser regressions and a round Wear OS AVD preview. Host sizing and predictive Back require the companion Wear Manager bridge.

- `aoci` Align the index with the source layout and VFS update

- Merge stable dependency fixes into dev for v6.3.0 Keep the tested dev lockfiles, which already include the URL and serde fixes, source-map-js 1.3.0 and the newer vue-i18n 11.5.0.

- `vfs` Refresh the prebuilt hybridmount modules

- `aoci` Record the CI-built Android 17 VFS module manifest




## v6.2.6



### <!-- 1 --> Features

- `vfs` Support NoMount v23 and per-rule UID exclusions Refs #514

- `magic-mount` Support upstream boot-time Lua hooks



### <!-- 2 --> Fixes

- `lkm` Sync Mountify ext4 modules and support Android 17

- `overlayfs` Restore native child mounts on overlay failure



### <!-- 5 --> Miscellaneous

- Remove upstream Magic Mount custom mount hooks




## v6.2.6-rc.4


> ⚠️ **Pre-release / 预发布版本（RC）**
> This release is for testing and may cause module failures, bootloops, or data loss. Back up your data and prepare a recovery method before installing. Use a stable release if you cannot accept these risks.
> 此版本用于测试，可能出现模块失效、无法开机或数据丢失。安装前请备份数据，并准备好禁用模块或恢复系统的方法；无法接受风险请使用正式版。



### <!-- 4 --> Tests

- Isolate magic mount faults and use tmpfs for whiteouts

- Document literal Make variable in xattr probe



### <!-- 5 --> Miscellaneous

- Allow executing kernel harnesses on the test tmpfs




## v6.2.6-rc.2

> ⚠️ **Pre-release / 预发布版本（RC）**
> This release is for testing and may cause module failures, bootloops, or data loss. Back up your data and prepare a recovery method before installing. Use a stable release if you cannot accept these risks.
> 此版本用于测试，可能出现模块失效、无法开机或数据丢失。安装前请备份数据，并准备好禁用模块或恢复系统的方法；无法接受风险请使用正式版。


### <!-- 1 --> Features

- Map existing partitions from visible mount identities

- Report partition degradation and guard hot layout changes

- Support guarded directory remove markers across backends



### <!-- 2 --> Fixes

- `vfs` Probe xattr handler members in both Kbuild paths

- Use explicit rustix xattr length query APIs

- Prepare complete child mount views before publishing overlays

- Decode mountinfo paths before probing visible mounts

- `vfs` Preserve native directory views across UID isolation



### <!-- 3 --> Documentation

- Record partition mapping and upstream implementation plans

- `vfs` Assess upstream lifetime changes against local ownership

- `vfs` Compare pinned source identity and add device probe



### <!-- 4 --> Tests

- `vfs` Cover native iterator bypass and concurrent source probes

- Reproduce prerelease xattr label regression from issue 511



### <!-- 5 --> Miscellaneous

- `vfs` Refresh all supported prebuilts and record verification




## v6.2.6-rc.1


### <!-- 1 --> Features

- `vfs` Restore NoMount kernel provider support



### <!-- 2 --> Fixes

- `vfs` Guard fabricated inode file handle encoding

- `vfs` Enforce backing permissions and safe dentry lifetimes

- `vfs` Detect backported VMA flag helpers

- `vfs` Warn when the provider protocol is unrecognized



### <!-- 5 --> Miscellaneous

- 构建：下载并复用预编译通知工具

- 测试：校验下载的预编译通知工具

- `vfs` Refresh the prebuilt hybridmount modules

- Refactor MiuixSelectField, Add icon , use MiuixArrowPerference idk why LLM not reuse it...

- Refactor all miuix component and minor fix Add more icons. Use infinite MiuixProgressIndicator Add disabled series color tokens

- Impl pulldowntorefresh

- Fix lint

- Add path rule controls to Miuix modules Allow users to add and remove module path rules, choose a mount mode in a dialog, and save a copy of the edited rules. Add localized labels across supported languages and refine module page styling.

- `vfs` Refresh the prebuilt hybridmount modules




## v6.2.5


### <!-- 1 --> Features

- Guard SUSFS LKM conflicts with KernelSU Next exemption



### <!-- 2 --> Fixes

- `vfs` Preserve rule topology and reader lifetimes across updates Keep child rules when deleting a parent, snapshot RCU entries and pin directory nodes across sleeping callbacks. Preserve inode source identity, retain active directory operations, prepare hooks before publishing children, bound unsigned UID cursors, and correct inode flags, dirents and legacy xattrs. Add 98 production-function host regression cases and device parent-deletion coverage. Align userspace delete readback with derived parent topology and document validation. Host checks pass; GKI modules must be rebuilt by the existing dev workflow before packaging.

- `vfs` Enforce cursor, UID and hook lifetime boundaries

- `vfs` Accept owned UID structural parents during reconciliation

- `webui` Tighten miuix spacing to native list metrics Drop the md3-oriented `.page` padding/gap that doubled every miuix gutter to 24px, and align select rows, banners and action bars with miuix's own metrics.‘ Assisted-by: LLM chrome-devtools-protocol eslint vue-tsc luyanci: 黑板赔我10元钱！！！当是精神损失费了(bushi

- Enforce issue templates and correct APatch mount ordering



### <!-- 3 --> Documentation

- Document existing WebView policy controls for issue 497 Trace Hybrid Mount try-umount registration and the existing KernelSU WebView profile. Record the device checks needed to distinguish server recovery from renderer mount visibility; do not change KernelSU or broaden mount exemptions.

- Remove completed review notes and implementation plans



### <!-- 4 --> Tests

- `vfs` Benchmark child lookup filters against production search Compare fixed64, adaptive Bloom and small-directory matching with a linear result oracle and collision cases. Record userspace-only timing and memory limits; keep the current production filter pending device measurements.

- `vfs` Use portable 64-bit cursor fixture types



### <!-- 5 --> Miscellaneous

- Sync source to AtomGit and add community entry points

- Revert "feat: guard SUSFS LKM conflicts with KernelSU Next exemption" This reverts commit f1ea5c9128c9a8475779a485ac6eb912661188db. Remove the installer and runtime SUSFS object guard, including the KernelSU Next exemption, as requested; disabled loader files must not prevent VFS insertion.

- `vfs` Refresh the prebuilt hybridmount modules

- `vfs` Refresh verified DDK modules and portable source stamps

- Merge branch 'codex/vfs-boundary-fixes' into dev # Conflicts: # module/vfs/binaries/hybridmount-android12-5.10.ko # module/vfs/binaries/hybridmount-android13-5.10.ko # module/vfs/binaries/hybridmount-android13-5.15.ko # module/vfs/binaries/hybridmount-android14-5.15.ko # module/vfs/binaries/hybridmount-android14-6.1.ko # module/vfs/binaries/hybridmount-android15-6.6.ko # module/vfs/binaries/hybridmount-android16-6.12.ko # module/vfs/binaries/list.txt # module/vfs/binaries/sources.txt

- `webui` Refactor info hero in miuix Also adjusted icon

- Update Ukrainian localization strings (#499) @luyanci Full quality Ukrainian 🇺🇦 translate ![Screenshot_20261018-112419_BakaSU.png](https://github.com/user-attachments/assets/ee9f41cd-7a9d-41e7-a844-6c35335924ed) ![Screenshot_20261018-112359_BakaSU.png](https://github.com/user-attachments/assets/32aa2c25-0562-4d17-8a46-1a0dd27f5261) ![Screenshot_20261018-112445_BakaSU.png](https://github.com/user-attachments/assets/97b1ff51-2a40-4997-9067-25a695c48afb) ![markup_1000006265.png](https://github.com/user-attachments/assets/5edb3136-cda9-400f-931e-7587b9911860) ![Screenshot_20261018-112326_BakaSU.png](https://github.com/user-attachments/assets/15b3c6e6-f6de-46d9-b414-a2eb6b06276f) --------- Co-authored-by: 由崎黑板 <94628337+YuzakiKokuban@users.noreply.github.com> Co-authored-by: xiaoyu <116065395+xxiaoyuu625@users.noreply.github.com>

- Trim redundant docs and mandatory documentation rules

- Remove explanatory comments from tests

- 更新AtomGit链接 (#492)

- 删除 sync-atomgit.yml

- 删除 ATOMGIT_SYNC.md

- `webui` Format Ukrainian welcome entry




## v6.2.3


### <!-- 2 --> Fixes

- `config` Accept retired partitions during upgrades

- `vfs` Port upstream inode lifecycle hardening



### <!-- 5 --> Miscellaneous

- `vfs` Refresh the prebuilt hybridmount modules

- `ksu` Replace crate with direct ioctl transport




## v6.2.3-rc.3


### <!-- 1 --> Features

- `webui` Clear the VFS boot guards from the status card The status banner now offers a clear action when the device reports a boot guard, together with the confirmation that clearing it lets VFS inject its rules again on the next boot. The action runs `hybrid-mount vfs guard clear --yes --json` and refreshes the status. Both the Material and the MiuiX layouts, every locale and the mock API (VITE_MOCK_STATUS_ERROR=1) are covered. Verified with pnpm run test, pnpm run lint and pnpm run build.

- `mount` Support configured top-level extra partitions Adapt extra_mount from Tools-cx-app/meta-magic_mount-rs commit 02c306a43ba1f90b678a626614a86e0011f1244f to the shared scanner and planner. Validate target roots and absent system entries, preserve configuration through WebUI saves, and include additional partitions in boot, queries and hot operations. Retain partition-root replace metadata and route standalone roots to their own overlay partition.



### <!-- 2 --> Fixes

- `vfs` Retire boot guards a build cannot attribute to itself A one-byte boot guard left behind by an interrupted VFS mutation kept the VFS backend disabled forever: the marker was written before injecting the rules, and every later boot only checked whether it existed. Boot guards now carry the writing build's identity (version, binary size and mtime) plus the mutated object, the boot id and the mutation source. On boot, a marker that this build cannot attribute to itself - another version or binary, the legacy one-byte marker, or a packaged module object that the current package no longer ships - is retired and the backend runs again. A marker this build did write, for an object it still ships, keeps refusing automatic retries so a crashing injection cannot loop. The same identity applies to the kernel module guard, so refreshing the prebuilt modules no longer needs a manual removal before VFS returns. Add `hybrid-mount vfs guard [--json]` to inspect every guard and `hybrid-mount vfs guard clear --yes` to clear them from a shell. Verified with cargo fmt --all -- --check, cargo clippy --offline --all-targets and cargo test --offline.

- `vfs` Read the boot id through the runtime re-export `crate::runtime::device` is private, so the Linux/Android path of the new boot identity did not compile: error[E0603] module `device` is private. Both branches that reach it are behind `cfg(any(target_os = "linux", target_os = "android"))`, which the Windows development host never type-checks, so it slipped past local verification. Re-export `boot_id` next to `enter_init_namespace` and call it as `crate::runtime::boot_id()`. Verified with cargo check -p hybrid-mount --all-targets for x86_64-unknown-linux-gnu and aarch64-linux-android, plus cargo fmt --all -- --check, cargo clippy --workspace --all-targets -- -D warnings and cargo test --offline.

- `vfs` Retain hooked parent paths while rules are active Keep a path reference on each rule attached to a real directory, including generated virtual ancestors, and release it when the retired rule is freed after the existing reader drain. This prevents cache reclaim from removing active lookup and iterate hooks. Add a manual device regression for cache reclaim, shared parents, replacement and virtual subtree pruning. Host VFS CLI tests, integration, format and shell checks passed. DDK compilation, prebuilt module refresh and device verification remain pending.

- `magic` Tolerate SELinux context write failures Keep Magic Mount staging label writes best-effort so denied OEM contexts do not roll back every module. Preserve strict writes for OverlayFS layer roots and add a Linux xattr failure regression test.



### <!-- 4 --> Tests

- `selinux` Make xattr failure regression deterministic



### <!-- 5 --> Miscellaneous

- Warm the release caches from main and reuse them on tags A tag run can only restore caches created on its own ref or on the default branch, and build.yml only ran on dev. Every release therefore cross-compiled four architectures, the riscv64 std and the WebUI dependency tree from scratch, and lints.yml could not help: it produces cargo check metadata, from which release-profile codegen cannot be derived. - build.yml: also run on main (that run is what warms a release) and add the workflow-level CARGO_TERM_COLOR: always that rust-cache folds into its key, so build.yml and release.yml finally hash the same environment. The main run exists to warm caches, so it skips the Telegram notification. - release.yml build job: shared-key: build to alias that entry, plus pnpm store and riscv64 sysroot restores. rust-cache prunes core/std from its own archive even on a full match, which is the 58 s it still spent per release. - release.yml: every cache step is restore-only (save-if: "false", and the pnpm/sysroot steps restore without saving) because an entry written on an immutable tag ref is readable only by a rerun of that same run while it occupies the shared 10 GB budget - three such tag entries already exist. - lints.yml: PRs restore rust-cache but never write it. Merge dev into main and wait for that Build run to go green before tagging; tagging immediately still works but starts before the cache is written. CLAUDE.md and the hm-ci skill document the ordering rule.

- New strings french translation (#485) WebUI: new strings french translation --------- Co-authored-by: PifGadget92 <tiktok.ds@outlook.com>

- `vfs` Refresh the prebuilt hybridmount modules




## v6.2.3-rc.2


### <!-- 2 --> Fixes

- `runtime` Warn about untracked VFS rules instead of aborting the boot `check_untracked_vfs` failed the boot when any live VFS rule was not derived from the plan, which is the opposite of what the mount path does deliberately: `report_legacy` logs an unattributable live mount and lets the pipeline continue, because APatch and KernelSU both drop a metamodule script that exits non-zero, so an abort costs every module its mounts. A rule that was not placed by this plan is the same kind of ambiguity — it can be a leftover whose ledger is gone, or another tool's rule — and nothing needs to fail over it. Log each rule and continue, and keep returning the kernel's original uid list for the ownership ledger. Nothing later adopts these rules either: new rules are installed alongside them, a collision surfaces as a batch failure with its offset, and cleanup reconciles only the rules this ledger recorded. This host has no linker for any Rust target, so CI is the first compiler to see this change.

- `overlayfs` Skip a refused sub-mount instead of failing the boot `mount_overlay` rebuilds the pre-existing sub-mounts of an overlay root as overlays of their own, passing the child mount point itself as the last lowerdir. Some kernels reject such a layer. A module's own `post-fs-data.sh` bind-mounts content from `/data`, that bind is detected as a sub-mount of the partition the module overlays, and on the reported device the f2fs bind at `/my_product/media/theme/uxicons/hdpi` made overlayfs answer `filesystem on './theme/uxicons/hdpi' not supported`: `fsconfig create` failed with EINVAL, the legacy `mount(2)` fallback failed the same way, and the child loop returned that error. A returned child error aborts the entire overlay phase, so the pipeline rolled back every registered target and the metamodule exited non-zero — which costs every module its mounts (docs/RUNTIME.md). This is the same ambiguity `37b778fa` and `92ad95af` already downgraded to a warning. Log the failing sub-mount, count it and continue. The root overlay, which stays fatal so the transaction can still roll back, already serves that subtree's module content from the staged module layers, and the pre-existing bind hangs off the superseded mount, so copying it back is not possible either. `enable_next_child_overlay_mount_failure` fault injection covers the new path with a real child mount. Host tests pass except the ten `vfs::cli` path-separator and `runtime::mounts` mountinfo failures that fail on the unmodified tree on Windows too; the Linux-gated test needs CI.

- `magic` Register real file binds in the KernelSU try-umount list A magic file override without a tmpfs skeleton binds the module file directly onto the real system path, so per-app unmounting needs that path in the KernelSU try-umount list. The registration guard looked at the staging directory instead, with `self.umount && !self.work_dir_path.starts_with("/mnt")`. The staging root is `/mnt/<random>` on every Android boot, so the condition was always false and a direct file bind was never registered; only the directory mounts were. Decide from where the bind landed instead of where the staging root lives. `unmountable_target(umount, has_tmpfs, target)` yields the target only when the bind went onto the real path. With a tmpfs skeleton the file is bound inside the staging tree, which the owning directory mount later moves onto the real path and registers there, so an entry naming the staging path would outlive its mount and the kernel would replay it on every later umount for the rest of the boot. Host tests pass except the ten `vfs::cli` path-separator and `runtime::mounts` mountinfo failures that fail on the unmodified tree on Windows too; the Linux-gated test needs CI.

- `scanner` Stop a mismatched directory from reserving its declared module id The directory-name-vs-declared-id check ran after `declared_ids.insert`, so a directory skipped for a name mismatch still reserved its declared id. A later, correctly named `modules/<id>` directory then died on the fatal `Error::DuplicateModuleId` even though no duplicate module existed. Move the check before the insert. The regression test builds `root/shared` (id `shared`, name matches) beside `root/other_dir` (id `shared`, name mismatched) and asserts that exactly one module is listed, the one whose directory name matches.



### <!-- 3 --> Documentation

- Drop redundant reports and deduplicate provenance prose `docs/RUST_BACKEND_REVIEW.md` restated material `docs/ARCHITECTURE.md` and `docs/RUNTIME.md` already cover, and `docs/README_EN.md` was an 88 B stub pointing at the root README that nothing referenced. `module/vfs/README.md` repeated, divergence for divergence, the ledger that `module/vfs/src/PROVENANCE` records as the normative source, plus the GPL rationale that THIRD_PARTY.md owns. Keep the ledger in PROVENANCE and reduce README.md to a summary that points at it. Record the local scratch directory in .gitignore while here.

- `license` Attribute meta-magic_mount-rs and the vendored skills `src/magic_mount/mod.rs` documents the backend as behaviour-compatible with meta-magic_mount-rs `8b85c9e`, README.md and every locale credit it, and `webui/src/ui/miuix/components/StatusCard.vue` is derived from it — but THIRD_PARTY.md, which does list the comparable lkmloader, had no entry for it. Add one, record the vendored skill trees that THIRD_PARTY.md already pointed at, and qualify the "the WebUI is Apache-2.0" claim for the one file that is not. `GPL-v3` is not a valid SPDX identifier, so correct that header to the `GPL-3.0-only` the rest of the project uses.

- Resync the translated readmes and the skill references with the VFS backend The ten translated readmes still carried the pre-45402cab loader paragraph: they claimed the bundled VFS module is not loaded when no rule selects VFS, and that selection is an exact kernel-line plus Android/GKI match. Both are false. `src/vfs/mod.rs` loads the bundled module on every boot before planning, and `src/vfs/lkm_target.rs` falls back to other builds on the same kernel line. Resync them with README.md: the boot-logic paragraph, the loader paragraph (missing from all ten entirely), the Android userspace note, the WebUI note and the Runtime CLI note. Also record the VFS backend in CLAUDE.md, correct the LKM selection description in docs/ARCHITECTURE.md, and refresh the CLI list, module map and lifecycle helpers in the hybrid-mount-overview and hm-runtime skills.



### <!-- 4 --> Tests

- `overlayfs` Drive the refused sub-mount skip from a synthetic mount list The sub-mount test built a real tmpfs mount and expected the kernel to report it as a child of the fixture overlay root. `require_mount_namespace` unshares only the calling test thread, while the mount list is read through `/proc/self`, which resolves to the thread-group leader, so a test thread's own mount is invisible and the assertion failed in CI with "the sub-mount was not discovered". The sibling mount tests pass vacuously for the same reason. Extract the sub-mount rebuild loop into `rebuild_sub_mounts` and drive it from a synthetic discovered list, so the skip path is covered without a real mount or a private mount namespace. Production behaviour is unchanged: a sub-mount the kernel refuses is warned and skipped, while a root mount failure stays fatal and rolls the transaction back.



### <!-- 5 --> Miscellaneous

- `release` Stop shipping debug data in the package The release zip grew from 3.27 MiB to 6.40 MiB in two steps: v6.2.1 started shipping the prebuilt hybridmount modules, and v6.2.2 added the riscv64 binary. What made both steps so expensive is that nothing was ever stripped. The Rust binaries carried a full symbol table — 1152 KiB in the arm64 build, 1956 KiB in riscv64, which is 47% of that file. The kernel modules carried DWARF that dwarfs them: the 5.15 module is 640 KiB, of which 25 KiB is .text. Strip all three places: * `[profile.release] strip = "symbols"` in Cargo.toml. `debuginfo` would only recover 98 KiB of the ~4.7 MiB of symbol tables, because these binaries carry no DWARF at all. * `llvm-strip --strip-debug` inside the DDK build, so the committed modules and their list.txt stay a description of what actually ships, which is the invariant lints.yml checks. * the ten committed modules re-stripped in place, keeping .symtab, __versions, .modinfo and every run-time relocation section. Measured on a rebuild of the v6.2.3-rc.1 archive with the stripped artifacts: 6,728,704 B -> about 4,862,891 B, -1.78 MiB (-27.7%). Also pin the digest manifests to LF and mark *.ko -text, so a Windows checkout stops rewriting bytes that scripts compare verbatim.

- Validate the DSH skills and retire the license-header workflow `.dsh/validate-skills.mjs` was documented in `.dsh/README.md` but run by nothing, so skill frontmatter and relative-link drift could only be noticed by hand. Add it to lints.yml, whose job already runs node for the WebUI, and document the gate in hm-verify. Delete `license_header.yml`. It invoked hawkeye with `licenserc.toml`, which exists on no current branch — it and the `LICENCE_HEADER` template were lost in the `df3dc990` history-splicing merge — so the weekly job had failed five times in a row (exit 101, "cannot load config: licenserc.toml"). One hawkeye config can express exactly one license text and this repository has three (core GPL-3.0-only, WebUI Apache-2.0, kernel GPL-2.0-only), so a replacement gate needs several scoped configs, not just the missing file. Track the skill trees and the validator as well: they were untracked while `.dsh/README.md`, THIRD_PARTY.md and docs/ referenced them, so a fresh clone lost the MIT attribution targets. The vendored trees keep their own LICENSE and their frontmatter provenance. Fix the stale skill descriptions while here: hm-rust-lsp described a `web` profile that does not exist on this machine and a dsh-lsp-actions version that cannot install, and hm-ci still counted eight workflows and described a KernelSU repository step that is disabled.

- `license` Give the remaining files an SPDX identifier `clippy.toml`, `webui/vite.config.ts` and `webui/index.html` carried no license header at all, and the eight `webui/src/ui/md3/v420/*.css` files carried the Apache-2.0 prose header without the machine-readable identifier that the rest of the tree uses. Add it to each, in the block style `webui/src/ui/md3/icons.ts` already uses. `webui/pnpm-lock.yaml` stays as it is: pnpm regenerates the file whole, so a header there would be dropped by the next dependency bump.

- `vfs` Refresh the prebuilt hybridmount modules

- Deduplicate the mount, planning and VFS control paths Collapse the mechanical duplication found by the full-project review without changing behaviour: - pipeline: the five failure epilogues become `record_mount_failure`, which keeps the state persist, the unmounted-module snapshot and the returned error together so the WebUI summary cannot drift from state.json. - sys/faults: one `take(gate)` helper replaces four hand-written `#[cfg(test)]`/`#[cfg(not(test))]` pairs. - sys/process: `start_drain` replaces the duplicated stdout/stderr capture setup. - overlayfs/utils: one generic `retry_ebusy` over a small `Busy` trait replaces the `io::Error` and `rustix::io::Errno` variants. - overlayfs/overlayfs: one `bind` closure for the two bind-mount failure arms. - plan: `child_target` replaces three identical target builders, `MountPlan::vfs_module_id_strings` replaces four collect sites, and `defs::MOUNT_ERROR_REASON` replaces the repeated marker literal. - state/mount_tree/utils/config/errors: a shared mount-error directory walker, a delegated mount-tree collector, one xattr reader and one config loader, and the test-only error classifiers. - vfs: `paginate`, the version classification around `load_lkm` and the read-back closure in `Controller::mutate` are shared; the production-dead `apply_rules_with_policy` and a stale `#[allow(dead_code)]` are gone. Also cache `/proc/config.gz` in a `OnceLock` instead of gunzipping it twice per boot, and look the mount snapshot up in its id map instead of scanning every mount point. Retire the four assertions that stronger siblings already cover: `faults::gates_are_consumed_exactly_once`, `backend_tests::upstream_nomount_version_is_rejected`, `timing::timer_without_finish_drops_as_aborted` (asserted nothing), and the trailing `assert!(module.disabled)` in `runtime::policy::temporary_load_preserves_disabled_marker_semantics`.

- Run the emulated soft-reboot hook test tests/shell/runtime_hooks.sh was executed by no workflow; only shellcheck's glob parsed it. Run it beside the boot-lock gate. That is safe because module/emulated-soft-reboot.sh execs exactly the `runtime prepare-reboot` invocation the test's fake binary accepts.

- `skills` Vendor the rust-unsafe-review and rust-guidelines skills Vendor two upstream skill sets under .dsh/skills and record them in the skill README: - rust-unsafe-review (google/rust-skills, Apache-2.0): the upstream name is renamed to match its directory, and EVAL.yml, the testcases and the experimental tree are dropped. - rust-guidelines (microsoft/rust-guidelines, MIT): curated to the correctness, universal, ffi and checklist chapters because the rules already vendored from rust-skills cover the rest. Both carry a Hybrid Mount precedence section, and `node .dsh/validate-skills.mjs` reports 19 skills and 0 problems.




## v6.2.3-rc.1


### <!-- 2 --> Fixes

- `runtime` Report a pre-ledger mount snapshot instead of failing the boot A pre-ledger `run/state.json` records only the targets Hybrid Mount touched, never the mounts themselves, so a live mount on one of them cannot be attributed to Hybrid Mount. Rejecting that snapshot stopped the whole pipeline, and APatch/KernelSU drop every module of a boot when the metamodule script exits non-zero, so a device that upgraded from a pre-ledger version was left with nothing mounted: the platform's own `/product/overlay` sits on a target a 6.2.1 session had recorded, which was enough to fail every cold boot. The snapshot is now reported and left untouched, and a persisted ownership ledger from an earlier kernel boot proves the recorded targets are unreachable, so the check also stops firing after any physical reboot. The same age problem hid removed sources in the module list: `scan.ret` outlives the boot that wrote it, so a removed module stayed listed as mounted until something rewrote the cache. A removed source now stays listed only while this boot's ledger still records mounts or VFS rules for it, which keeps active ownership visible for an explicit unload and drops what a reboot already lost. - src/runtime/lifecycle.rs: reject_legacy_mounts -> legacy_mount_conflicts, plus legacy_snapshot_reachable for the boot-scope proof - src/runtime/boot.rs: report_legacy() warns instead of aborting, in start() and cleanup() - src/runtime/device.rs: expose boot_id() so the check can compare it - src/runtime/ledger.rs: owned_module_ids() reads overlay/magic/VFS ownership only, never the committed scan.ret copy - src/runtime/mod.rs: boot_owned_module_ids() backs the module query - src/state.rs: merge_module_snapshot() keeps a removed source only while the ledger still owns it - src/sys/fs.rs: stub sync_parent_directory on non-unix hosts - docs/RUNTIME.md: document both changes - tests: lifecycle conflicts/boot scope and the removed-source query Verified with cargo fmt --check, cargo clippy --workspace --all-targets -- -D warnings, a linux-target clippy run that also builds the boot/device/hot modules, and cargo test -p hybrid-mount (453 passed; the 10 failures are Windows-host path/mount differences that fail identically before this change).




## v6.2.2


### <!-- 1 --> Features

- `runtime` Add VFS hot mounting and safe late-load lifecycle Share boot-scoped ownership, operation locking, readback and recovery across boot mounting, pure-VFS module actions and KernelSU soft-reboot cleanup. Add module load, unload and reload controls designed for both WebUI themes, strict late-load reboot detection, live module snapshots and lifecycle docs.

- `build` Add riscv64 architecture support Restore riscv64 alongside arm64, armv7 and x86_64, which was dropped in 06bcf525. riscv64 is a Tier 3 Rust target: rustup ships no prebuilt std and cargo-ndk has no ABI for it, so xtask builds it straight through the NDK with `-Z build-std=std,panic_abort` against the nightly rust-src component. The NDK only carries a riscv64 sysroot from r27 onward and only for API 35. - xtask: record per-arch clang prefix, API level and cargo-ndk capability; keep riscv64 out of the cargo-ndk invocation and add compile_through_ndk - src/vfs/sys.rs: SYS_ADD_KEY = 217 for riscv64 (same as aarch64) - module/customize.sh: select hybrid-mount-riscv64 - lints.yml: add riscv64 to the android matrix with a build-std check step - rust-toolchain.toml: add rust-src - tests: xtask argv assertions and the installer branch case - docs: mention riscv64 and the NDK r27 requirement



### <!-- 2 --> Fixes

- `webui` Use rounded rectangles for error banner labels

- `vfs` Keep injected dentries off the hijacked filesystem's dentry ops Dentries created by hybridmount are added with d_add()/d_splice_alias() and never went through the hijacked filesystem's ->lookup(), so its private dentry data is not initialized for them: overlayfs' d_fsdata stays NULL. hybridmount_hijack_dentry_ops() still gave such a dentry the foreign dentry_operations table (a copy that only replaced d_revalidate, leaving ovl_dentry_weak_revalidate() reachable) and set DCACHE_OP_REVALIDATE / DCACHE_DONTCACHE without ever clearing the DCACHE_OP_WEAK_REVALIDATE and DCACHE_OP_REAL bits that d_set_d_op() had taken from the superblock. The VFS then called ovl_dentry_revalidate()/ovl_dentry_weak_revalidate() on it; both read dentry->d_fsdata and dereference oe->numlower at offset 0x10, which panics the kernel, and a negative injected dentry reached the same place through hm_d_revalidate()'s forwarding to orig_dops because ownership was decided from d_inode alone. Give the dentries hybridmount creates their own table, hm_owned_dops, with a d_weak_revalidate() of ours, clear every DCACHE_OP_* flag that table cannot serve (HASH, COMPARE, DELETE, PRUNE, REAL), and record ownership in the d_op pointer so negative injected dentries are recognized too and can never be forwarded to the filesystem they were injected into. Dentries adopted from a real ->lookup() still get a working table; when the filesystem has its own dentry_operations and there is no hm_iop to cache a copy in, both the table and the flags are left alone. Also correct the d_revalidate() calling-convention guards to 6.14, where the four-argument form replaced the two-argument one.

- `runtime` Stop reporting a removed runtime temp dir as retained RuntimeTempDir kept a single `cleanup` boolean, so remove_now() cleared the same flag keep() sets. Drop then read the cleared flag and logged "runtime temporary directory retained: ..., reason=disable_umount" for a directory it had itself just deleted, which reads as if disable_umount were on when it was off and puts two contradicting lines in the same boot log. Track the lifecycle explicitly (Remove / Retain / Removed) so Drop only reports a retention when a mount is really being kept alive beneath the directory, and cover both outcomes with unit tests.

- `storage` Withdraw the transient staging mount from the KSU umount list finalize_mount_setup() registers the ext4/tmpfs staging mount point with the KernelSU try-umount list, and teardown() then detaches that mount and removes its directory. The registration was never withdrawn, so the kernel kept replaying a path that no longer existed on every later umount for the rest of the boot: KernelSU: ksu_handle_umount: unmounting: /mnt/<session>/<staging> flags 0x2 withdraw_unmountable() removes the entry again (from REGISTERED_PATHS and from the kernel list through the crate's TryUmount::del), and teardown() calls it once the mount is confirmed detached. commit_unmount_list() now builds the kernel list from the still-registered paths, so withdrawing before that commit works just as well as withdrawing after it. A failed withdrawal stays a warning instead of failing the teardown: the mount is already gone.

- `runtime` Harden hot mounting and reboot cleanup Track exact KernelSU registrations and delete only owned entries during staging teardown, rollback, and soft-reboot cleanup. Install and verify UID isolation before hot rule publication, and reject conflicting rules across UIDs. Pin dentry parents and names during ref-walk revalidation, refresh all seven kernel modules, and detect markerless APatch through its live kernel interface. Add regression coverage and remove superseded implementation documents.

- `mount` Normalize magic mount target propagation Kernel clones inherit the propagation type of the mount they were cloned from, so a MS_BIND from a shared source leaves the target in that peer group. Magic Mount binds staging mirrors and module files this way, so every target added its own `shared:N` entry to the propagation table, while the OverlayFS targets created with OPEN_TREE_CLONE stay private. Apps that read mountinfo for environment checks saw a target set that was half grouped and half ungrouped, with freshly allocated group ids leaving gaps in the ids they had already collected. magic_mount_bind() now unsets the clone with MS_PRIVATE right after the bind, and the directory path repeats it recursively after the staging tree is moved onto the real target. MS_PRIVATE only affects that mount: the source keeps its own peer group, and the kernel releases the group id when its last member becomes private, so the ids stop being consumed. Normalization stays best-effort, but it is no longer silent: once the mount phase ends, the active targets are read back from mountinfo and reported when any of them still belongs to a peer group. mount_entries() and the boot log now carry the propagation type of each entry (`propagation=private|shared:N| slave:N`) so a change in the propagation table is visible from both sides.



### <!-- 5 --> Miscellaneous

- `vfs` Refresh the prebuilt hybridmount modules




## v6.2.1


### <!-- 1 --> Features

- `lkm` Embed symbol-aware loader and VFS candidate fallback

- `webui` Show tmpfs VFS and Nuke installation capabilities

- `vfs` Add the hybrid-mount vfs CLI Expose the hybridmount provider to userspace through a new `hybrid-mount vfs` subcommand that manages rules and isolated uids over the existing keyring channel: rule add/del/list/clear (including whiteout and opaque), uid add/del/list, plus version/doctor/load. The entry point parses arguments and prints help without touching the kernel; `hybrid-mount` with no arguments still runs the mount pipeline, and `lkm-load`/`vfs-doctor` keep their contracts. Usage errors exit 2 (new VfsCliUsage error), while every pre-existing command keeps exit 1. Move the foreign NoMount probe out of pipeline.rs into vfs/guard.rs, where it sits next to the provider classification it shares with the doctor, and reuse the read-only presence check instead of a second copy of it. Document the command contract in docs/VFS_CLI.md together with the confirmed implementation proposal.

- `webui` Show the VFS provider kind in the installation state Add a "VFS type" row to the About page's installation state in both UI styles, showing LKM for a provider registered by a loaded module and Built-in for one compiled into the kernel image, and "Not verified" when neither module table lists it. install-state gains vfs_type, classified read-only from /proc/modules and /sys/module/hybridmount by the existing ModulePresence logic, so a status query never turns into an insmod. It stays independent of vfs_supported, which still requires the key type to answer this boot, so "LKM" next to an unsupported VFS remains explainable rather than contradictory. The WebUI normalizer accepts only the two known kinds and downgrades everything else to unknown, so an older backend or corrupt payload cannot leak an unnamed string into the UI.

- `webui` Surface every startup problem as a status banner The status tab only rendered the first problem it could find, and several of them never reached the screen at all: per-module mount_error markers stayed on the modules tab, a foreign VFS provider was hidden behind vfs_supported, and a failed status load only produced a toast that disappears on its own. collectStatusErrors() now gathers all of them into one ordered list, and an empty list is what keeps the banner off screen, so a healthy device never sees it. Each entry carries an i18n code plus the raw value that belongs to that sentence, so both skins say the same thing in every locale. The covered cases are a failed status load, a failed module scan, the startup stage and reason with its roll-back state and left-over targets, a foreign or failing VFS provider, per-module mount failures with their reasons, and an unreadable startup snapshot. Both skins render it above the rest of the page with role="alert": md3 gets a new StatusErrorBanner component that replaces the narrower failure card, miuix keeps its status card and adds the same banner underneath. sysStore and moduleStore now record why a load failed instead of only firing a toast. VITE_MOCK_STATUS_ERROR=1 pnpm dev renders the banner for manual checks. The simulated failure lives in the dev-only mock module, which production builds never load, so a shipped WebUI can only report what the device actually said.



### <!-- 2 --> Fixes

- Show nuke backend accurately

- `vfs` Propagate spawn failures in the vfs CLI tests rust-lints failed on `cargo clippy --workspace --all-targets -- -D warnings`: the `run` helper in tests/vfs_cli.rs called `expect`, which the workspace denies. The helper is a free function in an integration test, so clippy's `allow-expect-in-tests` never covered it, even though the unit tests in src/** that do use `expect` pass. Return `io::Result<Output>` and let each test propagate with `?` instead of relying on a lint allowance that does not apply here.



### <!-- 5 --> Miscellaneous

- French translation enhancement (#478) Co-authored-by: PifGadget92 <tiktok.ds@outlook.com>

- `webui` Fix prettier formatting in info.vue The nuke summary line exceeded the print width, so the webui-lints job failed on `prettier --check`.




## v6.2.1-rc.3


### <!-- 2 --> Fixes

- `vfs` Probe on every boot and hide unavailable backend



### <!-- 5 --> Miscellaneous

- `release` Temporarily disable KernelSU mirror publishing




## v6.2.0


### <!-- 2 --> Fixes

- P2 high-priority security and stability fixes - HM-RUST-009: Add mountsource configuration validation * Prevent config injection via malformed mountsource values * Accept only known sources (KSU, APatch, overlay) or absolute paths * Add 3 new test cases for validation logic - HM-RUST-011: Implement stale temp file cleanup on startup * Auto-cleanup orphaned .tmp files from previous crashes * Prevent disk space exhaustion from accumulated temp files * Clear current process remnants + 24-hour-old files - HM-RUST-010: Fix mount_error marker cleanup to be file-only * Remove only marker files, never recursively delete directories * Prevent accidental data loss from unexpected directory structures * Add type checking and enhanced logging Tests: All 216 tests pass (+6 new) Security: 3 attack vectors blocked Stability: Improved crash recovery Co-Authored-By: Claude Fable 5.1 <noreply@anthropic.com>

- Make runtime writes and boot guards resilient

- `webui` Align contracts and clean up Miuix components

- `config` Accept retired daemon setting during upgrades Preserve active configuration and module rules when daemon_startup_mode remains from an older release. Continue rejecting unknown fields and malformed values.

- `notify` Upgrade to tgbot 0.48 and migrate document uploads Upgrade tgbot to 0.48 and migrate single-document and media-group uploads to the new caption and conversion APIs. Preserve HTML formatting and topic routing, with offline request-construction regression coverage. All PR checks passed.

- `notify` Avoid quoted multipart fields in tgbot 0.48 Pin tgbot to 0.46 until its flattened multipart serialization is fixed. Replace Debug-only payload assertions with loopback HTTP tests for document and media-group uploads.



### <!-- 3 --> Documentation

- Record completed fixes and pending device validation

- Remove completed development log and retain pending validation



### <!-- 5 --> Miscellaneous

- Remove redundant backend helpers

- Align build documentation and maintenance tooling

- `webui` Update compatible dependencies and normalize lockfile Update the seven compatible WebUI dependencies and normalize the lockfile to repository formatting. WebUI lint, all 69 tests, type checks, production build, Android checks and dependency audits passed.




## v6.1.4


### <!-- 1 --> Features

- `webui` Animate module expansion



### <!-- 2 --> Fixes

- 修正文档中的描述和注释，确保语义清晰

- `module` 修正黑名单中的拼写错误

- Follow symlinks for overlay target metadata

- Preserve overlay staging and size shallow copies

- Fail closed on invalid boot config

- `webui` Fail closed without manager bridge



### <!-- 5 --> Miscellaneous

- Redesign SelectField & status page

- Reduce feedback latency




## v6.1.3


### <!-- 1 --> Features

- `webui` Show blacklist reasons in modules tab

- `config` Fall back to defaults on load failure



### <!-- 2 --> Fixes

- Fix umount all mountpoint Currently, only non-overlay mounts should be uninstalled.

- `webui` Localize mount target counts



### <!-- 5 --> Miscellaneous

- French translation fixes and enhancements

- `webui` Format pnpm lockfile

- French translation fixes and enhancements




## v6.1.2


### <!-- 4 --> Tests

- Skip long xattr probe when filesystem limit is reached

- Derive version assertion from package metadata



### <!-- 5 --> Miscellaneous

- Use tag as release package version

- Complete and fix Turkish (tr-TR) WebUI locale translations




## v6.1.1


### <!-- 1 --> Features

- Add APatch LKM fallback and module safeguards

- `scanner` Enforce module identity with validated ModuleId Introduce a ModuleId newtype as the single validation boundary and use it throughout config rules, blacklist, scanner records, mount tree, plan, and state snapshots while keeping the JSON/TOML wire format unchanged. Scanner now rejects duplicate declared module IDs instead of silently sorting, skips directories whose name disagrees with module.prop, and turns an unreadable module root into a fatal scan error instead of an empty list. Entry-level read errors are logged and skipped explicitly. Closes plan phase 2 (PR5) and gap G08.

- `mount` Roll back the whole pipeline through one transaction Register every successful side effect in MountTransaction: runtime temp dir, overlay storage, magic staging, intermediate overlay staging, overlay child and shallow mounts, magic bind/move targets, and the KernelSU try-unmount list. Rollback-only actions unmount targets deepest-first and are skipped on successful commit unless cleanup fails, in which case commit rolls back mounted targets as well. Pipeline rollback now verifies mountinfo subtree IDs against a pre-execution baseline instead of assuming targets were not previously mounted. AtomicBool-gated fault injection covers overlay Nth-target, magic, KSU commit, state save, mountinfo read, EBUSY unmount, and staging removal failures, with Linux mount-namespace tests. Closes plan phase 3 (PR8) and gap G13.

- `observability` Add low-overhead boot phase timing - Add an RAII PhaseTimer that logs status=ok on finish and status=aborted when an early return drops the guard. - Instrument startup/config/scan/plan/storage/overlay/magic/state/ rollback/cleanup in the mount pipeline with phase= on key failure logs. - Log aggregate plan metrics including MountTree::node_count. - Keep per-module and per-mount details at debug level.



### <!-- 2 --> Fixes

- Avoid self-named partition alias mounts

- Unify active mount targets and expand readme locales

- `config` Fail closed on corrupt config and persist atomically - Config::load_or_default now returns Result: a missing config file still yields defaults with a config_missing flag, while corrupt or unreadable files stop the pipeline with path context instead of silently falling back to Overlay mode. - Reuse sys::fs::atomic_write for Config::save; file and parent directory are fsynced, temp files are cleaned up on failure, and symlinked config targets are rejected instead of being silently replaced by rename. - Reject global default_mode=ignore during parse, patch and save; keep per-module/per-path ignore rules working. - Treat a corrupt module_blacklist.toml as an error (fail closed); a missing blacklist file remains a normal empty blacklist. - Move config tests to src/config_tests.rs via #[path] sibling module. - Record PR4 status in docs/RUST_AUDIT_PLAN.md (§8, G03/G04/G07). Verified with cargo fmt, clippy -D warnings, workspace tests (117 on host), stable 1.97 tests, and x86_64-unknown-linux-gnu / aarch64-linux-android checks including test-only compilation.

- `storage` Adapt ext4 block size for large images

- `webui` Preserve module version display

- `magic` Make executor failures transactional Return structured bind, move, symlink, whiteout, replace, and no-op outcomes from Magic Mount execution. Record only real mount targets as active while registering staging paths for rollback, and propagate direct-child failures instead of continuing with a partial stage. Treat failed read-only remounts and mount moves as errors, immediately unwind the just-created mount, and let the existing MountTransaction roll back earlier Magic and Overlay effects. Add rootless fake operations plus bind/remount/move/symlink fault gates, serialize process-global fault tests, and move the Linux executor matrix into exec_tests.rs. Closes audit plan PR9; Android real-device candidate validation remains a release gate.

- `mount` Exclude apex from managed partitions Prevent the metamodule from mounting the apexd activation tree and blacklist MoveCertificate, which manages its own certificate mounts. Refs #403

- `state` Derive is_mounted from mountinfo and expose boot diagnostics - scan.ret.is_mounted is no longer derived from the plan: the pipeline confirms executed targets against mountinfo, maps them back to modules through the shared mount tree, and adds symlink/whiteout-only magic modules from executor stats. - RunState now records state_load (missing/loaded/corrupt/io_error), failed_stage, rollback_status and leftover_mount_targets, so status can distinguish mount failure, clean rollback and incomplete rollback. - Failure paths rewrite scan.ret back to all-unmounted after rollback. - confirmed_active_mounts keeps executor attempt counts separate from the final mountinfo-confirmed active targets. - Add wire snapshot tests for modules/status/install-state/clear-errors and legacy-state deserialization coverage.

- `storage` Close Stage 4 overlay and ext4 audit gaps - G05: strict cleanup paths now propagate mountinfo probe failures and re-read mountinfo after detach; best-effort probing remains Drop-only. - G06: tmpfs to ext4 fallback verifies the tmpfs mount is gone and fails closed when unmount or verification fails. - G09: reset_image_files removes only the exact modules.img file, preserving user backups like modules.img.bak. - Add 64-layer boundary table tests (0/1/63/64/65/128) and a mountinfo failure injection test for overlay staging cleanup. - Add ext4 sizing tests for hardlinks, sparse files, symlinks and special entries, plus an e2fsck 0..=3 exit-code contract helper/test. - Keep the ext4 loop device in StorageHandle for explicit teardown detach and add bounded EBUSY retry with exponential backoff for loop attach/mount/detach.



### <!-- 3 --> Documentation

- `webui` Complete French localization



### <!-- 5 --> Miscellaneous

- Harden mount planning and tooling

- `mount` Add MountTransaction and Result mount probes Turn is_mounted into Result<bool> backed by a shared MountSnapshot query layer, with a best-effort helper reserved for Drop cleanup paths. Update the overlay, pipeline, and storage call sites so mountinfo failures propagate instead of being mistaken for unmounted targets. Add MountTransaction as the cleanup journal for mount side effects: reverse-order rollback, explicit commit/disarm/rollback, aggregated failure reports, Drop as last defense, and retainable actions that only commit(true) may keep for disable_umount. Wire it into intermediate overlay staging cleanup without changing mount execution order. Closes plan PR6/7 and gap G15; full pipeline integration follows in PR8.

- `errors` Introduce structured errors and subprocess runner - Add ErrorClass (transient/permanent/manual-recovery) with an exhaustive classify() match covering every Error variant. - Add IoError and ContextError backed by CausalError so mount/storage/LKM/ state boundaries translate io, rustix, procfs, serde and subprocess errors instead of pre-formatting Error::Msg strings. - Add a unified subprocess runner with bounded head+tail output capture, independent total and I/O drain timeouts, explicit exit-code policies and env-redacted Debug output. - Migrate e2fsck, mke2fs, getprop, insmod and ksud/apd production call sites. - Mark PR10 abandoned and PR11 implemented in the Rust audit plan.

- `deps` Converge on rustix and slim zip/tokio features PR2 (rustix convergence): - Replace extattr lgetxattr/lsetxattr with a two-step rustix xattr helper (length query + Vec::with_capacity + spare_capacity), covering long SELinux contexts. - Replace the hand-written libc::lchown FFI with rustix chownat AT_SYMLINK_NOFOLLOW. - Replace libc EINTR/EAGAIN/EBUSY/ESTALE and ELOOP/EBUSY constants with rustix Errno constants; migrate test unshare to rustix unshare_unsafe. - Drop direct extattr and libc dependencies. PR3 (build dependency slimming): - xtask zip: default-features=false with only deflate-flate2-zlib-rs, removing aes/bzip2/deflate64/lzma/zstd/xz from the build. - notify tokio: full -> rt-multi-thread plus a minimal-runtime test. - cargo tree: xtask 385->322 lines, notify 284->273 lines.

- French translation (#401) Co-authored-by: PifGadget92 <tiktok.ds@outlook.com>

- Remove stale audit plan and trim redundant tests




## v6.1.0


### <!-- 1 --> Features

- Add active mounts computation and enhance backend card styling

- Implement cloneAppConfig function and add tests; enhance config handling

- Add module blacklist support and enhance configuration handling

- Add module filtering support and implement swipe navigation

- Enhance overlay layer metadata handling and improve logging



### <!-- 2 --> Fixes

- Simplify overlay execution plan type

- `webui` Restore touch swipe navigation



### <!-- 5 --> Miscellaneous

- `blacklist` Add self-mounting modules

- Fix Turkish character rendering in Material 3 UI (#399) Fixes Turkish characters appearing thinner in the Material 3 UI by correcting the font variable reference. Tested on device.

- Adjust modules toolbar width and margin for better layout refactor: update swipe pager thresholds and locking logic for improved responsiveness




## v6.0.1


### <!-- 1 --> Features

- Implement shallow overlay directory handling and metadata cloning



### <!-- 2 --> Fixes

- Avoid duplicate partition symlink scans




## v6.0.0


### <!-- 1 --> Features

- `core` Implement Stage 1 foundation - Cargo manifest for the from-scratch rebuild - defs: shared paths and constants for the new architecture - errors: unified error type with From conversions - logging: RUST_LOG-aware init (logcat on Android, stderr on host) + panic hook - config: TOML schema + defaults + load/save/gen-config/show-config core with 10 unit tests

- `magic-mount` Implement Stage 2 magic mount engine - node tree (RegularFile/Directory/Symlink/Whiteout) with merge and builtin partition promotion rules - read-only module scan: module.prop, disable/remove/skip_mount, .replace, whiteout detection - mount execution on Linux/Android: bind, replace, tmpfs skeleton, mirror, read-only remount - KernelSU try-umount list integration via ksu crate (v4 line disabled, MNT_DETACH flush) - planner extension point: collect only modules/paths selected as magic - 11 new unit tests; verified on host, x86_64-linux and aarch64-android targets

- `overlayfs` Implement Stage 3 overlayfs and storage backends - fsopen overlay primary path + escaped legacy mount(2) fallback (v4.2.0 semantics) - >64 lowerdir staging split, mountinfo child-mount rebuild with immediate-unmount rollback - tmpfs staging gated on CONFIG_TMPFS_XATTR; ext4 loop image with mkfs.ext4/e2fsck/SELinux/nuke - KSU try-umount registration now deduplicated with ignore-partition rules (v4.2.0 semantics) - 17 new unit tests for escaping, layer splitting, child path calc, image sizing; verified host/linux/android

- `plan` Implement Stage 4 hybrid planner - read-only module inventory scanner (module.prop, state markers, system entries) - rule priority: path rule > module default_mode > global default_mode - one backend per path with explicit PlanConflict errors (cross-module and in-module) - overlay lowerdirs aggregated per partition, directory rules direct, file rules staged for shallow layer - magic module ids + path allowlist mapped to Stage 2 Selection - module-source immutability regression test; 18 new unit tests

- `cli` Implement Stage 5 CLI and mount pipeline - hand-written arg parsing (no clap); full command contract of plan section 4.2 - save-config --payload hex JSON with merge semantics (null clears module default_mode) - show-config / gen-config / modules / status / version / install-state / clear-mount-errors / emulated-soft-reboot - no-arg pipeline: config -> read-only scan -> plan -> overlayfs -> magic mount -> KSU try-umount commit -> snapshots - shallow file-overlay staging under run dir; magic stats and run/state.json snapshot - scan.ret module list reflects plan backend and config rules; 14 new unit tests

- `webui` Implement Stage 6 WebUI core with dual UI - Vue 3 + Vite + TypeScript + vue-i18n, Miuix default with on-demand MD3 switch - shared lib layer: types/constants/api (kernelsu.exec + hex payload)/api.mock/stores - Miuix and MD3 Status/Config/Modules/Info pages; path-rule editor, module search/filter/rules, mount-error clearing, reboot confirm - dynamic locale loading with en/zh complete; CLI contract adapted (config/status/install-state/clear-mount-errors) - lint, typecheck and production build all pass; dual UI chunks verified

- `webui` Migrate legacy locales and surface mount errors in scan.ret - migrate es-ES/id-ID/it-IT/ja-JP/ru-RU/uk-UA/vi-VN/zh-TW/tr-TR to vue-i18n message structure via semantic key mapping; removed-feature keys are dropped - language picker now exposes en, zh and the 9 migrated locales (includes tr-TR and id-ID) - scan.ret gains mount_error + suggest_ignore fields so both UIs can render the module page contract - 71 rust tests pass; webui lint/typecheck/build pass

- `release` Implement Stage 8 module scripts, xtask and CI - module scripts: metainstall (symlink-only partition handling), customize (wizard + config seed), metamount (boot entry), uninstall - xtask: webui build with MODULE_ID injection, cargo cross build, module.prop render, zip packaging, update.json, notify command - tools/notify: Telegram helper with topic 6/37, farming-style captions, skip without secrets - CI: build/release/lints/notify/license-header/auto-label/auto-blacklist/dependency-audit adapted to rehybrid-mount single flavor - update.json, changelog.md, cliff.toml; shellcheck clean; workspace fmt/clippy/test pass

- `build` Support arm64, armv7 and x86_64 packages

- `webui` Restore dual MD3 and Miuix interfaces Rebuild the Vue WebUI around the 4.2.0 mobile layout, unify dialogs and action controls, restore dynamic branding and contributor metadata, and align the backend config/status contract. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- Align runtime mount behavior and WebUI Restore the dynamic module description and directional MD3/Miuix page transitions. Respect OverlayFS unmount registration settings and neutral mount sources for ignored partitions. Refresh compatible Rust, WebUI, and Actions dependencies while keeping TypeScript 7 isolated until the lint toolchain supports it. Co-authored-by: YC酱luyancib <luyancib@qq.com> Co-authored-by: dependabot[bot] <49699333+dependabot[bot]@users.noreply.github.com>

- `webui` Add Miuix runtime status banner



### <!-- 2 --> Fixes

- `i18n` Align recovered Turkish commits with final architecture - tr-TR.json key structure aligned with final en message set (semantic migration restored) - README_TR.md rewritten for the ReHybrid-Mount architecture - README.md keeps Turkish language link recovered from the original commit - drop one-shot legacy migration script that referenced removed-feature key names - all 11 locale key sets are subsets of en; picker dynamically includes tr-TR and id-ID

- `ci` Grant packages read for dependency audit container

- `ci` Add cargo xtask alias used by workflows

- `ci` Use bash shell in container jobs and broaden triggers

- `ci` Build Android via cargo-ndk and install shellcheck on demand

- `xtask` Drop target arg from cargo-ndk build call

- `ci` Pin working Telegram notifier API Roll tgbot back to 0.46 because 0.47 serializes flattened multipart caption fields as JSON values, causing Telegram to reject the parse mode at runtime. Ignore the affected 0.47 line until upstream fixes its form serializer.

- `config` Accept legacy custom mount entries Ignore and omit the retired custom_mounts field during upgrades so otherwise valid legacy configuration does not fall back to defaults. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- `mount` Restore reliable module snapshots Split whole-module overlays below partition roots, persist the scanned module list before fallible mount phases, and rebuild missing or invalid snapshots for the WebUI. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- `webui` Simplify status and action controls Remove the redundant status compatibility card, keep refresh as an accessible icon action, center the Miuix module toolbar, and flatten the MD3 toast. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- `state` Persist mount plan before execution Write the WebUI state snapshot immediately after planning so backend selections remain visible when a later mount fails. Reuse and atomically update the same state after successful execution without adding a daemon. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- `mount` Restore reliable staged module mounting Restore v4.2-style prepared trees across managed partitions, use unpredictable transient mount roots, and persist actual APatch/KernelSU boot state. Format and audit ext4 staging images through the pinned pure-Rust fork, retain loopdev mounting, and invoke KernelSU NukeExt4Sysfs after successful ext4 mounts. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- `webui` Show actual boot storage state Display the effective APatch/KernelSU mount source and distinguish retained staging paths from storage released after a successful boot. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- `mount` Restore backend switching and status

- `storage` Restore reliable ext4 staging



### <!-- 3 --> Documentation

- Add ReHybrid-Mount implementation plan

- Record Stage 0-5 implementation progress in plan



### <!-- 5 --> Miscellaneous

- Init ReHybrid-Mount from scratch

- Add Turkish (tr) translation support. (#379) Since my native language wasn't available in the WebUI, it felt a bit unusual to use. That's why I decided to localize it into Turkish. I hope you accept it. Thanks...

- Add Turkish README localization. (#380)

- Add README_TR.md links to the two required sections (#381)

- `repo` Prepare v6 as the new dev line Point development and release automation at dev, remove obsolete backend-specific WebUI styles, restore the maintenance templates that remain useful, and document how legacy history and contributors are retained.

- `history` Preserve legacy dev contributors Connect the v4 development history as a parent of the rebuilt v6 line without restoring the retired daemon, Kasumi, flavor, or React code trees.

- Finalize Hybrid Mount branding Retire completed reconstruction scaffolding and redundant build or notification entrypoints. Refresh user-facing and architecture documentation while preserving stable runtime contracts and contributor history. Co-authored-by: YC酱luyancib <luyancib@qq.com>

- `mount` Unify backends on shared node tree Drive OverlayFS staging and Magic Mount execution from one backend-annotated tree, including symlink, replace, and whiteout semantics. Co-authored-by: Tools-cx-app <localhost.hutao@gmail.com>

- Fix mixed partition mount planning
