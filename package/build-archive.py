#!/usr/bin/env python3
"""Assemble the reviewed Ubuntu archive from validated owner binaries."""
import gzip
import hashlib
import io
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "bin/ubuntu-22.04/amd64"
MANIFEST = ROOT / "package/manifest.json"


def main():
    version = (ROOT / "VERSION").read_text().strip()
    if not re.fullmatch(r"\d+\.\d+\.[1-9]\d*", version):
        raise SystemExit("Invalid VERSION")
    library = f"libautobricks_kpqc_{version}.so"
    root = f"autobricks-kpqc-{version}-ubuntu-22.04-amd64"
    spec = json.loads(MANIFEST.read_text())
    dependencies = (ROOT / "DEPENDENCIES.md").read_text()
    digest = spec["members"][spec["module"]]["sha256"]
    row = f"| kpqc | {version} | {library} | Ubuntu 22.04 amd64 | {digest} |"
    if [s for s in dependencies.splitlines() if s.startswith("| kpqc |")] != [row]:
        raise SystemExit("Inconsistent KpqC dependency")
    if spec["members"][spec["benchmark"]]["sha256"] not in dependencies:
        raise SystemExit("Inconsistent benchmark dependency")
    subprocess.run(["sha256sum", "--check", "SHA256SUMS"], cwd=ROOT / "bin", check=True)
    files = {
        "LICENSE": ROOT / "LICENSE",
        f"usr/lib/autobricks/{library}": BIN / library,
        "bm-kpqc": BIN / "bm-kpqc",
        "README.md": ROOT / "package/README.md",
        "DEPENDENCIES.md": ROOT / "DEPENDENCIES.md",
    }
    for notice in ("AIMer-LICENSE.txt", "AIMer-NOTICE.txt", "HAETAE-LICENSE.txt",
                   "NTRUplus-LICENSE.txt", "SMAUG-T-LICENSE.txt",
                   "OpenSSL-3.5.10-LICENSE.txt", "README.md"):
        files[f"third-party-licenses/{notice}"] = ROOT / "third-party-licenses" / notice
    inputs = {}
    for name, source in files.items():
        if source.is_symlink() or not source.is_file():
            raise SystemExit(f"Missing regular input {source}")
        data = source.read_bytes()
        if hashlib.sha256(data).hexdigest() != spec["members"][f"{root}/{name}"]["sha256"]:
            raise SystemExit(f"Unapproved input {name}")
        inputs[name] = data
    with tempfile.TemporaryDirectory() as work:
        archive = Path(work) / (root + ".tar.gz")
        with gzip.GzipFile(str(archive), "wb", mtime=0) as zipped, \
                tarfile.open(fileobj=zipped, mode="w", format=tarfile.USTAR_FORMAT) as tar:
            for directory in ("", "/third-party-licenses", "/usr", "/usr/lib", "/usr/lib/autobricks"):
                header = tarfile.TarInfo(root + directory)
                header.type, header.mode = tarfile.DIRTYPE, 0o755
                tar.addfile(header)
            for name, data in inputs.items():
                header = tarfile.TarInfo(f"{root}/{name}")
                header.size = len(data)
                header.mode = 0o755 if name == "bm-kpqc" else 0o644
                tar.addfile(header, io.BytesIO(data))
            for name, target in (("autobricks-kpqc.so", f"usr/lib/autobricks/{library}"),
                                 ("usr/lib/libautobricks_kpqc.so", f"autobricks/{library}")):
                header = tarfile.TarInfo(f"{root}/{name}")
                header.type, header.mode, header.linkname = tarfile.SYMTYPE, 0o777, target
                tar.addfile(header)
        subprocess.run([sys.executable, ROOT / "scripts/verify-release-archive.py",
                        archive, MANIFEST, BIN / library, BIN / "bm-kpqc"], check=True)
        destination = ROOT / "build" / archive.name
        destination.parent.mkdir(exist_ok=True)
        if destination.exists():
            if destination.read_bytes() != archive.read_bytes():
                raise SystemExit(f"Refusing to replace different archive {destination}")
        else:
            shutil.copyfile(archive, destination)
        print(destination)


if __name__ == "__main__":
    main()
