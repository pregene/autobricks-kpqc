#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

cd "$project_dir"
python3 scripts/verify-vendor.py
echo "============================================================"
echo "TEST CATEGORY: UPSTREAM KNOWN-ANSWER TESTS"
echo "TC-014 provenance inventory and TC-015 vector agreement"
echo "============================================================"

check_vector()
{
    profile=$1
    expected=$2
    actual=$3
    expected_count=$(grep -c '^count = ' "$expected")
    actual_count=$(grep -c '^count = ' "$actual")
    [ "$expected_count" -gt 0 ]
    [ "$actual_count" -eq "$expected_count" ]
    cmp -s "$expected" "$actual"
    digest=$(sha256sum "$expected" | cut -d ' ' -f 1)
    echo "[KAT][PASS] profile=$profile cases=$actual_count sha256=$digest"
}

echo "[KAT][START] AIMer profiles=6"
aimer_root=$project_dir/vendor/aimer/Reference_Implementation
for profile in 128f 128s 192f 192s 256f 256s
do
    profile_dir=$work_dir/aimer-$profile
    mkdir -p "$profile_dir"
    case "$profile" in
        128*) field=field128.c ;;
        192*) field=field192.c ;;
        256*) field=field256.c ;;
    esac
    cc -std=c11 -O2 -Wall -Wextra -Werror -DPARAMS="$profile" \
        -I"$aimer_root" \
        "$aimer_root/test/PQCgenKAT_sign.c" \
        "$aimer_root/aim3.c" "$aimer_root/field_common.c" \
        "$aimer_root/$field" "$aimer_root/hash.c" "$aimer_root/sign.c" \
        "$aimer_root/tree.c" "$aimer_root/common/aes.c" \
        "$aimer_root/common/fips202.c" "$aimer_root/common/rng.c" \
        -o "$profile_dir/kat"
    (cd "$profile_dir" && ./kat >/dev/null)
    expected=$(find "vendor/aimer/KAT/aimer-$profile" -name '*.rsp' -type f)
    actual=$(find "$profile_dir" -name '*.rsp' -type f)
    check_vector "AIMer-$profile" "$expected" "$actual"
done

echo "[KAT][START] HAETAE profiles=3"
haetae_build=$work_dir/haetae-build
cmake -S vendor/haetae/reference_implementation -B "$haetae_build" \
    -DCMAKE_BUILD_TYPE=Release -DHAETAE_BUILD_TEST=OFF >/dev/null
cmake --build "$haetae_build" --target haetae-mode2-kat haetae-mode3-kat \
    haetae-mode5-kat -j4 >/dev/null
for profile in 2 3 5
do
    profile_dir=$work_dir/haetae-$profile
    mkdir -p "$profile_dir"
    (cd "$profile_dir" && "$haetae_build/bin/haetae-mode$profile-kat" >/dev/null)
    check_vector "HAETAE-$profile" \
        "vendor/haetae/kat/PQCsignKAT_haetae_mode$profile.rsp" \
        "$profile_dir/PQCsignKAT_haetae_mode$profile.rsp"
done

echo "[KAT][START] NTRU+ profiles=3"
for profile in 768 864 1152
do
    root=$project_dir/vendor/ntruplus/NTRU+$profile
    profile_dir=$work_dir/ntruplus-$profile
    mkdir -p "$profile_dir"
    cc -std=c11 -O2 -Wall -Wextra -Werror -I"$root" \
        "$root/kat/PQCgenKAT_kem.c" "$root/kat/aes.c" "$root/kat/rng.c" \
        "$root/kem.c" "$root/poly.c" "$root/ntt.c" "$root/symmetric.c" \
        "$root/fips202/fips202.c" -o "$profile_dir/kat"
    (cd "$profile_dir" && ./kat >/dev/null)
    expected=$(find "vendor/ntruplus/KAT/NTRU+$profile" -name '*.rsp' -type f)
    actual=$(find "$profile_dir" -name '*.rsp' -type f)
    check_vector "NTRUplus-$profile" "$expected" "$actual"
done

echo "[KAT][START] SMAUG-T profiles=4"
smaug_build=$work_dir/smaug-build
cmake -S vendor/smaug-t/reference_implementation -B "$smaug_build" \
    -DCMAKE_BUILD_TYPE=Release -DSMAUGT_BUILD_TEST=OFF >/dev/null
cmake --build "$smaug_build" --target smaugt-mode1-kat smaugt-mode3-kat \
    smaugt-mode5-kat smaugt-modet-kat -j4 >/dev/null
for profile in 1 3 5 t
do
    profile_dir=$work_dir/smaug-$profile
    mkdir -p "$profile_dir"
    (cd "$profile_dir" && "$smaug_build/bin/smaugt-mode$profile-kat" >/dev/null)
    check_vector "SMAUG-T-$(printf '%s' "$profile" | tr t T)" \
        "vendor/smaug-t/kat/PQCkemKAT_smaugt_mode$profile.rsp" \
        "$profile_dir/PQCkemKAT_smaugt_mode$profile.rsp"
done

echo "[KAT][RESULT] PASS profiles=16 mismatches=0"
