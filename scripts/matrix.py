#!/usr/bin/env python3
"""Run two independently loaded endpoints for each requested exchange."""
import argparse
import itertools
import os
from pathlib import Path
import socket
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--exhaustive", action="store_true")
parser.add_argument("endpoints", nargs="+", help="one or two triples: build-dir lib-dir version")
args = parser.parse_args()
if len(args.endpoints) not in (3, 6):
    parser.error("expected one or two triples")
targets = list(zip(*[iter(args.endpoints)] * 3))
versions = [v for _, _, v in targets]
if len(set(versions)) != len(versions) or any(
        not v.startswith(tuple(f"3.{minor}." for minor in range(0, 7))) for v in versions):
    parser.error("expected distinct OpenSSL 3.0 through 3.6 runtimes")

signatures = [f"AIMer-{bits}{mode}" for bits in (128, 192, 256) for mode in "fs"]
signatures += ["HAETAE-2", "HAETAE-3", "HAETAE-5"]
levels = {"NTRUplus-768": 0, "NTRUplus-864": 1, "NTRUplus-1152": 2,
          "SMAUG-T-1": 0, "SMAUG-T-3": 1, "SMAUG-T-5": 2, "SMAUG-T-T": 0}
routine = [(signatures[i], kem) for kem, level in levels.items()
           for i in (2 * level, 6 + level)]
messages = list(itertools.product(signatures, levels)) if args.exhaustive else routine


def launch(target, role, sig, kem, channel):
    out, lib, version = target
    fd = channel.fileno()
    command = [Path(out) / "process_kpqc", role, Path(out) / "providers", version,
               sig, kem, str(fd)]
    return subprocess.Popen(command, pass_fds=(fd,), stdout=subprocess.PIPE,
                            env=dict(os.environ, LD_LIBRARY_PATH=lib), text=True)


def exchange(source, dest, sig, kem):
    children = []
    try:
        a, b = socket.socketpair()
        with a, b:
            children.append(launch(source, "sender", sig, kem, a))
            children.append(launch(dest, "receiver", sig, kem, b))
        actual = []
        for child, role, target in zip(children, ("sender", "receiver"), (source, dest)):
            line = child.communicate(timeout=30)[0].strip()
            if child.returncode or line != f"{role}={target[2]}":
                raise SystemExit(f"[PROCESS][FAIL] {role} expected={target[2]} "
                                 f"actual={line.removeprefix(role + '=')} "
                                 f"sig={sig} kem={kem} status={child.returncode}")
            actual.append(line)
        return tuple(actual)
    finally:
        for child in children:
            if child.poll() is None:
                child.kill()
            child.wait()


print("TEST CATEGORY: TC-018 TC-019 TC-020 TC-025 INDEPENDENT PROCESS EXCHANGE", flush=True)
seen = set()
for src, dst in itertools.product(targets, repeat=2):
    for sig, kem in [(s, "-") for s in signatures] + messages:
        actual = exchange(src, dst, sig, kem)
        row = (*actual, sig, kem)
        if row in seen:
            raise SystemExit("duplicate exchange")
        seen.add(row)
        print("[PROCESS][PASS]", *actual, f"sig={sig} kem={kem}", flush=True)
    required = set(itertools.product(signatures, levels)) if args.exhaustive else set(routine)
    covered = {(sig, kem) for a, b, sig, kem in seen
               if (a, b) == (f"sender={src[2]}", f"receiver={dst[2]}")}
    if covered != required | {(s, "-") for s in signatures} or not set(routine) <= covered:
        raise SystemExit("incomplete exchange matrix")

pairs = len(targets) ** 2
count = 63 if args.exhaustive else 14
if len(seen) != (9 + count) * pairs:
    raise SystemExit("missing rows")
label = "TC-032/033" if pairs == 4 else "PROCESS"
print(f"[{label}][RESULT] PASS pairs={pairs} signatures={9*pairs} signed_messages={count*pairs}")
