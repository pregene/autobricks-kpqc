#!/bin/sh
# Release input builder. Never run this inside an untrusted toolchain/environment.
# The output is a build/evidence directory, NOT an archive staging directory.
set -eu
umask 077
mode=release
if [ "${1:-}" = --candidate ]; then
    mode=candidate
    shift
fi
[ "$#" = 3 ] || { echo "Usage: $0 [--candidate] OPENSSL_PREFIX OPENSSL_LIBDIR NEW_OUTPUT_DIR" >&2; exit 2; }
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
prefix=$(realpath "$1")
lib=$(realpath "$2")
[ -x "$prefix/bin/openssl" ] && [ -f "$lib/libcrypto.so" ] || exit 2
# mkdir (not mkdir -p) deliberately refuses existing output or symlinks.
mkdir "$3"
out=$(realpath "$3")
cd "$project_dir"
unset CARGO_FEATURE_TEST_MTLS CARGO_ENCODED_RUSTFLAGS RUSTFLAGS CFLAGS CPPFLAGS \
    LDFLAGS LD_PRELOAD LD_AUDIT OPENSSL_CONF_INCLUDE
export OPENSSL_DIR="$prefix" OPENSSL_LIBDIR="$lib" LD_LIBRARY_PATH="$lib"
export OPENSSL_CONF=/dev/null CARGO_TARGET_DIR="$out/cargo" CC_ENABLE_DEBUG_OUTPUT=1
export OPENSSL_MODULES="$out/providers"
mkdir "$out/providers" "$out/evidence"
git rev-parse HEAD > "$out/evidence/commit.txt"
# A release is built only from a reviewed, committed, clean checkout.
# Ignored build outputs may exist, but this build never reuses them.
git status --porcelain > "$out/evidence/status.txt"
if [ "$mode" = release ] && [ -s "$out/evidence/status.txt" ]; then
    echo "Release source is dirty" >&2
    exit 1
fi
if [ "$mode" = release ] || [ -n "${KPQC_ARCHIVES:-}" ]; then
    : "${KPQC_ARCHIVES:?Set KPQC_ARCHIVES to the pinned source archive directory}"
    python3 scripts/verify-vendor.py > "$out/evidence/vendor.txt"
    python3 scripts/test-vendor-rejections.py >> "$out/evidence/vendor.txt"
fi
printf '%s\n' "$mode" > "$out/evidence/mode.txt"
sha256sum Cargo.toml Cargo.lock VERSION build.rs .cargo/config.toml package/seal-module.py benchmark/bm_kpqc.c \
    > "$out/evidence/sources.sha256"
find src/native src/provider vendor -type f -exec sha256sum {} + >> "$out/evidence/sources.sha256"
sha256sum src/*.rs >> "$out/evidence/sources.sha256"
cargo metadata --locked --no-default-features --format-version 1 > "$out/evidence/metadata.json"
python3 - "$out/evidence/metadata.json" <<'PY'
import json, sys
m = json.load(open(sys.argv[1]))
root = m["resolve"]["root"]
if root is None:
    raise SystemExit("Expected a root package")
node, = (n for n in m["resolve"]["nodes"] if n["id"] == root)
if node["features"]:
    raise SystemExit(f"Unexpected production features: {node['features']}")
PY
"$prefix/bin/openssl" version -a > "$out/evidence/openssl.txt"
rustc -Vv > "$out/evidence/rustc.txt"
cargo -V > "$out/evidence/cargo.txt"
cc --version > "$out/evidence/cc.txt"
cargo build --lib --release --locked --no-default-features -vv \
    > "$out/evidence/build.log" 2>&1
# Evidence is useful even though release binaries are stripped.
find "$CARGO_TARGET_DIR/release/build" -type f -name libkpqc_provider.a \
    > "$out/evidence/provider-archives.txt"
[ "$(wc -l < "$out/evidence/provider-archives.txt")" = 1 ]
archive=$(cat "$out/evidence/provider-archives.txt")
ar t "$archive" > "$out/evidence/provider-objects.txt"
nm -a "$archive" > "$out/evidence/provider-symbols.txt"
strings -a "$archive" > "$out/evidence/provider-strings.txt"
if grep -E '(^|[[:space:]])(capabilities|schemes)([.[:space:]]|$)' \
    "$out/evidence/provider-symbols.txt" ||
   grep -E 'kpqc-test-mtls|TLS-SIGALG|tls-sigalg-code-point|\[TEST ONLY\]' \
    "$out/evidence/provider-strings.txt"; then
    echo "Test-only code or marker found in production archive" >&2
    exit 1
fi
grep -F 'KPQC_TEST_MTLS=0' "$out/evidence/build.log" >/dev/null
version=$(cat VERSION)
module="libautobricks_kpqc_${version}.so"
install -m 0644 "$CARGO_TARGET_DIR/release/libautobricks_kpqc.so" "$out/$module"
ln -s "../$module" "$out/providers/autobricks-kpqc.so"
cc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror \
    -DAUTOBRICKS_KPQC_VERSION="$version" -I"$prefix/include" \
    benchmark/bm_kpqc.c -L"$lib" -lcrypto -ldl -pthread -o "$out/bm-kpqc"
sha256sum "$out/$module" "$out/bm-kpqc" > "$out/evidence/artifacts.sha256"
readelf -h -d -W "$out/providers/autobricks-kpqc.so" > "$out/evidence/provider-elf.txt"
nm -D --defined-only "$out/providers/autobricks-kpqc.so" > "$out/evidence/provider-exports.txt"
grep -E '[[:space:]]OSSL_provider_init$' "$out/evidence/provider-exports.txt" >/dev/null
scripts/provider-boundary.sh "$prefix" "$lib" "$out/providers" > "$out/evidence/boundary.log"
"$out/bm-kpqc" --provider-path "$out/providers" --samples 3 > "$out/evidence/smoke.log"
sha256sum --check "$out/evidence/artifacts.sha256"
sha256sum --check --quiet "$out/evidence/sources.sha256"
echo "[PRODUCTION BUILD][PASS] mode=$mode"
