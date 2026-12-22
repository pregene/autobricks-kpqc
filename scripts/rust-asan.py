#!/usr/bin/env python3
"""TC-056. Called by sanitize.sh --rust with a dedicated Cargo target directory."""
import json
import os
from pathlib import Path
import subprocess

toolchain = "+" + os.environ.get("KPQC_RUST_TOOLCHAIN", "nightly")
compiler = subprocess.check_output(["rustc", toolchain, "-vV"], text=True)
host = next(line.split()[1] for line in compiler.splitlines() if line.startswith("host:"))
print("[TC-056][START]", compiler.splitlines()[0], host, flush=True)

# Explicit target keeps the compiler plugin and build script on the host.
# Use rustc's own ASan runtime, isolated from the GCC sanitizer builds.
env = dict(os.environ, RUSTFLAGS="-Zsanitizer=address --emit=llvm-ir",
           CARGO_INCREMENTAL="0", ASAN_OPTIONS="detect_leaks=1:halt_on_error=1")
env.pop("CARGO_ENCODED_RUSTFLAGS", None)
build = subprocess.check_output(
    ["cargo", toolchain, "test", "--lib", "--locked", "--no-default-features",
     "--target", host, "--no-run", "--message-format=json-render-diagnostics"],
    env=env, text=True)
artifacts = [json.loads(line) for line in build.splitlines()]
binary, = (Path(item["executable"]) for item in artifacts
           if item.get("executable") and item["target"]["name"] == "autobricks_kpqc")

# Check the Rust functions of this exact test build, independent of linked C symbols.
required = {"SignatureKeyPair", "KemKeyPair", "entropy_trampoline"}
found = set()
function = ""
with binary.with_suffix(".ll").open() as ir:
    for line in ir:
        if line.startswith("define "):
            function = line if "autobricks_kpqc" in line and "native" in line else ""
        elif line.startswith("}"):
            function = ""
        elif function and "call void @__asan_report_" in line:
            found.update(name for name in required if name in function)
if found != required:
    raise SystemExit(f"[TC-056][FAIL] missing Rust ASan checks in {sorted(required - found)}")
print("[TC-056][IR]", *sorted(found), flush=True)
result = subprocess.run([binary, "--test-threads=1", "--nocapture"], env=env,
                        stdout=subprocess.PIPE, text=True, timeout=340)
print(result.stdout, end="")
result.check_returncode()
for case in ("signature_profiles_sign_verify_and_reject_tampering",
             "kem_profiles_agree_and_reject_bad_lengths", "entropy_failure_is_propagated",
             "private_keys_are_erased_before_deallocation"):
    if f"::{case} ... " not in result.stdout or f"::{case} ... ignored" in result.stdout:
        raise SystemExit(f"[TC-056][FAIL] missing active test {case}")
print("[TC-056][PASS] Rust ASan and leak detection")
