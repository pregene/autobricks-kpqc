#!/bin/sh
# TC-052 exercises the detached signature protocol with disposable identities.
set -eu
[ "$#" = 2 ] || exit 2
openssl=$1
archive=$2
umask 077
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
script=$(dirname "$0")/../package/release-signature.py
for id in signer other; do
    "$openssl" genpkey -algorithm EC -pkeyopt group:P-256 -out "$work/$id.key"
    "$openssl" pkey -in "$work/$id.key" -pubout -out "$work/$id.pub"
done
sig=$work/delivery.sig
python3 "$script" sign "$archive" "$sig" "$work/signer.key" --openssl "$openssl" > "$work/inventory"
verify() {
    python3 "$script" verify "$1" "$2" "$3" --openssl "$openssl"
}
verify "$archive" "$sig" "$work/signer.pub"
copy=$work/$(basename "$archive")
cp "$archive" "$copy"
printf x >> "$copy"
if verify "$copy" "$sig" "$work/signer.pub" >/dev/null 2>&1 ||
   verify "$archive" "$sig" "$work/other.pub" >/dev/null 2>&1 ||
   verify "$archive" "$work/missing" "$work/signer.pub" >/dev/null 2>&1; then
    exit 1
fi
echo "[TC-052][PASS] disposable signer, modified archive, wrong key and missing signature"
