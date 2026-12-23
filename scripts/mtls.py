#!/usr/bin/env python3
"""Exercise TLS 1.3 peer authentication in independent processes over a socket pair."""
import argparse
import itertools
import os
from pathlib import Path
import re
import secrets
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
ML_DSA = {
    "ML-DSA-44": ("mldsa44", "2.16.840.1.101.3.4.3.17"),
    "ML-DSA-65": ("mldsa65", "2.16.840.1.101.3.4.3.18"),
    "ML-DSA-87": ("mldsa87", "2.16.840.1.101.3.4.3.19"),
}
# OpenSSL security bits, then FIPS 204 Table 2 public key and signature bytes.
# Keep the expected inventory independent of the session loop.
ML_DSA_EXPECTED = {
    "ML-DSA-44": (128, 1312, 2420),
    "ML-DSA-65": (192, 1952, 3309),
    "ML-DSA-87": (256, 2592, 4627),
}
NEGATIVE = {
    "missing-client": ("missing-client", "peer-abort"),
    "untrusted-client": ("wrong-root", "peer-abort"),
    "untrusted-server": ("peer-abort", "wrong-root"),
    "wrong-name": ("peer-abort", "wrong-name"),
    "classical-only": ("classical-only", "peer-abort"),
    "wrong-oid": ("wrong-oid", "peer-abort"),
}


def provider_dir(out, scheme):
    if scheme.startswith("mldsa"):
        return out / "providers"
    test = out.parent / "test-mtls" / "providers"
    prod_module = out / "providers" / "autobricks-kpqc.so"
    test_module = test / "autobricks-kpqc.so"
    if not prod_module.is_file() or not test_module.is_file() or prod_module.samefile(test_module):
        raise SystemExit("[MTLS][FAIL] missing or aliased production/test provider")
    return test


def runtime_env(lib, modules):
    env = dict(os.environ, LD_LIBRARY_PATH=str(lib), OPENSSL_CONF=os.devnull,
               OPENSSL_MODULES=str(modules))
    for key in ("LD_PRELOAD", "LD_AUDIT", "OPENSSL_CONF_INCLUDE"):
        env.pop(key, None)
    return env


def identities(work, openssl, target, profile):
    out, lib, version = target
    providers = ["-provider", "default", "-provider", "autobricks-kpqc"]
    if int(version.split(".")[1]) < 5:
        module = Path(os.environ.get("KPQC_PQC_MODULE", ""))
        if not module.is_absolute() or not module.is_file():
            raise SystemExit("[MTLS][FAIL] set KPQC_PQC_MODULE to the absolute PQC module path")
        providers.extend(["-provider", module])

    def run(operation, *args):
        subprocess.run([openssl, operation, "-provider-path", out / "providers",
                        *providers, *args],
                       cwd=work, env=runtime_env(lib, out / "providers"),
                       timeout=30, check=True, stdin=subprocess.DEVNULL)

    (work / "passphrase").write_text(secrets.token_hex(32) + "\n")
    password = "file:passphrase"
    for serial, label in enumerate(("root", "issuer", "server", "client"), 1):
        run("genpkey", "-algorithm", profile, "-aes-256-cbc", "-pass", password,
            "-out", label + ".key")
        if label == "root":
            run("req", "-new", "-x509", "-config", os.devnull, "-key", "root.key",
                "-passin", password, "-subj", "/CN=Root", "-days", "2", "-set_serial", "1",
                "-addext", "basicConstraints=critical,CA:TRUE,pathlen:1",
                "-addext", "keyUsage=critical,keyCertSign,cRLSign",
                "-addext", "subjectKeyIdentifier=hash", "-out", "root.pem")
            continue
        issuer = "root" if label == "issuer" else "issuer"
        if label == "issuer":
            ext = ("basicConstraints=critical,CA:TRUE,pathlen:0\n"
                   "keyUsage=critical,keyCertSign,cRLSign\n")
        else:
            ext = ("basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\n"
                   f"extendedKeyUsage={label}Auth\nsubjectAltName=DNS:{label}\n")
        (work / "extension").write_text(ext + "subjectKeyIdentifier=hash\n"
                                        "authorityKeyIdentifier=keyid:always\n")
        run("pkey", "-in", label + ".key", "-passin", password, "-pubout", "-out", "public.pem")
        run("x509", "-new", "-force_pubkey", "public.pem", "-subj", "/CN=" + label,
            "-CA", issuer + ".pem", "-CAkey", issuer + ".key", "-passin", password,
            "-set_serial", str(serial), "-days", "1", "-extfile", "extension",
            "-out", label + ".pem")
        if label != "issuer":
            with (work / (label + ".pem")).open("ab") as chain:
                chain.write((work / "issuer.pem").read_bytes())


def exchange(work, server, client, scheme, oid, scenario):
    wrong = ML_DSA["ML-DSA-44" if scheme != "mldsa44" else "ML-DSA-65"][1]
    children = []
    started = time.monotonic()
    try:
        a, b = socket.socketpair()
        with a, b:
            for role, channel, (out, lib, version) in (("server", a, server), ("client", b, client)):
                fd = channel.fileno()
                modules = provider_dir(out, scheme)
                cmd = [out / "mtls", role, modules, version, scheme, oid, wrong,
                       scenario, str(fd)]
                children.append(subprocess.Popen(cmd, cwd=work, pass_fds=(fd,),
                                env=runtime_env(lib, modules),
                                stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, text=True))
        results = tuple(p.communicate(timeout=35)[0].strip() for p in children)
        if any(p.returncode for p in children):
            raise SystemExit(f"[MTLS][FAIL] {scheme} {scenario} exits={[p.returncode for p in children]}")
        if scenario == "ok":
            if results[0] != results[1] or not results[0].startswith(f"TLSv1.3 X25519MLKEM768 {scheme} TLS_"):
                raise SystemExit(f"[MTLS][FAIL] negotiation {results}")
        elif results != NEGATIVE[scenario]:
            raise SystemExit(f"[MTLS][FAIL] {scenario} actual={results}")
        return results[0], (time.monotonic() - started) * 1000
    finally:
        for child in children:
            if child.poll() is None:
                child.kill()
            child.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--production-only", action="store_true",
                        help="run only ML-DSA sessions against production artifacts")
    parser.add_argument("openssl", type=Path)
    parser.add_argument("targets", nargs="+", help="one or two triples: build-dir lib-dir version")
    args = parser.parse_args()
    if len(args.targets) not in (3, 6):
        parser.error("expected one or two runtime triples")
    targets = [(Path(out).resolve(), Path(lib).resolve(), v)
               for out, lib, v in zip(*[iter(args.targets)] * 3)]
    versions = [v for _, _, v in targets]
    if len(set(versions)) != len(versions) or any(
            not v.startswith(tuple(f"3.{minor}." for minor in range(2, 7))) for v in versions):
        parser.error("expected distinct OpenSSL 3.2 through 3.6 runtimes")
    source = (ROOT / "src/provider/profiles.h").read_text()
    profiles = re.findall(r'"((?:AIMer|HAETAE)-[\w]+)",\s*\d+,\s*"([0-9.]+)"', source)
    if len(profiles) != 9 or len(dict(profiles)) != 9 or len({v for _, v in profiles}) != 9:
        parser.error("incomplete KpqC signature registry")
    algorithms = dict(ML_DSA)
    if not args.production_only:
        algorithms.update({p: (p, oid) for p, oid in profiles})
    passed = rejected = 0
    deliveries = set()
    cases = "TC-041 TC-043 TC-044" if args.production_only else "TC-041 TC-042 TC-043 TC-044"
    print(f"TEST CATEGORY: {cases} TLS 1.3 MUTUAL AUTHENTICATION", flush=True)
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        for profile, (scheme, oid) in algorithms.items():
            tc = "TC-041" if profile in ML_DSA else "TC-042"
            print(f"[{tc}][START] profile={profile}", flush=True)
            identities(work, args.openssl.resolve(), targets[0], profile)
            print(f"[{tc}][ISSUED] profile={profile} oid={oid} root issuer server client", flush=True)
            if not (work / "other.pem").exists():
                # A different signing key and subject from the active root.
                subprocess.run([args.openssl.resolve(), "req", "-new", "-x509", "-config", os.devnull,
                                "-newkey", "EC", "-pkeyopt", "ec_paramgen_curve:P-256", "-noenc",
                                "-keyout", os.devnull, "-subj", "/CN=Other", "-out", "other.pem"],
                               cwd=work, env=runtime_env(targets[0][1], targets[0][0] / "providers"),
                               stderr=subprocess.PIPE, check=True, timeout=30)
            for server, client in itertools.product(targets, repeat=2):
                pair = f"profile={profile} server={server[2]} client={client[2]}"
                if profile in ML_DSA:
                    print(f"[TC-044][START] {pair}", flush=True)
                session, ms = exchange(work, server, client, scheme, oid, "ok")
                if profile in ML_DSA:
                    bits, key, signature = ML_DSA_EXPECTED[profile]
                    fields = dict(item.split("=", 1) for item in session.split()[4:])
                    if (fields.get("security_bits") != str(bits) or
                            fields.get("public_bytes") != str(key) or
                            fields.get("signature_bytes") != str(signature) or
                            fields.get("messages_each_way") != "1000" or
                            fields.get("bytes_each_way") != "4355400"):
                        raise SystemExit(f"[TC-044][FAIL] {pair} {session}")
                    deliveries.add((profile, server[2], client[2]))
                    print(f"[TC-044][PASS] {pair} client_to_server=1000 server_to_client=1000 "
                          "byte_match=OK", flush=True)
                print(f"[{tc}][PASS] {pair} {session} ping_pong=OK close=OK elapsed_ms={ms:.3f}", flush=True)
                passed += 1
                print(f"[TC-043][START] {pair}", flush=True)
                for scenario in NEGATIVE:
                    exchange(work, server, client, scheme, oid, scenario)
                    rejected += 1
                print(f"[TC-043][PASS] {pair} rejected={','.join(NEGATIVE)}", flush=True)
    versions = [target[2] for target in targets]
    if deliveries != set(itertools.product(ML_DSA_EXPECTED, versions, versions)):
        raise SystemExit("[TC-044][FAIL] incomplete ML-DSA session matrix")
    print(f"[TC-044][RESULT] PASS profiles=3 sessions={len(deliveries)} "
          f"messages={len(deliveries)*2000}")
    scope = "production-only" if args.production_only else "production-and-test"
    if passed != len(algorithms) * len(targets)**2 or rejected != passed * len(NEGATIVE):
        raise SystemExit("[MTLS][FAIL] incomplete session matrix")
    print(f"[MTLS][RESULT] PASS scope={scope} profiles={len(algorithms)} pairs={len(targets)**2} "
          f"sessions={passed} rejected={rejected}")


if __name__ == "__main__":
    os.umask(0o077)
    main()
