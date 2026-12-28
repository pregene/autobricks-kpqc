#!/usr/bin/env python3
"""TC-061. Test rejected module loads on disposable package copies."""
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile
from threading import Lock

OUTPUT_LOCK = Lock()

HERE = Path(__file__).resolve().parent
matrix = runpy.run_path(str(HERE / "binary-matrix.py"))
variants = runpy.run_path(str(HERE / "provider-post.py"))["variants"]
verify = matrix["verify"]


def check(platform, pins, config):
    windows = platform == "windows-x86_64"
    archive_name = f"autobricks-kpqc-{matrix['VERSION']}-{platform}"
    archive = HERE.parent / "build" / (archive_name + (".zip" if windows else ".tar.gz"))
    verify(archive, pins["archive"])
    with tempfile.TemporaryDirectory(dir=config["windows_temp"] if windows else None) as tmp:
        work = Path(tmp)
        if windows:
            with zipfile.ZipFile(archive) as package:
                package.extractall(work)
        else:
            with tarfile.open(archive) as package:
                package.extractall(work, filter="data")
        base = work / archive_name
        module = "autobricks-kpqc." + ("dll" if windows else "so")
        benchmark = "bm-kpqc.exe" if windows else "bm-kpqc"
        verify(base / module, pins["module"])
        verify(base / benchmark, pins["benchmark"])
        shutil.copy(base / benchmark, work)
        for runtime in matrix["RUNTIMES"]:
            if windows:
                shutil.copyfile(config["windows"][runtime], work / "libcrypto-3-x64.dll")
                command = [str(work / benchmark)]
            else:
                arch = platform.rsplit("-", 1)[1]
                lib = config[arch][runtime]
                command = ["docker", "run", "--rm", "--network", "none", "--platform",
                           f"linux/{arch}", "-v", f"{work}:/app:ro", "-v", f"{lib}:/crypto:ro",
                           "-e", "LD_LIBRARY_PATH=/crypto", "-e", "OPENSSL_CONF=/dev/null",
                           "-w", "/app", config["images"][platform], "./bm-kpqc"]
            for case, data in variants(base / module):
                (work / module).write_bytes(data)
                result = subprocess.run([*command, "--provider-path", ".", "--samples", "1"],
                                        cwd=work, text=True, capture_output=True, timeout=180)
                if case == "normal":
                    ok = (result.returncode == 0 and f"runtime=OpenSSL {runtime} " in result.stdout
                          and result.stdout.rstrip().endswith("result=PASS"))
                else:
                    ok = (result.returncode == 1 and not result.stdout
                          and "init fail" in result.stderr and "BENCHMARK_FAILED" in result.stderr)
                if not ok:
                    raise RuntimeError(f"{platform} {runtime} {case} {result.returncode} {result.stderr}")
                with OUTPUT_LOCK:
                    print(f"[TC-061][PASS] {platform} {runtime} {case} exit={result.returncode}",
                          flush=True)


if __name__ == "__main__":
    settings = json.loads(Path(sys.argv[1]).read_text())
    targets = json.loads((HERE.parent / "package/manifest.json").read_text())["platforms"]
    if len(targets) != 5:
        raise ValueError("Expected five packages")
    with ThreadPoolExecutor(max_workers=5) as pool:
        jobs = [pool.submit(check, name, pins, settings) for name, pins in targets.items()]
        for job in jobs:
            job.result()
    print("[TC-061][RESULT] PASS controls=35 rejected=140")
