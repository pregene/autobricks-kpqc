#!/usr/bin/env python3
"""TC-050. Check the accepted inventory first, then change only private copies."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
if not os.getenv("KPQC_ARCHIVES"):
    raise SystemExit("[TC-050][BLOCKED] KPQC_ARCHIVES required")
env = dict(os.environ, KPQC_ARCHIVES=str(Path(os.environ["KPQC_ARCHIVES"]).resolve()))
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work / "scripts").mkdir()
    verifier = work / "scripts/verify-vendor.py"
    shutil.copyfile(root / "scripts" / verifier.name, verifier)
    for directory in ("vendor", "third-party-licenses"):
        shutil.copytree(root / directory, work / directory)

    def verify(reason=None):
        result = subprocess.run([sys.executable, verifier], env=env, capture_output=True,
                                text=True, timeout=60)
        if reason is None:
            result.check_returncode()
        elif result.returncode != 1 or reason not in result.stderr:
            raise SystemExit(f"[TC-050][FAIL] expected rejection for {reason}")

    verify()
    path = work / "vendor/manifest.json"
    baseline = path.read_bytes()
    manifest = json.loads(baseline)
    for entry in manifest["components"]:
        original = entry["archive_sha256"]
        entry["archive_sha256"] = "0" * 64
        path.write_text(json.dumps(manifest))
        verify("[VENDOR][FAIL] " + entry["archive"])
        entry["archive_sha256"] = original
    path.write_bytes(baseline)
    patch = work / manifest["components"][2]["local_patches"][0]
    patch.write_bytes(b"")
    verify("[VENDOR][FAIL] vendor/ntruplus/")
    print("[TC-050][PASS] archives=4 omitted_patch=REJECTED")
