#!/usr/bin/env python3
"""Create or verify a detached signature over an exact KpqC delivery inventory."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("operation", choices=("sign", "verify"))
parser.add_argument("archive", type=Path)
parser.add_argument("signature", type=Path)
parser.add_argument("key", help="External signing key URI or independently trusted public key")
parser.add_argument("--openssl", required=True, type=Path)
args = parser.parse_args()
version = (root / "VERSION").read_text().strip()
name = f"autobricks-kpqc-{version}-ubuntu-22.04-amd64.tar.gz"
if args.archive.name != name or args.archive.is_symlink():
    parser.error("Unexpected release archive")
inventory = []
for label, path in [(name, args.archive), ("package/manifest.json", root / "package/manifest.json"),
                    ("vendor/manifest.json", root / "vendor/manifest.json"),
                    ("vendor/vectors.txt", root / "vendor/vectors.txt"),
                    ("Cargo.lock", root / "Cargo.lock")]:
    inventory.append(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {label}\n")
payload = "".join(inventory).encode("ascii")
command = [args.openssl, "dgst", "-sha256"]
if args.operation == "sign":
    owner = root / "bin/ubuntu-22.04/amd64"
    subprocess.run([sys.executable, root / "scripts/verify-release-archive.py", args.archive,
                    root / "package/manifest.json", owner / f"libautobricks_kpqc_{version}.so",
                    owner / "bm-kpqc"], stdout=sys.stderr, check=True)
    result = subprocess.run([*command, "-sign", args.key], input=payload,
                            stdout=subprocess.PIPE, check=True)
    with args.signature.open("xb") as output:
        output.write(result.stdout)
else:
    subprocess.run([*command, "-verify", args.key, "-signature", args.signature],
                   input=payload, check=True)
print(payload.decode("ascii"), end="")
