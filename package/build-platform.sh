#!/bin/sh
# Compile unsigned integration inputs inside the target Ubuntu build image.
set -eu
cd "$(dirname "$0")/.."
[ "$#" = 1 ] || exit 2
: "${OPENSSL_DIR:?Set OPENSSL_DIR to the target OpenSSL prefix}"
: "${CARGO_TARGET_DIR:?Set CARGO_TARGET_DIR to a private scratch directory}"
: "${CARGO_HOME:?Set CARGO_HOME to an offline Cargo home}"
version=$(cat VERSION)
platform=$1
out="bin/${platform%-*}/${platform##*-}"
lib="${OPENSSL_LIBDIR:-$OPENSSL_DIR/lib}"
export OPENSSL_LIBDIR="$lib"
cc=gcc
module="libautobricks_kpqc_$version.so"
bench=bm-kpqc
source=libautobricks_kpqc.so
set --
case "$platform" in
    ubuntu-22.04-amd64|ubuntu-24.04-amd64)
        release="$CARGO_TARGET_DIR/release" ;;
    ubuntu-22.04-arm64|ubuntu-24.04-arm64)
        cc=aarch64-linux-gnu-gcc
        export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER="$cc"
        set -- --target aarch64-unknown-linux-gnu
        release="$CARGO_TARGET_DIR/$2/release" ;;
    windows-x86_64)
        cc=x86_64-w64-mingw32-gcc
        export CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER="$cc"
        export CARGO_TARGET_X86_64_PC_WINDOWS_GNU_RUSTFLAGS="-C link-arg=-Wl,--no-insert-timestamp"
        set -- --target x86_64-pc-windows-gnu
        release="$CARGO_TARGET_DIR/$2/release"
        module=autobricks-kpqc.dll
        source=autobricks_kpqc.dll
        bench=bm-kpqc.exe ;;
    *) exit 2 ;;
esac
cargo build --offline --release --locked --no-default-features "$@"
mkdir -p "$out"
install -m 0644 "$release/$source" "$out/$module"
set -- -ldl -pthread
if [ "$platform" = windows-x86_64 ]; then
    # MinGW's CRT does not support line-buffered output.
    printf '#include <stdio.h>\n#undef _IOLBF\n#define _IOLBF _IONBF\n' > "$CARGO_TARGET_DIR/buffering.h"
    set -- -include "$CARGO_TARGET_DIR/buffering.h" -Wl,--no-insert-timestamp -static-libgcc -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
fi
"$cc" -std=c11 -D_POSIX_C_SOURCE=200809L -DAUTOBRICKS_KPQC_VERSION="$version" \
    -I"$OPENSSL_DIR/include" benchmark/bm_kpqc.c -L"$lib" -lcrypto "$@" -o "$out/$bench"
sha256sum "$out/$module" "$out/$bench"
