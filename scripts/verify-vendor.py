#!/usr/bin/env python3
"""TC-014 archive reconstruction and TC-015 response inventory."""
import hashlib
import json
import os
import subprocess
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
manifest = json.loads(Path("vendor/manifest.json").read_text())
components = manifest["components"]
archives = os.getenv("KPQC_ARCHIVES")


def require(ok, description):
    if not ok:
        raise SystemExit(f"[VENDOR][FAIL] {description}")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inventory():
    profiles = {p for m in components for p in m["enabled_profiles"]}
    paths = {p for m in components for p in Path(m["vector_path"]).rglob("*.rsp")}
    require(len(components) == 4 and len(paths) == len(profiles) == 16, "profile set")
    for line in Path(manifest["vector_inventory"]).read_text().splitlines():
        name, count, sha, filename = line.split()
        path = Path(filename)
        require(name in profiles and path in paths and count == "100", name)
        require(digest(path) == sha, name + " digest")
        with path.open() as response:
            indices = [int(s[8:]) for s in response if s.startswith("count = ")]
        require(indices == list(range(int(count))), name + " indices")
        profiles.remove(name)
        paths.remove(path)
    require(not profiles and not paths, "missing vectors")
    print("[TC-015][INVENTORY] PASS profiles=16 cases=1600", flush=True)


def verify(m, tmp):
    root = Path(m["source_path"])
    archive = Path(archives) / m["archive"]
    require(digest(archive) == m["archive_sha256"], archive.name)
    extracted = tmp / root
    extracted.mkdir(parents=True)
    with zipfile.ZipFile(archive) as source:
        prefix = ""
        if "distribution_version" in m:
            prefix = f'{m["name"]}-{m["distribution_version"]}/'
        for entry in source.infolist():
            if entry.is_dir():
                continue
            name = Path(entry.filename.removeprefix(prefix))
            require(not name.is_absolute() and ".." not in name.parts, entry.filename)
            target = extracted / name
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open("xb") as output:
                output.write(source.read(entry))
    for patch in m["local_patches"]:
        subprocess.run(["patch", "--quiet", "--batch", "--forward", "--fuzz=0",
                        "--no-backup-if-mismatch", "-p1", "-i", ROOT / patch],
                       cwd=tmp, check=True)
    expected = {p.relative_to(extracted) for p in extracted.rglob("*") if p.is_file()}
    actual = {p.relative_to(root) for p in root.rglob("*") if p.is_file()}
    require(actual == expected, str(root) + " file set")
    for name in actual:
        require(digest(root / name) == digest(extracted / name), str(root / name))
    notices = ["LICENSE"]
    if m["name"] == "AIMer":
        notices.append("Open Source Notice.txt")
    for src, dest in zip(notices, m["license_files"], strict=True):
        require((extracted / src).read_bytes().replace(b"\r\n", b"\n") ==
                Path(dest).read_bytes(), dest)
    print(f'[TC-014][PASS] {m["name"]} revision={m["upstream_head"]} files={len(actual)}')


print("TEST CATEGORY: VENDOR PROVENANCE AND RESPONSE INVENTORY", flush=True)
inventory()
blocked = False
with tempfile.TemporaryDirectory() as work:
    for component in components:
        if not archives or not (Path(archives) / component["archive"]).is_file():
            print("[TC-014][BLOCKED] missing archive", component["archive"])
            blocked = True
        else:
            verify(component, Path(work))
if blocked and archives:
    raise SystemExit(1)
