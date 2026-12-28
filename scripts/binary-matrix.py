#!/usr/bin/env python3
"""TC-058. Use the same extracted provider and benchmark with seven runtimes."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile
from threading import Lock

OUTPUT_LOCK = Lock()

ROOT = Path(__file__).resolve().parents[1]
VERSION = (ROOT / "VERSION").read_text().strip()
BANNER = f"Autobricks KpqC Benchmark {VERSION} (C) 2026 Autobricks, Co."
RUNTIMES = "3.0.2 3.1.8 3.2.6 3.3.7 3.4.8 3.5.10 3.6.5".split()


def require(condition, message):
    if not condition:
        raise SystemExit(f"[TC-058][FAIL] {message}")


def verify(path, digest):
    require(hashlib.sha256(path.read_bytes()).hexdigest() == digest, f"digest mismatch {path.name}")


def run(command, directory, evidence, *args):
    result = subprocess.run([*command, *args], cwd=directory, text=True,
                            capture_output=True, timeout=180)
    if evidence is not None:
        with evidence.open("a", encoding="utf-8") as log:
            log.write(json.dumps({"command": result.args, "exit": result.returncode}) + "\n")
            log.write(result.stdout)
            log.write(result.stderr)
    result.check_returncode()
    return result.stdout


def check(platform, pins, config):
    windows = platform == "windows-x86_64"
    name = f"autobricks-kpqc-{VERSION}-{platform}"
    archive = ROOT / "build" / (name + (".zip" if windows else ".tar.gz"))
    verify(archive, pins["archive"])
    parent = config["windows_temp"] if windows else None
    with tempfile.TemporaryDirectory(dir=parent) as tmp:
        if windows:
            with zipfile.ZipFile(archive) as z:
                z.extractall(tmp)
        else:
            with tarfile.open(archive) as tar:
                tar.extractall(tmp, filter="data")
        directory = Path(tmp) / name
        module = directory / ("autobricks-kpqc.dll" if windows else "autobricks-kpqc.so")
        exe = directory / ("bm-kpqc.exe" if windows else "bm-kpqc")
        for version in RUNTIMES:
            verify(module, pins["module"])
            verify(exe, pins["benchmark"])
            if windows:
                dll = Path(config["windows"][version])
                require(dll.is_file(), f"missing Windows runtime {version}")
                shutil.copyfile(dll, directory / "libcrypto-3-x64.dll")
                command = [str(exe)]
            else:
                arch = platform.rsplit("-", 1)[1]
                lib = Path(config[arch][version]).resolve(strict=True)
                require((lib / "libcrypto.so.3").is_file(), f"missing {arch} runtime {version}")
                command = [
                    "docker", "run", "--rm", "--network", "none", "--platform", f"linux/{arch}",
                    "-v", f"{directory}:/app:ro", "-v", f"{lib}:/crypto:ro",
                    "-e", "LD_LIBRARY_PATH=/crypto", "-e", "OPENSSL_CONF=/dev/null",
                    "-w", "/app", config["images"][platform], "./bm-kpqc",
                ]
            evidence = None
            if "evidence_directory" in config:
                evidence = Path(config["evidence_directory"]) / f"{platform}-{version}.log"
                with evidence.open("x", encoding="utf-8") as log:
                    log.write(json.dumps(pins, sort_keys=True) + "\n")
            if version == "3.5.10":
                require(run(command, directory, evidence, "--version").splitlines() == [BANNER], "version")
                help_lines = run(command, directory, evidence, "--help").splitlines()
                require(help_lines[0] == BANNER and
                        all(h in help_lines for h in ("Usage", "Global options", "Examples")), "help")
            lines = run(command, directory, evidence, "--provider-path", ".", "--samples", "3").splitlines()
            require(lines[0] == BANNER and lines[1].startswith("headers=OpenSSL 3.5.10 ")
                    and f" runtime=OpenSSL {version} " in lines[1], f"wrong runtime {lines[:2]}")
            profiles = [line.split()[1] for line in lines if line.startswith("functional profile=")]
            require(len(set(profiles)) == len(profiles) == 16 and lines[-1] == "result=PASS"
                    and sum(line.startswith("sample profile=") for line in lines) == 48
                    and not any("FAIL" in line for line in lines), f"{platform} {version}")
            verify(module, pins["module"])
            verify(exe, pins["benchmark"])
            with OUTPUT_LOCK:
                print(f"[TC-058][PASS] {platform} runtime={version} profiles=16 samples=48", flush=True)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: binary-matrix.py CONFIG.json")
    settings = json.loads(Path(sys.argv[1]).read_text())
    targets = json.loads((ROOT / "package/manifest.json").read_text())["platforms"]
    require(len(targets) == 5, "expected five packages")
    with ThreadPoolExecutor(max_workers=len(targets)) as pool:
        jobs = [pool.submit(check, target, hashes, settings)
                for target, hashes in targets.items()]
        for job in jobs:
            job.result()
    print("[TC-058][RESULT] PASS packages=5 combinations=35")
