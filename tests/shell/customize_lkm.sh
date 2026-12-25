#!/bin/sh
# shellcheck disable=SC1090
# SPDX-License-Identifier: GPL-3.0-only

set -eu

ROOT_DIR=$(CDPATH='' cd -- "$(dirname -- "$0")/../.." && pwd)

run_case() {
  case_name="$1"
  ksu_value="$2"
  apatch_value="$3"
  expect_lkm="$4"
  arch_value="${5:-arm64}"
  expect_vfs="${6:-yes}"
  case_dir=$(mktemp -d)
  mkdir "$case_dir/binaries"
  case "$arch_value" in
    arm) target=armv7 ;;
    x64) target=x86_64 ;;
    *) target=$arch_value ;;
  esac
  printf '%s' "$target" > "$case_dir/binaries/hybrid-mount-$target"
  mkdir "$case_dir/lkm"
  mkdir -p "$case_dir/vfs/src" "$case_dir/vfs/binaries"
  : > "$case_dir/vfs/src/hybridmount.c"

  (
    MODPATH="$case_dir"
    ARCH="$arch_value"
    KSU="$ksu_value"
    APATCH="$apatch_value"
    export MODPATH ARCH KSU APATCH

    ui_print() { :; }
    abort() { echo "$*" >&2; exit 1; }
    # Stop after copying the binary, before the installer accesses /data/adb.
    set_perm() { exit 0; }

    . "$ROOT_DIR/module/customize.sh"
  )

  test "$(cat "$case_dir/hybrid-mount")" = "$target"
  rm "$case_dir/hybrid-mount" "$case_dir/binaries/hybrid-mount-$target"
  rmdir "$case_dir/binaries"
  if [ "$expect_lkm" = "yes" ]; then
    test -d "$case_dir/lkm"
    rmdir "$case_dir/lkm"
  else
    test ! -e "$case_dir/lkm"
  fi
  if [ "$expect_vfs" = "yes" ]; then
    test -d "$case_dir/vfs/binaries"
    rmdir "$case_dir/vfs/binaries"
  else
    test ! -e "$case_dir/vfs/binaries"
  fi
  test -f "$case_dir/vfs/src/hybridmount.c" ||
    { echo "FAIL: $case_name dropped vfs/src" >&2; exit 1; }
  rm -rf "$case_dir/vfs/src"
  rmdir "$case_dir/vfs"
  rmdir "$case_dir"
  printf '%s installer branch: ok\n' "$case_name"
}

run_case "KernelSU arm64" "true" "" "no"
run_case "APatch arm64" "" "true" "yes"
run_case "APatch armv7" "" "true" "yes" "arm" "no"
run_case "APatch x86_64" "" "true" "yes" "x64" "no"
run_case "APatch riscv64" "" "true" "yes" "riscv64" "no"

for arch in arm64 arm x64 riscv64; do
  case_dir=$(mktemp -d)
  message=$(
    MODPATH="$case_dir"
    ARCH="$arch"
    KSU=true
    APATCH=
    ui_print() { :; }
    abort() { printf '%s\n' "$*"; exit 0; }
    . "$ROOT_DIR/module/customize.sh"
  )
  case "$arch:$message" in
  arm64:*arm64\ or\ universal* | arm:*armv7\ or\ universal* | x64:*x86_64\ or\ universal* | riscv64:*riscv64\ or\ universal*) ;;
  *) echo "FAIL: missing architecture: $arch: $message" >&2; exit 1 ;;
  esac
  rmdir "$case_dir"
done
printf 'Installer architecture hints: ok\n'
