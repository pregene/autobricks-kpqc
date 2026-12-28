#!/bin/sh
# Build one unsigned integration target from the working tree without a network.
set -eu
[ "$#" = 3 ] || {
    echo "Usage: $0 PLATFORM BUILD_IMAGE OPENSSL_PREFIX" >&2
    exit 2
}
cd "$(dirname "$0")/.."
target=$1
case "$target" in
    ubuntu-22.04-amd64|ubuntu-22.04-arm64|ubuntu-24.04-amd64|ubuntu-24.04-arm64|windows-x86_64) ;;
    *) exit 2 ;;
esac
prefix=$(realpath "$3")
test -f "$prefix/include/openssl/opensslv.h"
test -d "$prefix/lib"
python3 package/build-archive.py --check-version
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
mkdir "$work/source" "$work/home"
# These compiler images have no Python. Seal on the build host after linking.
cp -R Cargo.toml Cargo.lock VERSION build.rs benchmark vendor src package "$work/source/"
cargo vendor --offline --locked "$work/deps" > "$work/cargo-config"
sed "s|$work/deps|/w/deps|" "$work/cargo-config" > "$work/home/config.toml"
docker run --rm --network none --user "$(id -u):$(id -g)" \
    -v "$work:/w" -v "$(rustc --print sysroot):/rust:ro" -v "$prefix:/openssl:ro" \
    -w /w/source -e OPENSSL_DIR=/openssl -e CARGO_HOME=/w/home \
    -e CARGO_BUILD_JOBS=4 -e CARGO_TARGET_DIR=/w/target "$2" \
    sh -ec 'export PATH=/rust/bin:$PATH; exec package/build-platform.sh "$1"' sh "$target"
dest="bin/${target%-*}/${target##*-}"
module="libautobricks_kpqc_$(cat VERSION).so"
if [ "$target" = windows-x86_64 ]; then
    module=autobricks-kpqc.dll
fi
python3 package/seal-module.py "$work/source/$dest/$module"
mkdir -p "$dest"
cp -p "$work/source/$dest/"* "$dest/"
if [ "$target" = ubuntu-22.04-amd64 ]; then
    (cd bin && sha256sum ubuntu-22.04/amd64/bm-kpqc \
        "ubuntu-22.04/amd64/libautobricks_kpqc_$(cat ../VERSION).so" > SHA256SUMS)
fi
