# SPDX-License-Identifier: GPL-3.0-only
"""Validate one target, the CI splits or the complete release before distribution."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zipfile


ARCHS = {
    "normal": ("arm64", "armv7", "x86_64", "riscv64"),
    "wear": ("arm64", "armv7", "x86_64"),
}


def expected_packages(target):
    target = target.replace("x86-64", "x86_64")
    return {
        (flavor, arch)
        for flavor, archs in ARCHS.items()
        for arch in (*archs, "universal")
        if target in (arch, "all") or (target == "split" and arch != "universal")
    }


def inspect_package(path, *, allow_legacy):
    with zipfile.ZipFile(path) as archive:
        names = archive.namelist()
        if len(set(names)) != len(names) or "module.prop" not in names:
            raise ValueError(f"duplicate ZIP entries or missing module.prop: {path.name}")
        lines = archive.read("module.prop").decode().splitlines()
        prop = dict(line.split("=", 1) for line in lines if "=" in line)
        flavor = prop.get("packageFlavor")
        legacy = allow_legacy and "packageTarget" not in prop
        target = "universal" if legacy else prop.get("packageTarget")
        if flavor not in ARCHS or target not in (*ARCHS[flavor], "universal"):
            raise ValueError(f"unsupported flavor or target: {path.name}")

        suffix = "_Wear" if flavor == "wear" else ""
        if flavor == "normal" and target != "universal":
            suffix = "_Normal"
        version = prop.get("version")
        if not version or not prop.get("versionCode", "").isdecimal():
            raise ValueError(f"invalid package version: {path.name}")
        ending = "" if legacy else f"-{target}"
        match = re.fullmatch(rf"Hybrid-Mount{suffix}-{re.escape(version)}-([0-9]+){ending}\.zip", path.name)
        if prop.get("id") != "hybrid_mount" or not match:
            raise ValueError(f"package identity mismatch: {path.name}")
        update = "update-wear.json" if flavor == "wear" else "update.json"
        update_url = f"https://raw.githubusercontent.com/Hybrid-Mount/meta-hybrid_mount/dev/{update}"
        if prop.get("updateJson") != update_url:
            raise ValueError(f"wrong update channel: {path.name}")
        archs = ARCHS[flavor] if target == "universal" else (target,)
        binaries = {n for n in names if n.startswith("binaries/") and not n.endswith("/")}
        if binaries != {f"binaries/hybrid-mount-{arch}" for arch in archs}:
            raise ValueError(f"incorrect userspace architectures: {path.name}")
        if any(archive.getinfo(n).file_size == 0 for n in binaries):
            raise ValueError(f"empty binary: {path.name}")
        if "arm64" not in archs and any(n.startswith(("vfs/binaries/", "lkm/binaries/")) for n in names):
            raise ValueError(f"unexpected arm64 kernel modules: {path.name}")

    return {
        "flavor": flavor,
        "target": target,
        "path": str(path.resolve()),
        "name": path.name,
        "version": version,
        "version_code": prop["versionCode"],
        "revision": match[1],
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
    }


def inspect_packages(directory, target="universal"):
    expected = expected_packages(target)
    paths = sorted(Path(directory).glob("*.zip"))
    if not expected or len(paths) != len(expected):
        raise ValueError(f"expected {len(expected)} ZIPs for {target}, found {len(paths)}")
    packages = [inspect_package(path, allow_legacy=target == "universal") for path in paths]
    if {(p["flavor"], p["target"]) for p in packages} != expected:
        raise ValueError(f"missing, duplicate or unexpected packages for {target}")
    if len({(p["version"], p["version_code"], p["revision"]) for p in packages}) != 1:
        raise ValueError("package versions or source revisions differ")
    return packages


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument(
        "--target",
        choices=(*ARCHS["normal"], "x86-64", "universal", "split", "all"),
        default="universal",
    )
    parser.add_argument("--github-output", type=Path)
    args = parser.parse_args()
    packages = inspect_packages(args.directory, args.target)
    if args.github_output:
        with args.github_output.open("a", encoding="utf-8") as output:
            assets = [{"name": p["name"], "sha256": p["sha256"]} for p in packages]
            output.write(f"assets={json.dumps(assets)}\n")
            for package in packages:
                if package["target"] == "universal":
                    for key in ("path", "name", "sha256"):
                        output.write(f"{package['flavor']}_{key}={package[key]}\n")
    print(json.dumps(packages, indent=2))


if __name__ == "__main__":
    main()
