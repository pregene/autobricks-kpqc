#!/usr/bin/env python3
"""Assemble unsigned integration archives from reviewed production binaries."""
import argparse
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
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PRIMARY = "ubuntu-22.04-amd64"
MANIFEST = ROOT / "package/manifest.json"


def check_metadata():
    version = (ROOT / "VERSION").read_text().strip()
    if not re.fullmatch(r"\d+\.\d+\.[1-9]\d*", version):
        raise SystemExit("Invalid VERSION")
    library = f"libautobricks_kpqc_{version}.so"
    root = f"autobricks-kpqc-{version}-ubuntu-22.04-amd64"
    spec = json.loads(MANIFEST.read_text())
    if (spec["module"] != f"{root}/usr/lib/autobricks/{library}" or
            spec["benchmark"] != f"{root}/bm-kpqc" or
            any(not (key == root or key.startswith(root + "/")) for key in spec["members"])):
        raise SystemExit(f"package/manifest.json does not match VERSION {version}")
    metadata = json.loads(subprocess.check_output(
        ["cargo", "metadata", "--format-version=1", "--offline", "--locked", "--no-deps"],
        cwd=ROOT))
    if [p["version"] for p in metadata["packages"] if p["name"] == "autobricks-kpqc"] != [version]:
        raise SystemExit("Cargo.toml does not match VERSION")
    if f'name = "autobricks-kpqc"\nversion = "{version}"' not in (ROOT / "Cargo.lock").read_text():
        raise SystemExit("Cargo.lock does not match VERSION")
    if not (ROOT / "package/README.md").read_text().startswith(f"# Autobricks KpqC {version} "):
        raise SystemExit("package/README.md does not match VERSION")
    dependencies = (ROOT / "DEPENDENCIES.md").read_text()
    digest = spec["members"][spec["module"]]["sha256"]
    row = f"| kpqc | {version} | {library} | Ubuntu 22.04 amd64 | {digest} |"
    if [s for s in dependencies.splitlines() if s.startswith("| kpqc |")] != [row]:
        raise SystemExit("Inconsistent KpqC dependency")
    if spec["members"][spec["benchmark"]]["sha256"] not in dependencies:
        raise SystemExit("Inconsistent benchmark dependency")
    for key, name in (("module", spec["module"]), ("benchmark", spec["benchmark"])):
        if spec["platforms"][PRIMARY][key] != spec["members"][name]["sha256"]:
            raise SystemExit(f"Conflicting {key} digest")
    return version, library, spec


def linux_archive(archive, root, library, inputs):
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


def windows_archive(archive, root, inputs):
    with zipfile.ZipFile(archive, "w") as z:
        for name, data in sorted(inputs.items()):
            entry = zipfile.ZipInfo(f"{root}/{name}")
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            z.writestr(entry, data, compress_type=zipfile.ZIP_DEFLATED)


def checked_file(path, digest):
    if path.is_symlink() or not path.is_file():
        raise SystemExit(f"Missing regular input {path}")
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise SystemExit(f"Unapproved input {path}")
    return data


def main():
    version, library, spec = check_metadata()
    parser = argparse.ArgumentParser()
    parser.add_argument("--check-version", action="store_true")
    parser.add_argument("--platform", choices=spec["platforms"], default=PRIMARY)
    args = parser.parse_args()
    if args.check_version:
        print(f"[TC-058][PASS] package metadata {version}")
        return
    platform = args.platform
    windows = platform == "windows-x86_64"
    root = f"autobricks-kpqc-{version}-{platform}"
    source = ROOT.joinpath("bin", *platform.rsplit("-", 1))
    pins = spec["platforms"][platform]
    module = "autobricks-kpqc.dll" if windows else f"usr/lib/autobricks/{library}"
    bench = "bm-kpqc.exe" if windows else "bm-kpqc"
    if platform == PRIMARY:
        subprocess.run(["sha256sum", "--check", "SHA256SUMS"], cwd=ROOT / "bin", check=True)
    docs = {}
    for path, member in spec["members"].items():
        name = path.split("/", 1)[-1]
        if member["type"] == "file" and path not in (spec["module"], spec["benchmark"]):
            src = ROOT / "package/README.md" if name == "README.md" else ROOT / name
            docs[name] = checked_file(src, member["sha256"])
    inputs = {
        "LICENSE": docs.pop("LICENSE"),
        module: checked_file(source / Path(module).name, pins["module"]),
        bench: checked_file(source / bench, pins["benchmark"]),
    }
    if platform != PRIMARY:
        command = r".\bm-kpqc.exe" if windows else "./bm-kpqc"
        docs["README.md"] = (
            f"# Autobricks KpqC {version} for {platform}\n\n"
            "Unsigned integration package. Supply OpenSSL 3.5.10 for this platform. "
            "Keep the directory intact. The production module excludes experimental "
            "TLS signatures. Reissue HAETAE-signed chains when upgrading from 1.0.8.\n\n"
            f"Run `{command} --provider-path . --samples 3` from the extracted directory. "
            "Expect 16 functional profiles and `result=PASS`. See LICENSE and third-party-licenses/.\n"
        ).encode()
        docs["DEPENDENCIES.md"] = (
            f"# Autobricks KpqC {version} for {platform}\n\n"
            "OpenSSL 3.5.10 is supplied separately.\n\n"
            "| File | SHA-256 |\n| --- | --- |\n"
            f"| {module} | {pins['module']} |\n| {bench} | {pins['benchmark']} |\n"
        ).encode()
    inputs["README.md"] = docs.pop("README.md")
    inputs["DEPENDENCIES.md"] = docs.pop("DEPENDENCIES.md")
    inputs.update(docs)
    with tempfile.TemporaryDirectory() as work:
        archive = Path(work) / (root + (".zip" if windows else ".tar.gz"))
        if windows:
            windows_archive(archive, root, inputs)
        else:
            linux_archive(archive, root, library, inputs)
        if platform == PRIMARY:
            subprocess.run([sys.executable, ROOT / "scripts/verify-release-archive.py",
                            archive, MANIFEST, source / library, source / bench], check=True)
        checked_file(archive, pins["archive"])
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
