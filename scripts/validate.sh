#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
building_peer=${KPQC_BUILDING_PEER:-}
unset KPQC_BUILDING_PEER
peer=
peer_libdir=
exhaustive=
mtls_only=
compat_only=
openssl_prefix=
openssl_libdir=${OPENSSL_LIBDIR:-}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --peer-prefix) peer=$2; shift 2 ;;
        --peer-libdir) peer_libdir=$2; shift 2 ;;
        --compat-only) compat_only=--compat-only; shift ;;
        --mtls-only) mtls_only=--mtls-only; shift ;;
        --exhaustive) exhaustive=--exhaustive; shift ;;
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

if [ -z "$openssl_prefix" ] || [ ! -x "$openssl_prefix/bin/openssl" ] || \
    [ ! -f "$openssl_prefix/include/openssl/opensslv.h" ]; then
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
if [ ! -f "$openssl_libdir/libcrypto.so" ]; then
    echo "ERROR [KPQC-BM:9201] reason=OPENSSL_LIBDIR_INVALID" >&2
    exit 2
fi

openssl_version=$(
    LD_LIBRARY_PATH="$openssl_libdir" \
        "$openssl_prefix/bin/openssl" version
)
case "$openssl_version" in
    "OpenSSL 3.0."* | "OpenSSL 3.1."*)
        tls=no
        if [ -n "$mtls_only" ]; then
            echo "ERROR [KPQC-BM:9201] reason=TLS_REQUIRES_OPENSSL_3_2" >&2
            exit 2
        fi ;;
    "OpenSSL 3."[234]"."*)
        tls=yes
        if [ ! -f "${KPQC_PQC_MODULE:-}" ]; then
            echo "ERROR [KPQC-BM:9201] reason=KPQC_PQC_MODULE_REQUIRED" >&2
            exit 2
        fi
        KPQC_PQC_MODULE=$(realpath "$KPQC_PQC_MODULE")
        export KPQC_PQC_MODULE ;;
    "OpenSSL 3.5."* | "OpenSSL 3.6."*) tls=yes ;;
    *)
        echo "ERROR [KPQC-BM:9201] reason=OPENSSL_VERSION_UNSUPPORTED" >&2
        exit 2
        ;;
esac

if [ -n "$compat_only" ] && [ -n "$mtls_only" ]; then
    echo "ERROR [KPQC-BM:9209] reason=ARGUMENT_INVALID" >&2
    exit 2
fi
openssl_prefix=$(realpath "$openssl_prefix")
openssl_libdir=$(realpath "$openssl_libdir")
cd "$project_dir"
runtime=$(printf '%s\n' "$openssl_version" | cut -d' ' -f2)
out="$project_dir/bin/$runtime/release"
if [ -n "$peer" ]; then
    if [ -z "$peer_libdir" ]; then
        peer_libdir="$peer/lib"
        if [ -f "$peer/lib64/libcrypto.so" ]; then
            peer_libdir="$peer/lib64"
        fi
    fi
    peer_version=$(LD_LIBRARY_PATH="$peer_libdir" "$peer/bin/openssl" version | cut -d' ' -f2)
    KPQC_BUILDING_PEER=1 scripts/validate.sh --openssl-prefix "$peer" \
        --openssl-libdir "$peer_libdir" $mtls_only $compat_only
fi
export KPQC_TLS_TESTS="$tls"
export OPENSSL_DIR="$openssl_prefix" OPENSSL_LIBDIR="$openssl_libdir"
export CARGO_TARGET_DIR="$out/cargo"
echo "TEST CATEGORY: TC-001 TC-013 BUILD ENVIRONMENT"
LD_LIBRARY_PATH="$openssl_libdir" "$openssl_prefix/bin/openssl" version -a
cc --version | head -n1
rustc --version
build_release()
{
    echo "============================================================"
    echo "TEST CATEGORY: PROVIDER BUILD AND DISCOVERY"
    echo "TC-003 provider build, loading and discovery"
    echo "============================================================"
    OPENSSL_DIR="$openssl_prefix" OPENSSL_LIBDIR="$openssl_libdir" \
        LD_LIBRARY_PATH="$openssl_libdir" cargo build --release --locked --no-default-features

    mkdir -p bin/providers "$out/providers"
    cp "$CARGO_TARGET_DIR/release/libautobricks_kpqc.so" "$out/providers/autobricks-kpqc.so"
    sha256sum "$out/providers/autobricks-kpqc.so"

    version=$(cat VERSION)
    cc -std=c11 -D_POSIX_C_SOURCE=200809L \
        -DAUTOBRICKS_KPQC_VERSION="$version" -Wall -Wextra -Werror \
        -I"$openssl_prefix/include" benchmark/bm_kpqc.c \
        -L"$openssl_libdir" -lcrypto -ldl -pthread -o "$out/bm-kpqc"
}

build_test_provider()
{
    if [ "$tls" = no ]; then
        scripts/provider-boundary.sh "$openssl_prefix" "$openssl_libdir" "$out/providers"
    else
        build_tls_fixture
    fi
    if [ -z "$compat_only" ]; then
        cp "$out/providers/autobricks-kpqc.so" bin/providers/
        cp "$out/bm-kpqc" bin/bm-kpqc
    fi
}

build_tls_fixture()
{
    test_out="$project_dir/bin/$runtime/test-mtls"
    echo "TEST CATEGORY: TC-045 SEPARATE TEST PROVIDER BUILD"
    CARGO_TARGET_DIR="$test_out/cargo" LD_LIBRARY_PATH="$openssl_libdir" \
        cargo build --release --locked --no-default-features --features test-mtls
    mkdir -p "$test_out/providers"
    cp "$test_out/cargo/release/libautobricks_kpqc.so" \
        "$test_out/providers/autobricks-kpqc.so"
    scripts/provider-boundary.sh "$openssl_prefix" "$openssl_libdir" \
        "$out/providers" "$test_out/providers"
}

run_mtls()
{
    if [ "$building_peer" = 1 ]; then
        return 0
    fi
    case "$tls:${peer_version:-}" in
        no:*|yes:3.[01].*)
            echo "[TC-057] TLS excluded for OpenSSL 3.0 and 3.1"
            return 0 ;;
    esac
    # Issue the shared ML-DSA credentials with the older provider when paired
    # with native OpenSSL. Both endpoints can read its expanded key encoding.
    case "$runtime:${peer_version:-}" in
        3.[56].*:3.[234].*)
            python3 scripts/mtls.py "$peer/bin/openssl" \
                "$project_dir/bin/$peer_version/release" "$peer_libdir" "$peer_version" \
                "$out" "$openssl_libdir" "$runtime"
            return ;;
    esac
    set -- "$out" "$openssl_libdir" "$runtime"
    if [ -n "$peer" ]; then
        set -- "$@" "$project_dir/bin/$peer_version/release" "$peer_libdir" "$peer_version"
    fi
    python3 scripts/mtls.py "$openssl_prefix/bin/openssl" "$@"
}

if [ -n "$mtls_only" ]; then
    build_release
    build_test_provider
    sh scripts/native-tests.sh "$out" "" --mtls-only
    run_mtls
    exit 0
fi

if [ -z "$compat_only" ]; then
    scripts/kat.sh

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
        if ! OPENSSL_DIR="$openssl_prefix" OPENSSL_LIBDIR="$openssl_libdir" \
            LD_LIBRARY_PATH="$openssl_libdir" cargo test --locked --no-default-features -- --list | \
            grep -F "$test_name: test" >/dev/null; then
            echo "ERROR [KPQC-BM:9210] reason=UNIT_TEST_MISSING test=$test_name" >&2
            exit 1
        fi
        OPENSSL_DIR="$openssl_prefix" OPENSSL_LIBDIR="$openssl_libdir" \
            LD_LIBRARY_PATH="$openssl_libdir" cargo test --locked --no-default-features "$test_name" -- \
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
    run_unit_test \
        native::key_release::private_keys_are_erased_before_deallocation \
        "TC-054 private key erasure at the Rust allocator boundary"
    echo "[UNIT][CATEGORY RESULT] PASS tests=4 failed=0"
fi
build_release
build_test_provider
LD_LIBRARY_PATH="$openssl_libdir" python3 scripts/provider-post.py \
    "$openssl_prefix/bin/openssl" "$out/providers/autobricks-kpqc.so" \
    "$CARGO_TARGET_DIR/release/libautobricks_kpqc.rlib"
sh scripts/native-tests.sh "$out" "$CARGO_TARGET_DIR/release/libautobricks_kpqc.rlib" $compat_only

if [ -z "$compat_only" ]; then
    OPENSSL_LIBDIR="$openssl_libdir" scripts/panic-gate.sh \
        --openssl-prefix "$openssl_prefix" --openssl-libdir "$openssl_libdir"
fi

echo "============================================================"
echo "TEST CATEGORY: INDEPENDENT PROCESS EXCHANGE"
echo "TC-019 signature profiles and TC-020 KEM profiles"
echo "============================================================"
if [ -n "$peer" ]; then
    echo "TEST CATEGORY: TC-032 TC-033 OPENSSL RUNTIME MATRIX"
    python3 scripts/matrix.py $exhaustive "$out" "$openssl_libdir" "$runtime" \
        "$project_dir/bin/$peer_version/release" "$peer_libdir" "$peer_version"
else
    python3 scripts/matrix.py $exhaustive "$out" "$openssl_libdir" "$runtime"
fi

echo "============================================================"
echo "TEST CATEGORY: CERTIFICATE, RSA-OAEP AND KEY ISSUANCE"
echo "TC-025 through TC-027"
echo "============================================================"
scripts/identity-integration.sh --openssl-prefix "$openssl_prefix" \
    --openssl-libdir "$openssl_libdir"

LD_LIBRARY_PATH="$openssl_libdir" python3 scripts/x509.py \
    "$openssl_prefix/bin/openssl" "$out/providers"
if [ -n "$peer" ]; then
    echo "TEST CATEGORY: TC-037 TC-038 TC-039 TC-040 CROSS-RUNTIME CERTIFICATES"
    peer_modules="$project_dir/bin/$peer_version/release/providers"
    LD_LIBRARY_PATH="$openssl_libdir" python3 scripts/x509.py \
        "$openssl_prefix/bin/openssl" "$out/providers" \
        --reader "$peer/bin/openssl" "$peer_modules" "$peer_libdir"
    LD_LIBRARY_PATH="$peer_libdir" python3 scripts/x509.py \
        "$peer/bin/openssl" "$peer_modules" \
        --reader "$openssl_prefix/bin/openssl" "$out/providers" "$openssl_libdir"
fi
run_mtls

if [ -n "$compat_only" ]; then
    LD_LIBRARY_PATH="$openssl_libdir" "$out/bm-kpqc" --provider-path "$out/providers" --samples 1
    echo "[TC-057][RESULT] PASS runtime=$runtime"
    exit 0
fi
OPENSSL_LIBDIR="$openssl_libdir" \
    timeout 180 scripts/concurrency.sh "$project_dir/bin/providers"

LD_LIBRARY_PATH="$openssl_libdir" bin/bm-kpqc --version
LD_LIBRARY_PATH="$openssl_libdir" bin/bm-kpqc --help >/dev/null
LD_LIBRARY_PATH="$openssl_libdir" \
    "$openssl_prefix/bin/openssl" list -providers \
    -provider-path "$project_dir/bin/providers" \
    -provider default -provider autobricks-kpqc
LD_LIBRARY_PATH="$openssl_libdir" \
    "$openssl_prefix/bin/openssl" list -key-managers \
    -provider-path "$project_dir/bin/providers" \
    -provider default -provider autobricks-kpqc >/dev/null

algorithm_list=$(
    LD_LIBRARY_PATH="$openssl_libdir" \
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
if LD_LIBRARY_PATH="$openssl_libdir" \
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
    if LD_LIBRARY_PATH="$openssl_libdir" bin/bm-kpqc $invalid_arguments \
        >/dev/null 2>&1; then
        echo "ERROR [KPQC-BM:9209] reason=INVALID_ARGUMENT_ACCEPTED" >&2
        exit 1
    fi
done

echo "============================================================"
echo "TEST CATEGORY: EVP FUNCTIONAL AND TIMING"
echo "TC-004 through TC-009 and TC-011"
echo "============================================================"
LD_LIBRARY_PATH="$openssl_libdir" \
    bin/bm-kpqc --provider-path "$project_dir/bin/providers" --samples 3
