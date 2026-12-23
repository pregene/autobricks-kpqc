#!/bin/sh
# TC-045: check exact files and activation paths, never package the probe.
set -eu
[ "$#" = 3 ] || [ "$#" = 4 ] || exit 2
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
prefix=$(realpath "$1")
lib=$(realpath "$2")
prod=$(realpath "$3")
test_dir=
[ "$#" = 3 ] || test_dir=$(realpath "$4")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
unset LD_PRELOAD LD_AUDIT OPENSSL_CONF_INCLUDE
export LD_LIBRARY_PATH="$lib" OPENSSL_CONF=/dev/null
runtime=$("$prefix/bin/openssl" version | cut -d' ' -f2)
version=$(cat "$project_dir/VERSION")
python3 - "$prod/autobricks-kpqc.so" "${test_dir:+$test_dir/autobricks-kpqc.so}" <<'PY'
import os, pathlib, sys
markers = (b"kpqc-test-mtls", b"TLS-SIGALG", b"tls-sigalg-code-point",
           b"Autobricks KpqC [TEST ONLY]")
prod = pathlib.Path(sys.argv[1])
data = prod.read_bytes()
if data[:4] != b"\x7fELF" or any(x in data for x in markers):
    raise SystemExit("[TC-045][FAIL] unexpected production binary or test marker")
if sys.argv[2]:
    test = pathlib.Path(sys.argv[2])
    if os.path.samefile(prod, test) or data == test.read_bytes():
        raise SystemExit("[TC-045][FAIL] aliased or identical artifacts")
    if not all(x in test.read_bytes() for x in markers):
        raise SystemExit("[TC-045][FAIL] positive-control marker missing")
print("[TC-045][PASS] binary marker checks")
PY
case "$runtime" in
    3.0.*|3.1.*)
        test -z "$test_dir"
        info=$("$prefix/bin/openssl" list -providers -provider-path "$prod" \
            -provider default -provider autobricks-kpqc)
        printf '%s\n' "$info" | grep -Fq 'name: Autobricks KpqC'
        printf '%s\n' "$info" | grep -Fq "version: $version"
        echo "[TC-057][PASS] production only, no private TLS schemes"
        exit 0 ;;
esac
cc -std=c11 -Wall -Wextra -Werror -DAUTOBRICKS_KPQC_VERSION="$version" \
    -I"$prefix/include" "$project_dir/src/test/provider_boundary.c" \
    -L"$lib" -lssl -lcrypto -o "$work/probe"
cat > "$work/openssl.cnf" <<'CONF'
config_diagnostics = 1
openssl_conf = init
[init]
providers = providers
[providers]
default = default_section
autobricks-kpqc = kpqc_section
[default_section]
activate = 1
[kpqc_section]
module = $ENV::KPQC_BOUNDARY_MODULE
kpqc-test-mtls = yes
activate = 1
CONF
check()
{
    dir=$1
    kind=$2
    export OPENSSL_MODULES="$dir"
    export KPQC_BOUNDARY_MODULE="$dir/autobricks-kpqc.so"
    sha256sum "$KPQC_BOUNDARY_MODULE"
    for load in default yes config; do
        echo "[TC-045][START] runtime=$runtime variant=$kind load=$load"
        timeout 30 "$work/probe" "$dir" "$runtime" "$kind" "$load" "$work/openssl.cnf"
    done
}
check "$prod" production
[ -z "$test_dir" ] || check "$test_dir" test
echo "[TC-045][RESULT] PASS"
