# SPDX-License-Identifier: GPL-3.0-only
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location("package_artifacts", Path(__file__).with_name("package_artifacts.py"))
packages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packages)


class PackageArtifactsTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def package(self, flavor, archs=None, version="6.2.6", code="602006999", target=None):
        suffix = "_Wear" if flavor == "wear" else ""
        if target and target != "universal":
            suffix = suffix or "_Normal"
            archs = archs or [target]
        ending = f"-{target}" if target else ""
        path = self.root / f"Hybrid-Mount{suffix}-{version}-2000{ending}.zip"
        archs = archs or (["arm64", "armv7", "x86_64"] if flavor == "wear" else ["arm64", "armv7", "x86_64", "riscv64"])
        update = "update-wear.json" if flavor == "wear" else "update.json"
        prop = (f"id=hybrid_mount\nversion={version}\nversionCode={code}\npackageFlavor={flavor}\n"
                f"updateJson=https://raw.githubusercontent.com/Hybrid-Mount/meta-hybrid_mount/dev/{update}\n")
        if target:
            prop += f"packageTarget={target}\n"
        with zipfile.ZipFile(path, "w") as archive:
            archive.writestr("module.prop", prop)
            for arch in archs:
                archive.writestr(f"binaries/hybrid-mount-{arch}", b"binary")
        return path

    def test_ci_splits_and_release_select_only_universal_updates(self):
        for flavor in ("normal", "wear"):
            for target in ("arm64", "armv7", "x86_64"):
                self.package(flavor, target=target)
        self.package("normal", target="riscv64")
        self.assertEqual(len(packages.inspect_packages(self.root, "split")), 7)
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root, "all")

        normal = self.package("normal", target="universal")
        wear = self.package("wear", target="universal")
        output = self.root / "outputs"
        subprocess.run([sys.executable, packages.__file__, self.root, "--target", "all",
                        "--github-output", output], check=True, stdout=subprocess.PIPE)
        fields = dict(line.split("=", 1) for line in output.read_text().splitlines())
        self.assertEqual(fields["normal_name"], normal.name)
        self.assertEqual(fields["wear_name"], wear.name)
        assets = json.loads(fields["assets"])
        self.assertEqual({a["name"] for a in assets}, {p.name for p in self.root.glob("*.zip")})
        self.assertTrue(all(len(a["sha256"]) == 64 for a in assets))

    def test_single_target_rejects_cross_arch_binaries_and_different_revisions(self):
        normal = self.package("normal", target="x86_64")
        self.package("wear", target="x86_64")
        self.assertEqual(len(packages.inspect_packages(self.root, "x86-64")), 2)
        self.package("wear", ["arm64", "x86_64"], target="x86_64")
        with self.assertRaisesRegex(ValueError, "incorrect userspace architectures"):
            packages.inspect_packages(self.root, "x86_64")
        self.package("wear", target="x86_64")
        normal.rename(normal.with_name(normal.name.replace("2000", "2001")))
        with self.assertRaisesRegex(ValueError, "revisions differ"):
            packages.inspect_packages(self.root, "x86_64")

    def test_riscv64_build_excludes_wear_and_arm64_kernel_modules(self):
        normal = self.package("normal", target="riscv64")
        self.assertEqual(len(packages.inspect_packages(self.root, "riscv64")), 1)
        wear = self.package("wear", target="riscv64")
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root, "riscv64")
        wear.unlink()
        with zipfile.ZipFile(normal, "a") as archive:
            archive.writestr("vfs/binaries/module.ko", b"arm64")
        with self.assertRaisesRegex(ValueError, "kernel modules"):
            packages.inspect_packages(self.root, "riscv64")

    def test_pair_preserves_names_and_digests(self):
        self.package("normal")
        self.package("wear")
        result = packages.inspect_packages(self.root)
        self.assertEqual([p["flavor"] for p in result], ["normal", "wear"])
        self.assertTrue(all(len(p["sha256"]) == 64 for p in result))

    def test_missing_extra_wrong_arch_and_mismatched_version_are_rejected(self):
        self.package("normal")
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root)
        wear = self.package("wear", ["arm64", "armv7", "x86_64", "riscv64"])
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root)
        wear.unlink()
        wear = self.package("wear", version="6.2.7")
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root)
        wear.unlink()
        self.package("wear")
        (self.root / "stale.zip").write_bytes(b"stale")
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root)

    def test_wear_without_x86_64_is_rejected(self):
        self.package("normal")
        self.package("wear", ["arm64", "armv7"])
        with self.assertRaisesRegex(ValueError, "incorrect userspace architectures"):
            packages.inspect_packages(self.root)

    def test_crossed_update_channel_is_rejected(self):
        self.package("normal")
        path = self.package("wear")
        with zipfile.ZipFile(path) as archive:
            contents = {n: archive.read(n) for n in archive.namelist()}
        contents["module.prop"] = contents["module.prop"].replace(b"update-wear.json", b"update.json")
        with zipfile.ZipFile(path, "w") as archive:
            for name, content in contents.items():
                archive.writestr(name, content)
        with self.assertRaises(ValueError):
            packages.inspect_packages(self.root)

    def test_catalog_star_pattern_selects_only_normal(self):
        # Pinned upstream matcher supports '*' and '?' only, no character classes.
        import re
        manifest = Path(__file__).resolve().parents[2] / "module.yaml"
        pattern = next(line.split(":", 1)[1].strip() for line in manifest.read_text(encoding="utf-8").splitlines() if "assetPattern:" in line)
        regex = "^" + "".join(".*" if c == "*" else "." if c == "?" else re.escape(c) for c in pattern) + "$"
        normal = self.package("normal")
        wear = self.package("wear")
        self.assertIsNotNone(re.fullmatch(regex, normal.name))
        self.assertIsNone(re.fullmatch(regex, wear.name))
        self.assertIsNotNone(re.fullmatch(regex, self.package("normal", target="universal").name))
        self.assertIsNone(re.fullmatch(regex, self.package("wear", target="universal").name))
        for flavor in ("normal", "wear"):
            self.assertIsNone(re.fullmatch(regex, self.package(flavor, target="arm64").name))

    def test_prechecks_preserve_previous_release_selection(self):
        import re
        workflow = Path(__file__).resolve().parents[1] / "workflows/release.yml"
        patterns = [line.split(":", 1)[1].strip().strip('"') for line in workflow.read_text(encoding="utf-8").splitlines() if "asset-pattern:" in line]
        self.assertEqual(len(patterns), 2)
        for pattern in patterns:
            regex = "^" + "".join(".*" if c == "*" else "." if c == "?" else re.escape(c) for c in pattern) + "$"
            self.assertIsNotNone(re.fullmatch(regex, "hybrid_mount-602006999-6.2.6.zip"))
            self.assertIsNotNone(re.fullmatch(regex, "Hybrid-Mount-6.2.6-2000.zip"))
            self.assertIsNone(re.fullmatch(regex, "Hybrid-Mount_Wear-6.2.6-2000.zip"))
            self.assertIsNotNone(re.fullmatch(regex, "Hybrid-Mount-6.2.6-2000-universal.zip"))
            self.assertIsNone(re.fullmatch(regex, "Hybrid-Mount_Normal-6.2.6-2000-arm64.zip"))
            self.assertIsNone(re.fullmatch(regex, "Hybrid-Mount_Wear-6.2.6-2000-arm64.zip"))


if __name__ == "__main__":
    unittest.main()
