#!/bin/sh
set -eu

provider_path=${1:-}
openssl_libdir=${OPENSSL_LIBDIR:-}
[ -n "$provider_path" ] && [ -n "$openssl_libdir" ] || {
    echo "usage: OPENSSL_LIBDIR=<dir> scripts/concurrency.sh <provider-path>" >&2
    exit 2
}

echo "============================================================"
echo "TEST CATEGORY: CONCURRENT EVP OPERATIONS"
echo "TC-022 independent contexts at 2, 4, 8, 16 and 32 workers"
echo "============================================================"

for workers in 2 4 8 16 32
do
    pids=
    index=0
    while [ "$index" -lt "$workers" ]
    do
        LD_LIBRARY_PATH="$openssl_libdir" \
            bin/bm-kpqc --provider-path "$provider_path" --samples 1 \
            >/dev/null 2>&1 &
        pids="$pids $!"
        index=$((index + 1))
    done
    for process in $pids
    do
        wait "$process"
    done
    echo "[CONCURRENCY][PASS] workers=$workers profiles_per_worker=16"
done

echo "[CONCURRENCY][RESULT] PASS max_workers=32"
