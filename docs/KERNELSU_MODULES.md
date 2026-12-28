# KernelSU Modules distribution

Hybrid Mount publishes from this public repository. Its permanent module ID is
`hybrid_mount`; it does not need to match the repository name. The root
`module.yaml` supplies the catalog metadata from the default branch, `main`.
Versions and download URLs come from the release ZIP's generated `module.prop`.
The manifest declares API 26 as the module minimum; the riscv64 binary uses
API 35, while arm64, armv7, and x86_64 use API 26.

## Initial registration

1. Enable **Settings → General → Releases → Enable release immutability** before
   publishing a new release. Existing releases do not become immutable.
2. Install the read-only [KernelSU Modules GitHub App](https://developers.kernelsu.org/)
   for `Hybrid-Mount/meta-hybrid_mount`. An organization owner may need to approve it.
3. In the [developer portal](https://developers.kernelsu.org/), open **My repositories**,
   run **Precheck**, confirm `hybrid_mount`, and select **Submit for inclusion**.
4. Wait for the first submission's maintainer review. A successful package precheck
   or GitHub release does not itself mean the module has been listed.

## Releases

Integrate `dev` into `main` and wait for **Build Hybrid Mount** to pass before
tagging. The release workflow resolves the tag through `cargo xtask release-version`,
builds all four Android binaries, and verifies the prebuilt VFS source digests.
The official `KernelSU-Modules/tools/actions/module-release` action checks the
universal ZIP against `module.yaml` in dry-run mode. The precheck pattern
`*ount-*-*.zip` matches the validator's normalized filename and the
legacy universal asset. The workflow passes only the verified universal ZIP to
the precheck because this pattern also matches architecture splits. The workflow checks the names and SHA-256
digests of all five uploaded assets before publishing the draft, then verifies
`immutable: true`.

## Building and selecting packages

`cargo xtask build --release` produces one universal ZIP with all four architectures.
Use `-t` or `--target` to select `arm64`, `armv7`, `x86-64` (also `x86_64`) or
`riscv64`. Only arm64 and universal packages include the prebuilt kernel modules.
The filenames in `output/` use `x86_64` for x86 and follow these patterns.

- `Hybrid-Mount-{version}-{commit_count}-{arch}.zip`
- `Hybrid-Mount-{version}-{commit_count}-universal.zip`

The catalog pattern `Hybrid-Mount-*-universal.zip` selects the universal package. Manager
updates follow `update.json` to that ZIP, including after a single-architecture
install. Every ZIP includes the same `webroot/index.html`. The WebUI loads the
watch layout when BakaSU reports `isRunningInWearOS() === true`. Remote phone
sessions and managers without this API use the saved phone layout.

CI collects four single-architecture ZIPs. Releases add the universal ZIP.
`.github/scripts/package_artifacts.py` validates the complete set before upload.
With `TELEGRAM_BOT_TOKEN` and `TELEGRAM_CHAT_ID` configured,
`Tools-cx-app/telegram-upload-bot@v0.3.0` sends development builds to topic 37
and release builds to topic 6. Tag builds send the release message after the
version sync to `dev`.

For `v6.2.3`, `version=6.2.3` and `versionCode=602003999`, higher than
`v6.2.3-rc.3` (`602003303`). Never move or reuse a published tag or replace its
ZIP; corrections require a new version and a higher `versionCode`.

The **KernelSU Modules** Check Run and the portal show catalog validation after
submission. Android/GKI ABI and device behavior still require device validation.

References: [Getting started](https://developers.kernelsu.org/docs/zh-CN/getting-started),
[module.yaml](https://developers.kernelsu.org/docs/zh-CN/module-yaml),
[Releasing](https://developers.kernelsu.org/docs/zh-CN/releasing).
