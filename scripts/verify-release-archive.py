#!/usr/bin/env python3
"""TC-046: compare a tar.gz release against an independently reviewed manifest.

Manifest paths are exact relative tar members (including the archive root).
Regular files have type=file and sha256; symlinks have type=symlink and target;
directories have type=dir. No archive member is extracted by this verifier.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import tarfile

MARKERS = (b"kpqc-test-mtls", b"TLS-SIGALG", b"tls-sigalg-code-point",
           b"Autobricks KpqC [TEST ONLY]")
HEX = re.compile(r"[0-9a-f]{64}\Z")


def fail(reason):
    raise SystemExit(f"[TC-046][FAIL] {reason}")


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def safe_name(name):
    p = PurePosixPath(name)
    return bool(name and not p.is_absolute() and "\\" not in name and
                ".." not in p.parts and str(p) == name and name != ".")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("manifest", type=Path)
    p.add_argument("production_module", type=Path)
    p.add_argument("production_benchmark", type=Path)
    args = p.parse_args()
    spec = json.loads(args.manifest.read_text())
    members = spec["members"]
    module, benchmark = spec["module"], spec["benchmark"]
    if not isinstance(members, dict) or not all(safe_name(n) for n in members):
        fail("invalid manifest paths")
    version = (Path(__file__).resolve().parents[1] / "VERSION").read_text().strip()
    root = f"autobricks-kpqc-{version}-ubuntu-22.04-amd64"
    library = f"libautobricks_kpqc_{version}.so"
    if (module != f"{root}/usr/lib/autobricks/{library}" or
            benchmark != f"{root}/bm-kpqc" or module not in members or benchmark not in members):
        fail("missing or incorrect versioned provider or benchmark")
    links = {
        f"{root}/autobricks-kpqc.so": f"usr/lib/autobricks/{library}",
        f"{root}/usr/lib/libautobricks_kpqc.so": f"autobricks/{library}",
    }
    for name, target in links.items():
        if members.get(name) != {"type": "symlink", "target": target}:
            fail(f"incorrect or missing loader link {name}")
    for name in ("LICENSE", "README.md", "DEPENDENCIES.md", "third-party-licenses/README.md"):
        if members.get(f"{root}/{name}", {}).get("type") != "file":
            fail(f"missing package document {name}")
    for name, entry in members.items():
        kind = entry["type"]
        if kind not in ("dir", "file", "symlink"):
            fail(f"unsupported manifest member {name}")
        for parent in PurePosixPath(name).parents:
            if str(parent) != "." and members.get(str(parent), {}).get("type") != "dir":
                fail(f"missing or non-directory ancestor {parent}")
        if kind == "file" and not HEX.fullmatch(entry.get("sha256", "")):
            fail(f"invalid SHA-256 for {name}")
        if kind == "symlink" and name not in links:
            fail(f"unexpected symlink {name}")
        if PurePosixPath(name).parts[0] != root:
            fail(f"unexpected root {name}")
    if members[module]["type"] != "file" or members[benchmark]["type"] != "file":
        fail("canonical outputs must be regular files")
    for name, source in ((module, args.production_module), (benchmark, args.production_benchmark)):
        if digest(source) != members[name]["sha256"]:
            fail(f"manifest does not match validated production artifact {name}")
    seen = set()
    with tarfile.open(args.archive, "r:gz") as arc:
        for member in arc:
            name = member.name
            if name not in members or name in seen:
                fail(f"unexpected or duplicate member {name}")
            seen.add(name)
            expected = members[name]
            mode = {"dir": 0o755, "symlink": 0o777, "file": 0o644}[expected["type"]]
            if member.mode != (0o755 if name == benchmark else mode):
                fail(f"incorrect permissions on {name}")
            if member.uid != 0 or member.gid != 0:
                fail(f"unexpected ownership on {name}")
            if member.isdir() and expected["type"] == "dir":
                continue
            if member.issym() and expected["type"] == "symlink":
                if member.linkname != expected["target"]:
                    fail(f"symlink mismatch {name}")
                continue
            if member.type != tarfile.REGTYPE or expected["type"] != "file":
                fail(f"unexpected entry type {name}")
            if member.size > 16 * 1024 * 1024:
                fail(f"oversized release member {name}")
            with arc.extractfile(member) as handle:
                data = handle.read()
            if hashlib.sha256(data).hexdigest() != expected["sha256"]:
                fail(f"content mismatch {name}")
            if any(marker in data for marker in MARKERS):
                fail(f"test-only marker in release member {name}")
            if name in (module, benchmark):
                # Linux x86-64, ELF64 little-endian, shared object or PIE.
                if data[:7] != b"\x7fELF\x02\x01\x01" or data[16:20] != b"\x03\x00\x3e\x00":
                    fail(f"incorrect ELF target {name}")
            if (data.startswith(b"\x7fELF")) != (name in (module, benchmark)):
                fail(f"unexpected ELF inventory {name}")
    if seen != set(members):
        fail(f"missing members {sorted(set(members) - seen)}")
    print(f"[TC-046][PASS] members={len(seen)} archive_sha256={digest(args.archive)}")


if __name__ == "__main__":
    main()
