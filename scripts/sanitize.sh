#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
openssl_prefix=${OPENSSL_PREFIX:-}
openssl_libdir=${OPENSSL_LIBDIR:-}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --openssl-prefix) openssl_prefix=$2; shift 2 ;;
        --openssl-libdir) openssl_libdir=$2; shift 2 ;;
        *) exit 2 ;;
    esac
done

[ -n "$openssl_prefix" ] || exit 2
if [ -z "$openssl_libdir" ]; then
    if [ -f "$openssl_prefix/lib64/libcrypto.so" ]; then
        openssl_libdir=$openssl_prefix/lib64
    else
        openssl_libdir=$openssl_prefix/lib
    fi
fi

cd "$project_dir"
version=$(cat VERSION)
CFLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
RUSTFLAGS='-C link-arg=-fsanitize=address -C link-arg=-fsanitize=undefined' \
CARGO_TARGET_DIR=bin/cargo-sanitize OPENSSL_DIR="$openssl_prefix" \
OPENSSL_LIBDIR="$openssl_libdir" LD_LIBRARY_PATH="$openssl_libdir" cargo build
mkdir -p bin/providers-sanitize
cp bin/cargo-sanitize/debug/libautobricks_kpqc.so \
    bin/providers-sanitize/autobricks-kpqc.so
cc -std=c11 -D_POSIX_C_SOURCE=200809L \
    -DAUTOBRICKS_KPQC_VERSION="$version" -Wall -Wextra -Werror \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I"$openssl_prefix/include" benchmark/bm_kpqc.c \
    -L"$openssl_libdir" -lcrypto -ldl -pthread -o bin/bm-kpqc-sanitize
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
LD_LIBRARY_PATH="$openssl_libdir" bin/bm-kpqc-sanitize \
    --provider-path "$project_dir/bin/providers-sanitize" --samples 1
