#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
import argparse
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]


def extract(text, name):
    pattern = rf"^static[^;\n]*\b{re.escape(name)}\([^;]*?\)\s*\{{"
    match = re.search(pattern, text, re.MULTILINE)
    if match is None:
        raise RuntimeError(f"missing production function: {name}")
    depth = 1
    end = match.end()
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[match.start():end]


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", type=Path, default=ROOT / "module/vfs/src/hybridmount.c")
source = parser.parse_args().source.read_text(encoding="utf-8")
functions = [
    "hybridmount_is_uid_blocked",
    "hm_destroy_virtual_inode",
    "hm_cached_inode_matches",
    "hybridmount_resolve_rule_dentry",
    "hm_permission",
    "hm_sync_inode_size",
    "hm_open",
    "hm_release",
    "hm_llseek",
    "hm_lookup_backing_child",
    "hm_dir_lookup",
    "hybridmount_hijacked_evict_inode",
    "hm_capture_native_descendants",
    "hybridmount_generate_virtual_topology",
    "hm_free_rule",
]
with tempfile.TemporaryDirectory(prefix="hm-inode-test-") as temporary:
    directory = Path(temporary)
    (directory / "production.h").write_text(
        "\n\n".join(extract(source, name) for name in functions),
        encoding="utf-8",
    )
    executable = directory / ("inode-test.exe" if os.name == "nt" and "zig" not in os.environ.get("CC", "").lower() else "inode-test")
    compiler = shlex.split(os.environ.get("CC", "cc"))
    output = directory / "inode-test.obj" if os.name == "nt" and "zig" not in os.environ.get("CC", "").lower() else executable
    subprocess.run(
        compiler + ["-std=gnu11", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unused-parameter", "-I", str(directory),
                    str(ROOT / "tests/kernel/inode_lifecycle.c"),
                    *(["-c"] if os.name == "nt" and "zig" not in os.environ.get("CC", "").lower() else []), "-o", str(output)],
        check=True,
    )
    if os.name == "nt" and "zig" not in os.environ.get("CC", "").lower():
        subprocess.run([os.environ.get("HM_TEST_LINK", "link"), "/nologo",
                        f"/out:{executable}", str(output), "libcmt.lib", "oldnames.lib"], check=True)
    failures = []
    for mode in ["file-cache", "native-opaque-child", "blocked-held-native-dir", "blocked-held-synthetic-dir", "unblocked-opaque-dir", "permissions", "backing-lookup", "new", "existing", "race", "dying", "race-dying", "retired",
                 "rename-target", "whiteout", "opaque", "deleted", "allocation", "evict",
                 "retired-republish", "orphan", "retire-eviction", "topology",
                 "real-parent", "parent-uid", "hook-failure", "child-allocation", "uids", "info-rcu", "cached-old-flags", "cached-old-path", "cached-uid-directory"]:
        result = subprocess.run([str(executable), mode], timeout=30)
        if result.returncode:
            failures.append(mode)
    if failures:
        raise SystemExit("failed scenarios: " + ", ".join(failures))
