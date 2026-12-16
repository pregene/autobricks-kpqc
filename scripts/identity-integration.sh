#!/bin/sh
set -eu

openssl_prefix=
openssl_libdir=${OPENSSL_LIBDIR:-}
while [ "$#" -gt 0 ]; do
    case "$1" in
        --openssl-prefix) openssl_prefix=$2; shift 2 ;;
        --openssl-libdir) openssl_libdir=$2; shift 2 ;;
        *) exit 2 ;;
    esac
done
[ -x "$openssl_prefix/bin/openssl" ] || exit 2
if [ -z "$openssl_libdir" ]; then
    if [ -f "$openssl_prefix/lib64/libcrypto.so" ]; then
        openssl_libdir=$openssl_prefix/lib64
    else
        openssl_libdir=$openssl_prefix/lib
    fi
fi
run_openssl()
{
    LD_LIBRARY_PATH="$openssl_libdir" "$openssl_prefix/bin/openssl" "$@"
}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
umask 077
printf '%s' 'Autobricks secure message' > "$work/message.bin"

echo "[IDENTITY][START] RSA-3072 private/public key issuance"
run_openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 \
    -out "$work/private-key.pem" >/dev/null 2>&1
run_openssl pkey -in "$work/private-key.pem" -pubout \
    -out "$work/public-key.pem" >/dev/null 2>&1
run_openssl pkey -in "$work/private-key.pem" -pubcheck -noout >/dev/null
echo "[IDENTITY][PASS] private_key=RSA-3072 public_key=derived"

echo "[CERTIFICATE][START] self-signed X.509 creation and verification"
run_openssl req -new -x509 -config /dev/null -sha256 -days 1 \
    -subj '/CN=autobricks-kpqc-test' -addext 'basicConstraints=critical,CA:TRUE' \
    -addext 'keyUsage=critical,keyCertSign,digitalSignature,keyEncipherment' \
    -key "$work/private-key.pem" -out "$work/certificate.pem"
run_openssl verify -check_ss_sig -CAfile "$work/certificate.pem" "$work/certificate.pem"
run_openssl x509 -in "$work/certificate.pem" -pubkey -noout \
    -out "$work/certificate-public-key.pem"
cmp "$work/public-key.pem" "$work/certificate-public-key.pem"
echo "[TC-027][CERTIFICATE][PASS] self_signature=PASS public_key_match=PASS"

echo "[RSA-OAEP][START] public encrypt and private decrypt"
run_openssl pkeyutl -encrypt -pubin -inkey "$work/public-key.pem" \
    -pkeyopt rsa_padding_mode:oaep -pkeyopt rsa_oaep_md:sha256 \
    -in "$work/message.bin" -out "$work/encrypted.bin"
run_openssl pkeyutl -decrypt -inkey "$work/private-key.pem" \
    -pkeyopt rsa_padding_mode:oaep -pkeyopt rsa_oaep_md:sha256 \
    -in "$work/encrypted.bin" -out "$work/decrypted.bin"
cmp "$work/message.bin" "$work/decrypted.bin"
run_openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 \
    -out "$work/unrelated-private-key.pem" >/dev/null 2>&1
if run_openssl pkeyutl -decrypt -inkey "$work/unrelated-private-key.pem" \
    -pkeyopt rsa_padding_mode:oaep -pkeyopt rsa_oaep_md:sha256 \
    -in "$work/encrypted.bin" -out "$work/wrong.bin" >/dev/null 2>&1; then
    echo "ERROR [KPQC-BM:9211] reason=RSA_WRONG_PRIVATE_KEY_ACCEPTED" >&2
    exit 1
fi
echo "[RSA-OAEP][PASS] decrypt_match=PASS unrelated_private_key=REJECTED"
echo "[IDENTITY][RESULT] PASS"
