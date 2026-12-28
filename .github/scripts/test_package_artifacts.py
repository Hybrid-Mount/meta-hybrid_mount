# SPDX-License-Identifier: GPL-3.0-only
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location("package_artifacts", Path(__file__).with_name("package_artifacts.py"))
packages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packages)

ARCHS = ("arm64", "armv7", "x86_64", "riscv64")


class PackageArtifactsTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def package(self, target="universal", *, archs=None, version="6.2.6", revision=2000,
                update="update.json", webui=True):
        split = target and target != "universal"
        ending = f"-{target}" if target else ""
        path = self.root / f"Hybrid-Mount-{version}-{revision}{ending}.zip"
        if archs is None:
            archs = (target,) if split else ARCHS
        prop = (
            f"id=hybrid_mount\nname=Hybrid Mount\nversion={version}\nversionCode=602006999\n"
            f"updateJson=https://raw.githubusercontent.com/Hybrid-Mount/meta-hybrid_mount/dev/{update}\n"
        )
        if target:
            prop += f"packageTarget={target}\n"
        with zipfile.ZipFile(path, "w") as archive:
            archive.writestr("module.prop", prop)
            if webui:
                archive.writestr("webroot/index.html", "<div id='app'></div>")
            for arch in archs:
                archive.writestr(f"binaries/hybrid-mount-{arch}", b"binary")
        return path

    def test_ci_splits_and_release_select_only_universal_updates(self):
        for target in ARCHS:
            self.package(target)
        self.assertEqual(len(packages.inspect_packages(self.root, "split")), 4)
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root, "all")

        universal = self.package()
        output = self.root / "outputs"
        subprocess.run([sys.executable, packages.__file__, self.root, "--target", "all",
                        "--github-output", output], check=True, stdout=subprocess.PIPE)
        fields = dict(line.split("=", 1) for line in output.read_text().splitlines())
        self.assertEqual(fields["universal_name"], universal.name)
        self.assertEqual(fields["universal_path"], str(universal.resolve()))
        self.assertEqual(fields["universal_sha256"], hashlib.sha256(universal.read_bytes()).hexdigest())
        assets = json.loads(fields["assets"])
        self.assertEqual(len(assets), 5)
        self.assertEqual({a["name"] for a in assets}, {p.name for p in self.root.glob("*.zip")})
        self.assertTrue(all(len(a["sha256"]) == 64 for a in assets))

    def test_single_target_rejects_cross_arch_binaries(self):
        self.package("x86_64")
        self.assertEqual(len(packages.inspect_packages(self.root, "x86-64")), 1)
        self.package("x86_64", archs=["arm64", "x86_64"])
        with self.assertRaisesRegex(ValueError, "incorrect userspace architectures"):
            packages.inspect_packages(self.root, "x86_64")

    def test_splits_require_matching_versions_and_source_revisions(self):
        for target in ARCHS:
            self.package(target)
        for changes in ({"revision": 2001}, {"version": "6.2.7"}):
            mismatch = self.package(**changes)
            with self.assertRaisesRegex(ValueError, "versions or source revisions differ"):
                packages.inspect_packages(self.root, "all")
            mismatch.unlink()

    def test_riscv64_build_excludes_arm64_kernel_modules(self):
        path = self.package("riscv64")
        self.assertEqual(len(packages.inspect_packages(self.root, "riscv64")), 1)
        with zipfile.ZipFile(path, "a") as archive:
            archive.writestr("vfs/binaries/module.ko", b"arm64")
        with self.assertRaisesRegex(ValueError, "kernel modules"):
            packages.inspect_packages(self.root, "riscv64")

    def test_legacy_universal_package_preserves_name_and_digest(self):
        path = self.package(target=None)
        result, = packages.inspect_packages(self.root)
        self.assertEqual(result["name"], path.name)
        self.assertEqual(result["sha256"], hashlib.sha256(path.read_bytes()).hexdigest())

    def test_missing_extra_or_incomplete_packages_are_rejected(self):
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root)
        self.package(archs=ARCHS[:-1])
        with self.assertRaisesRegex(ValueError, "incorrect userspace architectures"):
            packages.inspect_packages(self.root)
        self.package(webui=False)
        with self.assertRaisesRegex(ValueError, "missing WebUI"):
            packages.inspect_packages(self.root)
        self.package(update="other.json")
        with self.assertRaisesRegex(ValueError, "wrong update channel"):
            packages.inspect_packages(self.root)
        self.package()
        (self.root / "stale.zip").write_bytes(b"stale")
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root)

    def test_catalog_and_precheck_select_only_universal_packages(self):
        root = Path(__file__).resolve().parents[2]
        manifest = (root / "module.yaml").read_text(encoding="utf-8")
        workflow = (root / ".github/workflows/release.yml").read_text(encoding="utf-8")
        catalog = next(line.split(":", 1)[1].strip() for line in manifest.splitlines() if "assetPattern:" in line)
        precheck, = [line.split(":", 1)[1].strip().strip('"') for line in workflow.splitlines() if "asset-pattern:" in line]
        def matches(pattern, name):
            # The pinned upstream matcher supports '*' and '?' only.
            regex = "".join(".*" if c == "*" else "." if c == "?" else re.escape(c) for c in pattern)
            return re.fullmatch(regex, name) is not None

        universal = self.package().name
        splits = [self.package(target).name for target in ARCHS]
        self.assertEqual([name for name in [*splits, universal] if matches(catalog, name)], [universal])
        self.assertIn("zip: ${{ steps.paths.outputs.universal_path }}", workflow)
        for name in (self.package(target=None).name, universal, "hybrid_mount-602006999-6.2.6.zip"):
            self.assertTrue(matches(precheck, name))
        for pattern in (catalog, precheck):
            self.assertFalse(matches(pattern, "Hybrid-Mount_Wear-6.2.6-2000.zip"))


if __name__ == "__main__":
    unittest.main()
