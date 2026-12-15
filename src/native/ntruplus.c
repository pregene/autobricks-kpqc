#include "entropy_bridge.h"
#include "api.h"

KPQC_ENTROPY_BRIDGE(ntruplus)

void kpqc_ntruplus_randombytes(uint8_t *output, size_t length)
{
    (void)ntruplus_entropy_fill(output, length);
}

size_t kpqc_ntruplus_public_key_bytes(void) { return CRYPTO_PUBLICKEYBYTES; }
size_t kpqc_ntruplus_private_key_bytes(void) { return CRYPTO_SECRETKEYBYTES; }
size_t kpqc_ntruplus_ciphertext_bytes(void) { return CRYPTO_CIPHERTEXTBYTES; }
size_t kpqc_ntruplus_shared_secret_bytes(void) { return CRYPTO_BYTES; }

int kpqc_ntruplus_keypair(uint8_t *public_key, uint8_t *private_key,
                          kpqc_entropy_callback callback, void *context)
{
    int result;
    ntruplus_entropy_begin(callback, context);
    result = crypto_kem_keypair(public_key, private_key);
    if (ntruplus_entropy_end() != 0) {
        memset(public_key, 0, CRYPTO_PUBLICKEYBYTES);
        memset(private_key, 0, CRYPTO_SECRETKEYBYTES);
        return -1;
    }
    return result;
}

int kpqc_ntruplus_encapsulate(uint8_t *ciphertext, uint8_t *shared_secret,
                              const uint8_t *public_key,
                              kpqc_entropy_callback callback, void *context)
{
    int result;
    ntruplus_entropy_begin(callback, context);
    result = crypto_kem_enc(ciphertext, shared_secret, public_key);
    if (ntruplus_entropy_end() != 0) {
        memset(ciphertext, 0, CRYPTO_CIPHERTEXTBYTES);
        memset(shared_secret, 0, CRYPTO_BYTES);
        return -1;
    }
    return result;
}

int kpqc_ntruplus_decapsulate(uint8_t *shared_secret,
                              const uint8_t *ciphertext,
                              const uint8_t *private_key)
{
    return crypto_kem_dec(shared_secret, ciphertext, private_key);
}
