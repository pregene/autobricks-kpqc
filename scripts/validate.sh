#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
openssl_prefix=

while [ "$#" -gt 0 ]; do
    case "$1" in
        --openssl-prefix)
            [ "$#" -ge 2 ] || exit 2
            openssl_prefix=$2
            shift 2
            ;;
        *)
            echo "ERROR [KPQC-BM:9209] reason=ARGUMENT_INVALID" >&2
            exit 2
            ;;
    esac
done

if [ -z "$openssl_prefix" ] || [ ! -x "$openssl_prefix/bin/openssl" ] || \
    [ ! -f "$openssl_prefix/include/openssl/opensslv.h" ]; then
    echo "ERROR [KPQC-BM:9201] reason=OPENSSL_PREFIX_INVALID" >&2
    exit 2
fi

openssl_version=$(
    LD_LIBRARY_PATH="$openssl_prefix/lib" \
        "$openssl_prefix/bin/openssl" version
)
case "$openssl_version" in
    "OpenSSL 3.5."*) ;;
    *)
        echo "ERROR [KPQC-BM:9201] reason=OPENSSL_VERSION_UNSUPPORTED" >&2
        exit 2
        ;;
esac

cd "$project_dir"
echo "============================================================"
echo "TEST CATEGORY: UNIT TESTS"
echo "TC-002 native adapters and entropy failure"
echo "============================================================"

run_unit_test()
{
    test_name=$1
    purpose=$2
    echo "[UNIT][START] $test_name"
    echo "[UNIT][PURPOSE] $purpose"
    OPENSSL_DIR="$openssl_prefix" cargo test "$test_name" -- \
        --exact --nocapture --test-threads=1
    echo "[UNIT][RESULT] PASS $test_name"
}

run_unit_test \
    native::tests::signature_profiles_sign_verify_and_reject_tampering \
    "signature generation, verification and tamper rejection"
run_unit_test \
    native::tests::kem_profiles_agree_and_reject_bad_lengths \
    "KEM shared-secret agreement and malformed-length rejection"
run_unit_test \
    native::tests::entropy_failure_is_propagated \
    "entropy failure propagation without partial success"
echo "[UNIT][CATEGORY RESULT] PASS tests=3 failed=0"

echo "============================================================"
echo "TEST CATEGORY: PROVIDER BUILD AND DISCOVERY"
echo "TC-003 provider build, loading and discovery"
echo "============================================================"
OPENSSL_DIR="$openssl_prefix" cargo build --release

mkdir -p bin/providers
cp bin/cargo/release/libautobricks_kpqc.so \
    bin/providers/autobricks-kpqc.so

cc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror \
    -I"$openssl_prefix/include" benchmark/bm_kpqc.c \
    -L"$openssl_prefix/lib" -lcrypto -ldl -pthread -o bin/bm-kpqc

scripts/panic-gate.sh --openssl-prefix "$openssl_prefix"

LD_LIBRARY_PATH="$openssl_prefix/lib" bin/bm-kpqc --version
LD_LIBRARY_PATH="$openssl_prefix/lib" bin/bm-kpqc --help >/dev/null
LD_LIBRARY_PATH="$openssl_prefix/lib" \
    "$openssl_prefix/bin/openssl" list -providers \
    -provider-path "$project_dir/bin/providers" \
    -provider default -provider autobricks-kpqc
LD_LIBRARY_PATH="$openssl_prefix/lib" \
    "$openssl_prefix/bin/openssl" list -key-managers \
    -provider-path "$project_dir/bin/providers" \
    -provider default -provider autobricks-kpqc >/dev/null

algorithm_list=$(
    LD_LIBRARY_PATH="$openssl_prefix/lib" \
        "$openssl_prefix/bin/openssl" list -key-managers \
        -provider-path "$project_dir/bin/providers" \
        -provider default -provider autobricks-kpqc
)
for profile in \
    AIMer-128f AIMer-128s AIMer-192f AIMer-192s AIMer-256f AIMer-256s \
    HAETAE-2 HAETAE-3 HAETAE-5 \
    NTRUplus-768 NTRUplus-864 NTRUplus-1152 \
    SMAUG-T-1 SMAUG-T-3 SMAUG-T-5 SMAUG-T-T
do
    printf '%s\n' "$algorithm_list" | grep -F "$profile" >/dev/null || {
        echo "ERROR [KPQC-BM:9210] reason=PROFILE_MISSING profile=$profile" >&2
        exit 1
    }
done

missing_provider_dir=$(mktemp -d)
trap 'rm -rf "$missing_provider_dir"' EXIT HUP INT TERM
if LD_LIBRARY_PATH="$openssl_prefix/lib" \
    bin/bm-kpqc --provider-path "$missing_provider_dir" --samples 1 \
    >/dev/null 2>&1; then
    echo "ERROR [KPQC-BM:9202] reason=ABSENT_PROVIDER_ACCEPTED" >&2
    exit 1
fi

echo "============================================================"
echo "TEST CATEGORY: CLI FAILURE PATHS"
echo "TC-010 provider and CLI failure paths"
echo "============================================================"
for invalid_arguments in \
    "--samples 1" \
    "--provider-path $project_dir/bin/providers --samples 0" \
    "--provider-path $project_dir/bin/providers --unknown"
do
    if LD_LIBRARY_PATH="$openssl_prefix/lib" bin/bm-kpqc $invalid_arguments \
        >/dev/null 2>&1; then
        echo "ERROR [KPQC-BM:9209] reason=INVALID_ARGUMENT_ACCEPTED" >&2
        exit 1
    fi
done

echo "============================================================"
echo "TEST CATEGORY: EVP FUNCTIONAL AND TIMING"
echo "TC-004 through TC-009 and TC-011"
echo "============================================================"
LD_LIBRARY_PATH="$openssl_prefix/lib" \
    bin/bm-kpqc --provider-path "$project_dir/bin/providers" --samples 3
