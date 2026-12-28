#!/usr/bin/env python3
"""TC-061. Run normal OpenSSL and native entry points in fresh processes."""
import hashlib
import os
from pathlib import Path
import re
import secrets
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MARKER = b"Autobricks.KpqC.POST.v1:"


def variants(image):
    data = image.read_bytes()
    start = data.index(MARKER) + len(MARKER)
    empty = data[:start] + bytes(32) + data[start + 32:]
    if hashlib.sha256(empty).digest() != data[start:start + 32]:
        raise RuntimeError("invalid control image")
    yield "normal", data
    yield "missing", empty
    yield "incorrect", data[:start] + bytes([data[start] ^ 1]) + data[start + 1:]
    yield "changed", data + b"TC-061"
    # Isolate the KAT failure from the file integrity failure. Only this
    # disposable test image has a wrong known answer and a matching digest.
    answers = (ROOT / "src/provider/post_answers.inc").read_text()
    first = bytes(int(x, 16) for x in re.findall(r"0x[0-9a-f]{2}", answers)[:32])
    if len(first) != 32 or empty.count(first) != 1:
        raise RuntimeError("could not identify the first POST answer")
    wrong = empty.replace(first, bytes([first[0] ^ 1]) + first[1:])
    yield "kat", wrong[:start] + hashlib.sha256(wrong).digest() + wrong[start + 32:]


def check(openssl, module, archive, work):
    version_line = subprocess.check_output([openssl, "version"], text=True).strip()
    print(f"[TC-061] {version_line} module_sha256={hashlib.sha256(module.read_bytes()).hexdigest()}")
    host = work / "native"
    subprocess.run(["rustc", "-Cpanic=abort", "--edition=2024", ROOT / "src/test/post.rs",
                    "--extern", f"autobricks_kpqc={archive}", "-L", os.environ["OPENSSL_LIBDIR"],
                    "-o", host], check=True)
    subprocess.run([sys.executable, ROOT / "package/seal-module.py", host], check=True)
    for case, data in variants(module):
        target = work / "autobricks-kpqc.so"
        target.write_bytes(data)
        result = subprocess.run(
            [openssl, "genpkey", "-provider-path", work, "-provider", "default",
             "-provider", "autobricks-kpqc", "-algorithm", "AIMer-128f",
             "-aes-256-cbc", "-pass", "stdin"],
            input=secrets.token_hex(32).encode() + b"\n", capture_output=True, timeout=30)
        if case == "normal":
            if result.returncode or b"BEGIN ENCRYPTED PRIVATE KEY" not in result.stdout:
                raise RuntimeError(result.stderr.decode())
        elif result.returncode <= 0 or result.stdout or b"init fail" not in result.stderr:
            raise RuntimeError(f"{case}: expected controlled initialization failure: {result.stderr!r}")
        print(f"[TC-061][PASS] OpenSSL {case}")
    state = work / "state"
    version = (ROOT / "VERSION").read_text().strip()
    subprocess.run(["cc", "-std=c11", "-D_POSIX_C_SOURCE=200809L", "-Wall", "-Wextra",
                    "-Werror", f"-DAUTOBRICKS_KPQC_VERSION={version}",
                    "-I", Path(os.environ["OPENSSL_DIR"]) / "include",
                    "-I", ROOT / "src/native", ROOT / "src/test/post_state.c", archive,
                    "-L", os.environ["OPENSSL_LIBDIR"], "-lcrypto", "-o", state], check=True)
    subprocess.run([sys.executable, ROOT / "package/seal-module.py", state], check=True)
    for kind, original in (("Rust", host), ("callback", state)):
        check_host(kind, original, work)


def check_host(kind, host, work):
    for case, data in variants(host):
        executable = work / "probe"
        executable.write_bytes(data)
        executable.chmod(0o700)
        subprocess.run([executable, "allow" if case == "normal" else "deny"],
                       check=True, timeout=30)
        print(f"[TC-061][PASS] {kind} {case}")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        check(*map(Path, sys.argv[1:]), Path(directory))
