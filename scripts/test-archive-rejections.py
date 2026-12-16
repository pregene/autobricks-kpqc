#!/usr/bin/env python3
"""TC-046. Mutate a verified candidate privately and require specific failures."""
import copy
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CASES = {
    "no-exec": "incorrect permissions",
    "writable-provider": "incorrect permissions",
    "owner": "unexpected ownership",
    "link": "symlink mismatch",
    "duplicate": "unexpected or duplicate",
    "extra": "unexpected or duplicate",
    "missing": "missing members",
    "hardlink": "unexpected entry type",
    "changed": "content mismatch",
    "marker": "test-only marker",
}


def mutate(case, archive, spec, target):
    with tarfile.open(archive, "r:gz") as source, tarfile.open(target, "w:gz") as output:
        for original in source:
            member = copy.copy(original)
            data = source.extractfile(original).read() if original.isfile() else None
            if member.name == spec["benchmark"]:
                if case == "no-exec":
                    member.mode = 0o644
                if case == "owner":
                    member.uid = 1000
            if member.name == spec["module"] and case == "writable-provider":
                member.mode = 0o666
            if member.issym() and case == "link":
                member.linkname = "wrong.so"
            if member.name.endswith("/DEPENDENCIES.md"):
                if case == "missing":
                    continue
                if case == "duplicate":
                    output.addfile(member, io.BytesIO(data))
                if case == "extra":
                    output.addfile(tarfile.TarInfo(member.name + ".bak"))
                if case == "hardlink":
                    member.type, member.linkname = tarfile.LNKTYPE, spec["module"]
                    member.size, data = 0, None
                if case == "changed":
                    data = b"!" + data[1:]
                if case == "marker":
                    # Exercise marker detection independently of the digest check.
                    data += b"kpqc-test-mtls"
                    member.size = len(data)
                    spec["members"][member.name]["sha256"] = hashlib.sha256(data).hexdigest()
            output.addfile(member, io.BytesIO(data) if data is not None else None)


def main(archive, manifest, module, benchmark):
    print("TEST CATEGORY: TC-046 ARCHIVE REJECTIONS", flush=True)
    with tempfile.TemporaryDirectory() as work:
        target = Path(work) / "mutated.tar.gz"
        reviewed = Path(work) / "manifest.json"
        for case, expected in CASES.items():
            spec = json.loads(Path(manifest).read_text())
            mutate(case, archive, spec, target)
            reviewed.write_text(json.dumps(spec))
            result = subprocess.run([sys.executable, ROOT / "scripts/verify-release-archive.py",
                                     target, reviewed, module, benchmark],
                                    text=True, capture_output=True, timeout=20)
            if result.returncode != 1 or not result.stderr.startswith("[TC-046][FAIL] " + expected):
                raise SystemExit(f"[TC-046][FAIL] case={case} {result.stderr}")
            print(f"[TC-046][PASS] rejected={case}")


if __name__ == "__main__":
    main(*sys.argv[1:])
