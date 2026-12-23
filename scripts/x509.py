#!/usr/bin/env python3
"""Exercise key restoration and native OpenSSL X.509 verification in fresh processes."""
import argparse
import os
from pathlib import Path
import secrets
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("openssl", type=Path)
parser.add_argument("modules", type=Path)
parser.add_argument("--reader", nargs=3, type=Path, metavar=("OPENSSL", "MODULES", "LIBDIR"))
options = parser.parse_args()
WRITER = (options.openssl.resolve(), options.modules.resolve(), os.environ)
READER = WRITER
if options.reader:
    binary, modules, libdir = (p.resolve() for p in options.reader)
    READER = (binary, modules, dict(os.environ, LD_LIBRARY_PATH=str(libdir)))
PROFILES = [line.split()[0] for line in (ROOT / "vendor/vectors.txt").read_text().splitlines()]
SIGNERS = PROFILES[:9]
PASSWORD = ["-passin", "file:passphrase"]
timings = {}


def check(ok, detail):
    if not ok:
        raise SystemExit(f"[X509][FAIL] {detail}")


def run(operation, *args, reject=False, expected_error=None):
    reading = operation in ("verify", "pkeyutl") or (operation == "x509" and "-new" not in args)
    binary, modules, env = READER if reading else WRITER
    cmd = [binary, operation, "-provider-path", modules, "-provider", "default",
           "-provider", "autobricks-kpqc", *args]
    start = time.monotonic_ns()
    result = subprocess.run(cmd, env=env, capture_output=True, timeout=45)
    elapsed = time.monotonic_ns() - start
    if reject:
        if operation == "verify":
            check(result.returncode == 2 and b"verification failed" in result.stderr,
                  "expected a certificate validation failure")
            if expected_error is not None:
                check(f"error {expected_error} at".encode() in result.stderr,
                      f"expected X.509 error {expected_error}")
        else:
            check(result.returncode == 1, f"{operation} expected rejection, status={result.returncode}")
    elif result.returncode:
        # All input paths are test-local. Never print key material or passphrases.
        raise SystemExit(f"[X509][FAIL] {operation} status={result.returncode} "
                         f"reason={result.stderr.decode(errors='replace')[:350]}")
    if not reject and operation == "req" and "-verify" in args:
        # Older CLI versions can exit successfully after failed verification.
        check(b"verify OK" in result.stderr + result.stdout, "CSR signature")
    if not reject:
        label = operation
        if operation == "pkeyutl":
            label = args[0].removeprefix("-")
        elif operation == "x509":
            label = "issue" if "-new" in args else "extract" if "-pubkey" in args else "convert"
        elif operation == "verify":
            label = "verify_chain" if "-untrusted" in args else "verify_ca"
        timings.setdefault(label, []).append(elapsed)
    return result.stdout


def generate(label, profile):
    run("genpkey", "-algorithm", profile, "-aes-256-cbc", "-pass", "file:passphrase",
        "-out", label + ".key")
    pem = Path(label + ".key").read_bytes()
    check(pem.startswith(b"-----BEGIN ENCRYPTED PRIVATE KEY-----"), "private format")
    check(Path(label + ".key").stat().st_mode & 0o077 == 0, "private permissions")
    run("pkey", "-in", label + ".key", *PASSWORD, "-pubout", "-out", label + ".pub")


def extension(filename, ca, usage):
    Path(filename).write_text(f"basicConstraints=critical,CA:{ca}\n"
                              f"keyUsage=critical,{usage}\nsubjectKeyIdentifier=hash\n"
                              "authorityKeyIdentifier=keyid:always\n")


def issue(label, issuer, extensions, serial):
    run("x509", "-new", "-force_pubkey", label + ".pub", "-subj", "/CN=" + label,
        "-CA", issuer + ".pem", "-CAkey", issuer + ".key", *PASSWORD,
        "-set_serial", str(serial), "-days", "2", "-extfile", extensions,
        "-out", label + ".pem")


def verify(leaf, root, intermediate, *, reject=False, offset=3600, expected_error=None):
    # Use an interior point in the two-day validity interval, even if
    # the host clock steps backwards during a run.
    when = str(int(time.time()) + offset)
    chain = ["-untrusted", intermediate + ".pem"] if intermediate else []
    result = run("verify", "-x509_strict", "-check_ss_sig", "-no-CApath", "-no-CAstore",
                 "-CAfile", root + ".pem", *chain, "-attime", when, leaf + ".pem",
                 reject=reject, expected_error=expected_error)
    if not reject:
        check(b": OK" in result, "certificate verification")


def exercise(label, signing):
    # Require use of the certificate's public key by a different process.
    run("x509", "-in", label + ".pem", "-pubkey", "-noout", "-out", "from-cert.pub")
    check(Path("from-cert.pub").read_bytes() == Path(label + ".pub").read_bytes(), "SPKI")
    if signing:
        run("pkeyutl", "-sign", "-rawin", "-inkey", label + ".key", *PASSWORD,
            "-in", "message", "-out", "signature")
        run("pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", "from-cert.pub",
            "-in", "message", "-sigfile", "signature")
        run("pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", "from-cert.pub",
            "-in", "altered", "-sigfile", "signature", reject=True)
    elif use_evp_kem:
        _, modules, env = READER
        subprocess.run([modules.parent / "certified_kem", modules, label + ".key"],
                       env=env, check=True, timeout=45, stdin=subprocess.DEVNULL)
    else:
        run("pkeyutl", "-encap", "-pubin", "-inkey", "from-cert.pub", "-out", "ct",
            "-secret", "sent")
        run("pkeyutl", "-decap", "-inkey", label + ".key", *PASSWORD, "-in", "ct",
            "-secret", "received")
        sent = Path("sent").read_bytes()
        check(len(sent) == 32 and secrets.compare_digest(sent, Path("received").read_bytes()),
              "KEM agreement")


def suite():
    check(len(set(PROFILES)) == len(PROFILES) == 16, "profile inventory")
    Path("passphrase").write_text(secrets.token_hex(32) + "\n")
    Path("message").write_bytes(b"Autobricks\x00certificate test")
    Path("altered").write_bytes(b"Autobricks\x01certificate test")
    extension("intermediate.ext", "TRUE,pathlen:0", "keyCertSign,cRLSign")
    extension("sign.ext", "FALSE", "digitalSignature")
    extension("kem.ext", "FALSE", "keyEncipherment")
    print("TEST CATEGORY: TC-037 KPQC ROOT AND ISSUING CERTIFICATES", flush=True)
    for i, signer in enumerate(SIGNERS):
        root, ca = f"root-{i}", f"ca-{i}"
        print(f"[TC-037][START] signer={signer}", flush=True)
        generate(root, signer)
        run("req", "-new", "-config", os.devnull, "-key", root + ".key",
            *PASSWORD, "-subj", "/CN=" + root, "-out", root + ".csr")
        run("req", "-verify", "-config", os.devnull, "-noout", "-in", root + ".csr")
        print(f"[TC-057][PASS] signer={signer} csr=verified", flush=True)
        run("req", "-new", "-x509", "-config", os.devnull, "-key", root + ".key",
            *PASSWORD, "-subj", "/CN=" + root, "-days", "4", "-set_serial", str(i+1),
            "-addext", "basicConstraints=critical,CA:TRUE,pathlen:1",
            "-addext", "keyUsage=critical,keyCertSign,cRLSign",
            "-addext", "subjectKeyIdentifier=hash", "-out", root + ".pem")
        verify(root, root, None)
        generate(ca, signer)
        issue(ca, root, "intermediate.ext", 100 + i)
        verify(ca, root, None)
        print(f"[TC-037][PASS] signer={signer} root=PASS intermediate=PASS", flush=True)

    print("TEST CATEGORY: TC-038 TC-039 TC-040 LEAF USE AND CHAIN REJECTION", flush=True)
    for i, profile in enumerate(PROFILES):
        signer = i % len(SIGNERS)
        root, ca, leaf = f"root-{signer}", f"ca-{signer}", f"leaf-{i}"
        signing = profile in SIGNERS
        print(f"[TC-038][START] profile={profile}", flush=True)
        generate(leaf, profile)
        issue(leaf, ca, "sign.ext" if signing else "kem.ext", 200 + i)
        verify(leaf, root, ca)
        der = run("x509", "-in", leaf + ".pem", "-outform", "DER")
        for length in (1, len(der) // 2, len(der) - 1):
            Path("leaf.der").write_bytes(der[:length])
            run("x509", "-inform", "DER", "-in", "leaf.der", "-noout", reject=True)
        print(f"[TC-051][PASS] profile={profile} certificate truncations=3", flush=True)
        Path("leaf.der").write_bytes(der)
        run("x509", "-inform", "DER", "-in", "leaf.der", "-out", "restored.pem")
        check(Path(leaf + ".pem").read_bytes() == Path("restored.pem").read_bytes(),
              "certificate PEM/DER round trip")
        verify("restored", root, ca)
        exercise(leaf, signing)
        print(f"[TC-038/039][PASS] profile={profile} issuer={SIGNERS[signer]} "
              f"operation={'signature' if signing else 'KEM'} depth=3", flush=True)
        verify(leaf, root, None, reject=True)
        verify(leaf, f"root-{(signer + 1) % len(SIGNERS)}", ca, reject=True)
        verify(leaf, root, ca, reject=True, offset=-86400, expected_error=9)
        verify(leaf, root, ca, reject=True, offset=3 * 86400, expected_error=10)
        Path("leaf.der").write_bytes(der[:-1] + bytes([der[-1] ^ 1]))
        run("x509", "-inform", "DER", "-in", "leaf.der", "-out", "tampered.pem")
        verify("tampered", root, ca, reject=True)
        if not signing:
            run("req", "-new", "-x509", "-config", os.devnull, "-key", leaf + ".key",
                *PASSWORD, "-subj", "/CN=invalid", "-out", "invalid.pem", reject=True)
        print(f"[TC-040][PASS] profile={profile} missing_ca wrong_root premature expired tampered", flush=True)
    for label, samples in timings.items():
        print(f"[X509][TIME] operation={label} count={len(samples)} "
              f"mean_ms={sum(samples) / len(samples) / 1e6:.3f}")
    print("[X509][RESULT] PASS roots=9 intermediates=9 leaves=16 rejected_chains=80 kem_signers_denied=7")


def main():
    global use_evp_kem
    versions = []
    for binary, _, env in (WRITER, READER):
        result = subprocess.check_output([binary, "version"], env=env, timeout=10)
        versions.append(result.decode().strip())
    print(f"[X509][RUNTIME] writer={versions[0]} reader={versions[1]}", flush=True)
    use_evp_kem = int(versions[1].split()[1].split(".")[1]) < 5
    old_mask = os.umask(0o077)
    try:
        with tempfile.TemporaryDirectory() as temp:
            previous = Path.cwd()
            try:
                os.chdir(temp)
                suite()
            finally:
                os.chdir(previous)
    finally:
        os.umask(old_mask)


if __name__ == "__main__":
    main()
