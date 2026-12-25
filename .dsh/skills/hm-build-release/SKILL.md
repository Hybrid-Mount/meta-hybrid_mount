---
name: hm-build-release
description: 用 cargo xtask 构建 Hybrid Mount 模块包（普通版四架构与 Wear 三架构，支持分包与通用包），并处理 update.json、changelog、Telegram 通知与发布流程。
whenToUse: 需要打包可刷入的 KernelSU/APatch zip、生成 update.json/changelog，或执行与复核发布流程时。
---

# 构建与发布

## 构建

```bash
cargo xtask build            # debug：普通版 + Wear 双包
cargo xtask build --release  # release 构建
cargo xtask build --ci -t arm64  # CI 按架构编译，--ci 等价 --release
cargo xtask build --release --flavor wear  # 仅 Wear（normal 为仅普通版）
```

`xtask` 构建流程（`xtask/src/main.rs`）：

1. `-t/--target` 选择 `arm64`、`armv7`、`x86-64`（别名 `x86_64`）、`riscv64` 或 `universal`（默认）。ARM 和 x86_64 使用 API 26，RISC-V 使用 API 35 和直接 NDK + build-std，仅支持普通版。
2. 一次编译所选架构，按 `MODULE_ID=hybrid_mount`、`WEBUI_FLAVOR=normal|wear` 将前端构建到 `output/webui-<flavor>/`。
3. 在 `output/stage-<flavor>-<target>/` 组装模块并生成 `module.prop`，写入 `packageFlavor`、`packageTarget` 和各自的 `updateJson`。内核预编译件只进入 arm64 和通用包。
4. 产物名见 `docs/KERNELSU_MODULES.md`。CI 用 `.github/scripts/package_artifacts.py` 检查目标、架构、更新渠道、版本、来源修订和哈希。

版本来源：

- 版本 = 根 `Cargo.toml` 的 `package.version`；
- `versionCode` = (major*100000 + minor*1000 + patch) * 1000 + 槽位（正式版槽位 999，预发布见下）。

生成物（已 gitignore，勿手改/提交）：`output/`（前端、staging 与 ZIP）。

外部依赖：cargo-ndk、Android NDK、pnpm。

## Tag 约定与 versionCode

发布 tag 必须是合法 semver，**patch 不允许前导零**：`v6.2.1` 可以，`v6.2.01` 不行——
Cargo 会拒绝 `version = "6.2.01"`，而 tag 已经推上去了。预发布写成 `-<stage>.<number>`，
stage 取 `alpha` / `beta` / `rc`，number 为 1–99。

```bash
cargo xtask release-version v6.2.1        # version=6.2.1        version_code=602001999 prerelease=false
cargo xtask release-version v6.2.1-rc.1   # version=6.2.1-rc.1   version_code=602001301 prerelease=true
```

打 tag 前先跑一次：它同时校验 semver、算出 versionCode、判断是否预发布。workflow 用的
就是这条命令，所以本地通过 = CI 通过。

versionCode 的预发布槽位**低于**对应正式版（`rc.1` = …301 < 正式版 = …999）：设备只在
code 更高时才收到更新，若预发布高于正式版，试过预发布的设备将永远收不到正式版。新 code
一律高于历史上按整数发布的 code（`v6.2.0` = 602000），因此老设备升级链路不受影响。

## update.json

```bash
cargo xtask update-json <version> <version_code> <normal_zip_url>
cargo xtask update-json <version> <version_code> <wear_zip_url> --flavor wear
```

分别写 `update.json`、`update-wear.json`，避免更新切换 flavor。默认 changelog URL 指向 dev 分支的 `changelog.md`，可用 `--changelog` 覆盖。

## Telegram 通知

工作流通过 `Tools-cx-app/telegram-upload-bot@v0.3.0` 上传 `packages/*.zip`。`topic_id` 在日常构建中为 37，在发布流程中为 6。

## 发布流程（`.github/workflows/release.yml`）

1. `cargo xtask release-version` 校验 tag 并统一生成版本事实；验证 VFS 产物来源。
2. 五个矩阵任务执行 `cargo xtask build --release -t <target>`，分别校验并上传 `package-<target>`。
3. release job 汇总 7 个分包和 2 个通用包，运行 `package_artifacts.py packages --target all`，对两个通用包执行官方 dry-run precheck。
4. 将 9 个 ZIP 上传到同一份草稿，`.github/scripts/release-assets.cjs` 核对每个附件的文件名和 SHA256 后发布并检查 immutable。
5. 两个更新渠道分别指向对应的通用包，同步版本与 changelog 到 dev 后发送 Telegram 通知。

目录只匹配 `Hybrid-Mount-*.zip`。普通版分包使用 `_Normal`，Wear 包使用 `_Wear`，确保目录只选中普通版通用包。

分支模型：`main` 稳定，`dev` 开发，PR 目标为 `dev`。

## 本地发布前清单

- [ ] hm-verify 全绿
- [ ] `cargo xtask release-version <tag>` 通过，且 versionCode 高于当前线上版本
- [ ] `Cargo.toml` 版本与预期一致
- [ ] `changelog.md` 已按 `cliff.toml` 约定生成
- [ ] LKM 二进制与 `module/lkm/binaries/list.txt` 校验和一致
