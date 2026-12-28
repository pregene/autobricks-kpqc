#!/usr/bin/env python3
"""Seal a freshly linked KpqC image, before publication or installation."""
import hashlib
from pathlib import Path
import sys
import subprocess

MARKER = b"Autobricks.KpqC.POST.v1:"
EMPTY = bytes(32)


def seal(path):
    data = path.read_bytes()
    if data.count(MARKER + EMPTY) != 1:
        raise SystemExit(f"{path}: expected one empty integrity slot")
    offset = data.index(MARKER + EMPTY) + len(MARKER)
    with path.open("r+b") as output:
        output.seek(offset)
        output.write(hashlib.sha256(data).digest())


def compile_workspace(args):
    # Cargo also uses this wrapper for compiler probes and build.rs.
    status = subprocess.call(args, close_fds=False)
    if status:
        raise SystemExit(status)
    if "--crate-name" not in args or args[args.index("--crate-name") + 1] != "autobricks_kpqc":
        return
    if not any(a.startswith("--emit=") and "link" in a.split("=")[1].split(",") for a in args):
        return
    directory = Path(args[args.index("--out-dir") + 1])
    names = subprocess.check_output([*args, "--print=file-names"], text=True, close_fds=False)
    for name in names.splitlines():
        if name.endswith((".so", ".dll")) or "--test" in args:
            seal(directory / name)


if __name__ == "__main__":
    if len(sys.argv) == 2:
        seal(Path(sys.argv[1]))
    else:
        compile_workspace(sys.argv[1:])
