#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
openssl_prefix=${OPENSSL_PREFIX:-}
openssl_libdir=${OPENSSL_LIBDIR:-}

mode=address,undefined
option=
while [ "$#" -gt 0 ]; do
    case "$1" in
        --openssl-prefix) openssl_prefix=$2; shift 2 ;;
        --openssl-libdir) openssl_libdir=$2; shift 2 ;;
        --tsan) [ -z "$option" ] || exit 2; mode=thread; option=--tsan; shift ;;
        --rust) [ -z "$option" ] || exit 2; mode=rust-asan; option=--rust; shift ;;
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
export OPENSSL_DIR="$openssl_prefix" OPENSSL_LIBDIR="$openssl_libdir"
export LD_LIBRARY_PATH="$openssl_libdir"
runtime=$("$openssl_prefix/bin/openssl" version | cut -d' ' -f2)
out="$project_dir/bin/$runtime/$mode"
export CARGO_TARGET_DIR="$out/cargo"
if [ "$option" = "--rust" ]; then
    exec python3 scripts/rust-asan.py
fi
export CFLAGS="-fsanitize=$mode -fno-omit-frame-pointer"
export RUSTFLAGS="-C link-arg=-fsanitize=$mode"
export SAN_FLAGS="$CFLAGS -no-pie"
export ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 TSAN_OPTIONS=halt_on_error=1
echo "TEST CATEGORY: TC-023 TC-031 SANITIZERS mode=$mode runtime=$runtime"
cargo build --locked --no-default-features
mkdir -p "$out/providers"
cp "$CARGO_TARGET_DIR/debug/libautobricks_kpqc.so" "$out/providers/autobricks-kpqc.so"
sh scripts/native-tests.sh "$out" "$CARGO_TARGET_DIR/debug/libautobricks_kpqc.rlib" "$option"
[ "$mode" != thread ] || exit 0
cc -std=c11 -D_POSIX_C_SOURCE=200809L \
    -DAUTOBRICKS_KPQC_VERSION="$version" -Wall -Wextra -Werror \
    $SAN_FLAGS -I"$openssl_prefix/include" benchmark/bm_kpqc.c \
    -L"$openssl_libdir" -lcrypto -ldl -pthread -o "$out/bm-kpqc"
"$out/bm-kpqc" --provider-path "$out/providers" --samples 1
python3 scripts/matrix.py "$out" "$openssl_libdir" "$runtime"
