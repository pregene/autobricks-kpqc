#!/bin/sh
# TC-013, TC-045. Never change timestamps or delete headers in the checkout.
set -eu
[ "$#" = 2 ] || { echo "Usage: $0 OPENSSL_PREFIX OPENSSL_LIBDIR" >&2; exit 2; }
export OPENSSL_DIR="$(realpath "$1")" OPENSSL_LIBDIR="$(realpath "$2")"
export LD_LIBRARY_PATH="$OPENSSL_LIBDIR" OPENSSL_CONF=/dev/null
cd "$(dirname "$0")/.."
root=$PWD
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/package"
cp package/seal-module.py "$work/package/"
cp -R .cargo Cargo.toml Cargo.lock VERSION build.rs vendor src "$work/"
cd "$work"
echo "TEST CATEGORY: TC-013 TC-045 PROVIDER REBUILD"
"$OPENSSL_DIR/bin/openssl" version
build_variant()
{
    variant=$1
    expected=$2
    shift 2
    export CARGO_TARGET_DIR="$work/$variant/cargo"
    if ! cargo build --locked --release --no-default-features -v "$@" > "$variant.log" 2>&1; then
        cat "$variant.log" >&2
        exit 1
    fi
    if ! grep -F "$expected autobricks-kpqc " "$variant.log"; then
        cat "$variant.log" >&2
        exit 1
    fi
    mkdir -p "$variant/providers"
    cp "$CARGO_TARGET_DIR/release/libautobricks_kpqc.so" "$variant/providers/autobricks-kpqc.so"
}
mv src/test/provider disabled
CARGO_FEATURE_TEST_MTLS=0 build_variant production Compiling
"$root/scripts/provider-boundary.sh" "$OPENSSL_DIR" "$OPENSSL_LIBDIR" "$work/production/providers"
if CARGO_TARGET_DIR="$work/test/cargo" cargo build --locked --release --no-default-features \
    --features test-mtls > missing.log 2>&1; then
    echo "[TC-045][FAIL] test build succeeded without the registration header" >&2
    exit 1
fi
grep -F 'mtls.h' missing.log >/dev/null || { cat missing.log >&2; exit 1; }
mv disabled src/test/provider
build_variant test Compiling --features test-mtls
touch src/test/provider/mtls.h
build_variant production Fresh
build_variant test Compiling --features test-mtls
for source in src/native/entropy_bridge.h src/native/aimer.c; do
    touch "$source"
    build_variant production Compiling
    build_variant test Compiling --features test-mtls
    echo "[TC-013][PASS] rebuilt both variants for $source"
done
"$root/scripts/provider-boundary.sh" "$OPENSSL_DIR" "$OPENSSL_LIBDIR" \
    "$work/production/providers" "$work/test/providers"
echo "[TC-013][RESULT] PASS"
