#!/bin/sh
# TC-046. Use one copy of the actual package across both OpenSSL runtimes.
set -eu
[ "$#" -eq 4 ] || { echo "Usage: $0 PREFIX35 LIB35 PREFIX36 LIB36" >&2; exit 2; }
prefix35=$(realpath "$1")
lib35=$(realpath "$2")
prefix36=$(realpath "$3")
lib36=$(realpath "$4")
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
unset LD_PRELOAD LD_AUDIT OPENSSL_CONF_INCLUDE
export OPENSSL_CONF=/dev/null
version=$(cat VERSION)
root=autobricks-kpqc-$version-ubuntu-22.04-amd64
library=libautobricks_kpqc_$version.so
owner=bin/ubuntu-22.04/amd64
pkg=$work/$root
echo "TEST CATEGORY: TC-046 PACKAGED PROVIDER"
cp "build/$root.tar.gz" "$work/archive.tar.gz"
python3 scripts/verify-release-archive.py "$work/archive.tar.gz" package/manifest.json \
    "$owner/$library" "$owner/bm-kpqc"
LD_LIBRARY_PATH="$lib35" scripts/test-release-signature.sh "$prefix35/bin/openssl" "build/$root.tar.gz"
python3 scripts/test-archive-rejections.py "$work/archive.tar.gz" package/manifest.json \
    "$owner/$library" "$owner/bm-kpqc"
tar --no-same-owner -xzf "$work/archive.tar.gz" -C "$work"
cmp "$owner/$library" "$pkg/usr/lib/autobricks/$library"
cmp "$owner/bm-kpqc" "$pkg/bm-kpqc"
cmp DEPENDENCIES.md "$pkg/DEPENDENCIES.md"
for link in autobricks-kpqc.so usr/lib/libautobricks_kpqc.so; do
    [ -L "$pkg/$link" ]
    [ "$(realpath "$pkg/$link")" = "$pkg/usr/lib/autobricks/$library" ]
done

# Exercise the documented manual installation under an empty alternate root.
dest=$work/installed/usr
install -d "$dest/bin/autobricks" "$dest/lib/autobricks"
install -m 0755 "$pkg/bm-kpqc" "$dest/bin/autobricks/"
install -m 0644 "$pkg/usr/lib/autobricks/$library" "$dest/lib/autobricks/"
ln -s "autobricks/$library" "$dest/lib/autobricks-kpqc.so"
ln -s "autobricks/$library" "$dest/lib/libautobricks_kpqc.so"
check_binary()
{
    expected="Autobricks KpqC Benchmark $version (C) 2026 Autobricks, Co."
    [ "$("$1" --version)" = "$expected" ]
    "$1" --help > "$work/help"
    [ "$(head -n 1 "$work/help")" = "$expected" ]
    for section in Usage "Global options" Examples; do
        grep -Fx "$section" "$work/help" >/dev/null
    done
    "$1" --provider-path "$2" --samples 3 > "$work/smoke"
    [ "$(grep -c '^functional ' "$work/smoke")" = 16 ]
    [ "$(tail -1 "$work/smoke")" = result=PASS ]
}
check_runtime()
{
    export OPENSSL_DIR="$1" OPENSSL_LIBDIR="$2" LD_LIBRARY_PATH="$2"
    out=$work/$3
    mkdir "$out"
    ln -s "$pkg" "$out/providers"
    scripts/provider-boundary.sh "$1" "$2" "$pkg"
    check_binary "$pkg/bm-kpqc" "$pkg"
    check_binary "$dest/bin/autobricks/bm-kpqc" "$dest/lib"
    echo "[TC-046][PASS] runtime=$3 profiles=16 archive=PASS installed=PASS"
    cc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror \
        -DAUTOBRICKS_KPQC_VERSION="$version" -I"$1/include" -Isrc/native \
        src/test/persistence.c -L"$2" -lcrypto -ldl -pthread -o "$out/persistence"
    timeout 300 "$out/persistence" "$pkg"
    python3 scripts/x509.py "$1/bin/openssl" "$pkg"
    sh scripts/native-tests.sh "$out" "" --mtls-only
}
check_runtime "$prefix35" "$lib35" 3.5.10
check_runtime "$prefix36" "$lib36" 3.6.5
python3 scripts/mtls.py --production-only "$prefix35/bin/openssl" \
    "$work/3.5.10" "$lib35" 3.5.10 "$work/3.6.5" "$lib36" 3.6.5
rm "$dest/lib/autobricks-kpqc.so" "$dest/lib/libautobricks_kpqc.so" \
    "$dest/bin/autobricks/bm-kpqc" "$dest/lib/autobricks/$library"
rmdir "$dest/bin/autobricks" "$dest/lib/autobricks" "$dest/bin" "$dest/lib" \
    "$dest" "$work/installed"
echo "[TC-046][RESULT] PASS install=PASS remove=PASS"
