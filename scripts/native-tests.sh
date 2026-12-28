#!/bin/sh
set -eu
# Called after Cargo has built both the module and its adapter archive.
out=$1
archive=$2
version=$(cat VERSION)
export LD_LIBRARY_PATH="$OPENSSL_LIBDIR"
compile_test()
{
    name=$1
    shift
    # SAN_FLAGS contains compiler/linker options from sanitize.sh.
    cc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror \
        -DAUTOBRICKS_KPQC_VERSION="$version" -I"$OPENSSL_DIR/include" \
        -Isrc/native ${SAN_FLAGS:-} "src/test/$name.c" "$@" \
        -L"$OPENSSL_LIBDIR" -lcrypto -ldl -pthread -o "$out/$name"
}

if [ "${3:-}" = "--mtls-only" ]; then
    compile_test mtls -lssl
    exit 0
fi

if [ "${3:-}" != "--compat-only" ]; then
    echo "TEST CATEGORY: TC-030 SHARED PROVIDER THREADS"
    compile_test thread_kpqc
    timeout 130 "$out/thread_kpqc" "$out/providers"
    if [ "${3:-}" = "--tsan" ]; then
        echo "[TC-031][PASS] thread sanitizer"
        exit 0
    fi
    # Sanitizer allocators change footprint and glibc accounting.
    if [ -z "${SAN_FLAGS:-}" ]; then
        echo "TEST CATEGORY: TC-055 STEADY-STATE MEMORY USE"
        compile_test memory_usage
        timeout 340 "$out/memory_usage" "$out/providers"
    fi
    echo "TEST CATEGORY: TC-059 STREAMING SIGNATURE CALLBACKS"
    compile_test stream "$archive"
    python3 package/seal-module.py "$out/stream"
    timeout 120 "$out/stream"
    echo "TEST CATEGORY: TC-018 TC-021 TC-028 TC-054 KEY VALIDATION, RECOVERY AND ERASURE"
    compile_test key_validation "$archive"
    python3 package/seal-module.py "$out/key_validation"
    timeout 340 "$out/key_validation" "$out/providers"
fi
echo "TEST CATEGORY: TC-034 TC-035 TC-036 KEY STORAGE AND RESTORATION"
compile_test persistence
timeout 300 "$out/persistence" "$out/providers"
if [ "${3:-}" != "--compat-only" ]; then
    echo "TEST CATEGORY: TC-029 ADAPTER KNOWN-ANSWER TESTS"
    common=vendor/aimer/Reference_Implementation/common
    compile_test adapter_kat -I"$common" "$common/rng.c" "$common/aes.c" "$archive"
    python3 package/seal-module.py "$out/adapter_kat"
    timeout 900 "$out/adapter_kat"
fi
compile_test process_kpqc
compile_test certified_kem
if [ "${KPQC_TLS_TESTS:-yes}" = yes ]; then
    compile_test mtls -lssl
fi
