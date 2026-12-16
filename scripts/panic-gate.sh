#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
openssl_prefix=
openssl_libdir=${OPENSSL_LIBDIR:-}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --openssl-prefix)
            [ "$#" -ge 2 ] || exit 2
            openssl_prefix=$2
            shift 2
            ;;
        --openssl-libdir)
            [ "$#" -ge 2 ] || exit 2
            openssl_libdir=$2
            shift 2
            ;;
        *)
            echo "ERROR [KPQC-BM:9209] reason=ARGUMENT_INVALID" >&2
            exit 2
            ;;
    esac
done

if [ -z "$openssl_prefix" ] || [ ! -x "$openssl_prefix/bin/openssl" ]; then
    echo "ERROR [KPQC-BM:9201] reason=OPENSSL_PREFIX_INVALID" >&2
    exit 2
fi
if [ -z "$openssl_libdir" ]; then
    if [ -f "$openssl_prefix/lib64/libcrypto.so" ]; then
        openssl_libdir=$openssl_prefix/lib64
    else
        openssl_libdir=$openssl_prefix/lib
    fi
fi

cd "$project_dir"

echo "============================================================"
echo "TEST CATEGORY: PANIC GATE"
echo "Purpose: reject uncontrolled panic, abort and signal exits"
echo "============================================================"

echo "[PANIC-GATE][START] PG-001 release panic strategy"
grep -A5 '^\[profile.release\]' Cargo.toml | grep -F 'panic = "abort"' >/dev/null
echo "[PANIC-GATE][PASS] PG-001 release panic strategy is abort"

echo "[PANIC-GATE][START] PG-002 production Rust panic-source audit"
if {
    sed '/^#\[cfg(test)\]/,$d' src/native.rs
    sed '/^#\[cfg(test)\]/,$d' src/lib.rs
} | grep -En 'panic!|todo!|unimplemented!|\.unwrap\(|\.expect\(' >/dev/null; then
    echo "ERROR [KPQC-BM:9210] reason=PRODUCTION_PANIC_SOURCE" >&2
    exit 1
fi
echo "[PANIC-GATE][PASS] PG-002 no direct production panic source"

expected_banner="Autobricks KpqC Benchmark $(cat VERSION) (C) 2026 Autobricks, Co."
echo "[PANIC-GATE][START] PG-003 distributed binary banner and help"
actual_banner=$(
    LD_LIBRARY_PATH="$openssl_libdir" bin/bm-kpqc --version
)
[ "$actual_banner" = "$expected_banner" ] || {
    echo "ERROR [KPQC-BM:9210] reason=BANNER_MISMATCH" >&2
    exit 1
}
help_banner=$(
    LD_LIBRARY_PATH="$openssl_libdir" bin/bm-kpqc --help | sed -n '1p'
)
[ "$help_banner" = "$expected_banner" ] || {
    echo "ERROR [KPQC-BM:9210] reason=HELP_BANNER_MISMATCH" >&2
    exit 1
}
for section in Usage "Global options" Examples
do
    LD_LIBRARY_PATH="$openssl_libdir" bin/bm-kpqc --help | grep -Fx "$section" >/dev/null
done
echo "[PANIC-GATE][PASS] PG-003 banner and help"

expect_status()
{
    expected=$1
    name=$2
    shift 2
    set +e
    diagnostic=$("$@" 2>&1)
    status=$?
    set -e
    if [ "$status" -ne "$expected" ]; then
        echo "ERROR [KPQC-BM:9210] reason=EXIT_STATUS_MISMATCH case=$name expected=$expected actual=$status" >&2
        exit 1
    fi
    case "$name" in
        PG-004A) code=9201 ;;
        PG-004B|PG-004C) code=9209 ;;
        PG-004D) code=9210 ;;
        *) exit 1 ;;
    esac
    printf '%s\n' "$diagnostic" | grep -F "ERROR [KPQC-BM:$code] reason=" >/dev/null
    echo "[PANIC-GATE][PASS] $name exit=$status code=$code"
}

echo "[PANIC-GATE][START] PG-004 controlled invalid-input exits"
expect_status 2 PG-004A env LD_LIBRARY_PATH="$openssl_libdir" \
    bin/bm-kpqc --samples 1
expect_status 2 PG-004B env LD_LIBRARY_PATH="$openssl_libdir" \
    bin/bm-kpqc --provider-path "$project_dir/bin/providers" --samples 0
expect_status 2 PG-004C env LD_LIBRARY_PATH="$openssl_libdir" \
    bin/bm-kpqc --provider-path "$project_dir/bin/providers" --unknown

missing_provider_dir=$(mktemp -d)
trap 'rm -rf "$missing_provider_dir"' EXIT HUP INT TERM
expect_status 1 PG-004D env LD_LIBRARY_PATH="$openssl_libdir" \
    bin/bm-kpqc --provider-path "$missing_provider_dir" --samples 1

echo "[PANIC-GATE][START] PG-005 all-profile functional execution"
LD_LIBRARY_PATH="$openssl_libdir" \
    bin/bm-kpqc --provider-path "$project_dir/bin/providers" --samples 1 \
    >/dev/null
echo "[PANIC-GATE][PASS] PG-005 all 16 profiles completed without panic or signal"
echo "[PANIC-GATE][RESULT] PASS"
