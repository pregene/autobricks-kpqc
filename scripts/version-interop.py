#!/usr/bin/env python3
"""TC-048, TC-049 and TC-053. Test two separately loaded provider versions."""
import argparse
import os
from pathlib import Path
import re
import secrets
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("openssl", type=Path)
parser.add_argument("baseline", type=Path)
parser.add_argument("candidate", type=Path)
args = parser.parse_args()
binary = args.openssl.resolve()
root = Path(__file__).resolve().parents[1]
profiles = [row.split()[0] for row in (root / "vendor/vectors.txt").read_text().splitlines()]
modules = [args.baseline.resolve(), args.candidate.resolve()]
versions = ["1.0.8", (root / "VERSION").read_text().strip()]
password = ["-passin", "file:password"]


def run(side, operation, *arguments):
    return subprocess.run(
        [binary, operation, "-provider-path", modules[side], "-provider", "default",
         "-provider", "autobricks-kpqc", *arguments],
        check=True, timeout=45, capture_output=True).stdout


signature_oids = {
    "HAETAE-2": "2.25.191440947212988059027686655460510626644",
    "HAETAE-3": "2.25.44882635411403860671563085635722534582",
    "HAETAE-5": "2.25.28109981372640903982869554533014861415",
}


def certificate_oids():
    # Inspect numeric values in a fresh process without project registrations.
    data = subprocess.check_output([binary, "asn1parse", "-in", "cert"], timeout=45)
    return re.findall(r"OBJECT +:(2[.]25[.]\d+)", data.decode())


def exercise(writer, profile, signing):
    reader = 1 - writer
    run(writer, "genpkey", "-algorithm", profile, "-aes-256-cbc",
        "-pass", "file:password", "-out", "key")
    pub = run(writer, "pkey", "-in", "key", *password, "-pubout")
    Path("pub").write_bytes(pub)
    results = {}

    def check(label, operation, rejection=None):
        try:
            results[label] = "PASS" if operation() and not rejection else "FAIL"
        except subprocess.CalledProcessError as exc:
            if exc.returncode < 0:
                raise
            expected = rejection and exc.returncode == rejection[0] and rejection[1] in (
                exc.stdout + exc.stderr).lower()
            results[label] = "REJECTED" if expected else f"FAIL({exc.returncode})"

    check("private", lambda: run(reader, "pkey", "-in", "key", *password, "-pubout") == pub)
    check("spki", lambda: run(reader, "pkey", "-pubin", "-in", "pub", "-pubout") == pub)
    if signing:
        run(writer, "pkeyutl", "-sign", "-rawin", "-inkey", "key", *password,
            "-in", "msg", "-out", "sig")
        run(writer, "req", "-new", "-x509", "-config", os.devnull, "-key", "key",
            *password, "-subj", "/CN=Interop", "-days", "1", "-out", "cert")
        for side in (writer, reader):
            incompatible = profile in signature_oids and side != writer
            check(f"signature{side}", lambda: run(
                side, "pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", "pub",
                "-in", "msg", "-sigfile", "sig") is not None,
                (1, b"signature verification failure") if incompatible else None)
            check(f"certificate{side}", lambda: b": OK" in run(
                side, "verify", "-check_ss_sig", "-no-CApath", "-no-CAstore",
                "-CAfile", "cert", "cert"),
                (2, b"verification failed") if incompatible else None)
        if profile in signature_oids:
            oids = certificate_oids()
            expected = signature_oids[profile] if writer else oids[1]
            check("identifiers", lambda: oids == [expected, oids[1], expected]
                  and oids[1] != signature_oids[profile])
            if writer == 0:
                run(reader, "req", "-new", "-x509", "-config", os.devnull, "-key", "key",
                    *password, "-subj", "/CN=Reissued", "-days", "1", "-out", "cert")
                new = signature_oids[profile]
                check("reissue", lambda: certificate_oids() == [new, oids[1], new]
                      and b": OK" in run(reader, "verify", "-check_ss_sig", "-no-CApath",
                                         "-no-CAstore", "-CAfile", "cert", "cert"))
    else:
        def agreement(side):
            run(side, "pkeyutl", "-encap", "-pubin", "-inkey", "pub",
                "-out", "ct", "-secret", "sent")
            run(writer, "pkeyutl", "-decap", "-inkey", "key", *password,
                "-in", "ct", "-secret", "received")
            sent = Path("sent").read_bytes()
            return len(sent) == 32 and secrets.compare_digest(sent, Path("received").read_bytes())

        for side in (writer, reader):
            check(f"kem{side}", lambda: agreement(side))
    case = "TC-048" if profile.startswith("HAETAE") else "TC-049" if profile.startswith("SMAUG") else "KEYS"
    print(f"[TC-053][{case}] writer={versions[writer]} profile={profile}",
          *(f"{k}={v}" for k, v in results.items()), flush=True)
    return all(v in ("PASS", "REJECTED") for v in results.values())


os.umask(0o077)
for i, version in enumerate(versions):
    listing = run(i, "list", "-providers").decode().splitlines()
    index = listing.index("  autobricks-kpqc")
    if listing[index + 2].strip() != f"version: {version}":
        raise SystemExit(f"Unexpected provider version in {modules[i]}")
failures = 0
for writer in (0, 1):
    for i, profile in enumerate(profiles):
        with tempfile.TemporaryDirectory() as work:
            os.chdir(work)
            Path("password").write_text(secrets.token_hex(32) + "\n")
            Path("msg").write_bytes(secrets.token_bytes(64))
            failures += not exercise(writer, profile, i < 9)
            os.chdir(root)
print(f"[TC-053] rows={2*len(profiles)} failures={failures}")
raise SystemExit(bool(failures))
