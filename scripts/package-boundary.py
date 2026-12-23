"""TC-060. Compare pinned packages with separate test-mtls controls."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERSION = (ROOT / "VERSION").read_text().strip()
SSL = "3.5.10"
MARKERS = (b"kpqc-test-mtls", b"TLS-SIGALG", b"tls-sigalg-code-point",
           b"Autobricks KpqC [TEST ONLY]")


def verify(path, digest):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected digest for {path.name}")


def check(platform, pins, config):
    win = platform == "windows-x86_64"
    arch = "windows" if win else platform.split("-")[-1]
    controls = Path(config["probes"][arch])
    runtime = Path(config[arch][SSL])
    name = f"autobricks-kpqc-{VERSION}-{platform}"
    archive = ROOT / "build" / (name + (".zip" if win else ".tar.gz"))
    verify(archive, pins["archive"])
    with tempfile.TemporaryDirectory(dir=config["windows_temp"] if win else None) as tmp:
        work = Path(tmp)
        if win:
            with zipfile.ZipFile(archive) as z:
                z.extractall(tmp)
            for lib in (runtime, runtime.with_name("libssl-3-x64.dll")):
                shutil.copy(lib, work)
            base = subprocess.check_output(["wslpath", "-m", tmp], text=True).strip()
            command = [str(work / "probe.exe")]
        else:
            with tarfile.open(archive) as tar:
                tar.extractall(tmp, filter="data")
            base = "/work"
            command = ["docker", "run", "--rm", "--network", "none", "--platform",
                       f"linux/{arch}", "-v", f"{tmp}:/work:ro", "-v", f"{runtime}:/crypto:ro",
                       "-e", "LD_LIBRARY_PATH=/crypto", "-e", "OPENSSL_CONF=/dev/null",
                       "-w", base, config["images"][platform], "./probe"]
        prod = work / "production"
        (work / name).rename(prod)
        module = "autobricks-kpqc." + ("dll" if win else "so")
        bench = prod / ("bm-kpqc.exe" if win else "bm-kpqc")
        verify(prod / module, pins["module"])
        verify(bench, pins["benchmark"])
        for path in (prod / module, bench):
            data = path.read_bytes()
            if any(m in data for m in MARKERS + (b"__asan_init", b"__tsan_init")):
                raise ValueError(f"Unexpected test marker in {path.name}")
        shutil.copy(controls / ("probe.exe" if win else "probe"), work)
        (work / "test").mkdir()
        control = work / "test" / module
        shutil.copy(controls / "test" / module, control)
        data = control.read_bytes()
        if not all(m in data for m in MARKERS):
            raise ValueError("Missing positive control markers")
        for kind in ("production", "test"):
            directory = f"{base}/{kind}"
            (work / "openssl.cnf").write_text(f"""openssl_conf = init
[init]
providers = providers
[providers]
default = base
autobricks-kpqc = kpqc
[base]
activate = 1
[kpqc]
module = "{directory}/{module}"
kpqc-test-mtls = yes
activate = 1
""")
            for mode in ("default", "yes", "config"):
                subprocess.run([*command, directory, SSL, kind, mode, f"{base}/openssl.cnf"],
                               cwd=work, check=True, timeout=60)
                print(f"[TC-060][PASS] {platform} {kind} {mode}", flush=True)


if __name__ == "__main__":
    settings = json.loads(Path(sys.argv[1]).read_text())
    targets = json.loads((ROOT / "package/manifest.json").read_text())["platforms"]
    if len(targets) != 5:
        raise ValueError("Expected five packages")
    for target, hashes in targets.items():
        check(target, hashes, settings)
