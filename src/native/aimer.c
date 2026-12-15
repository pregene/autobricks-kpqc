#include "entropy_bridge.h"
#include "api.h"

KPQC_ENTROPY_BRIDGE(aimer)

int kpqc_aimer_randombytes(unsigned char *output, unsigned long long length)
{
    if (length > SIZE_MAX)
        return -1;
    return aimer_entropy_fill(output, (size_t)length);
}

size_t kpqc_aimer_public_key_bytes(void) { return CRYPTO_PUBLICKEYBYTES; }
size_t kpqc_aimer_private_key_bytes(void) { return CRYPTO_SECRETKEYBYTES; }
size_t kpqc_aimer_signature_bytes(void) { return CRYPTO_BYTES; }

int kpqc_aimer_keypair(uint8_t *public_key, uint8_t *private_key,
                       kpqc_entropy_callback callback, void *context)
{
    int result;
    aimer_entropy_begin(callback, context);
    result = crypto_sign_keypair(public_key, private_key);
    if (aimer_entropy_end() != 0) {
        memset(public_key, 0, CRYPTO_PUBLICKEYBYTES);
        memset(private_key, 0, CRYPTO_SECRETKEYBYTES);
        return -1;
    }
    return result;
}

int kpqc_aimer_sign(uint8_t *signature, size_t *signature_length,
                    const uint8_t *message, size_t message_length,
                    const uint8_t *private_key,
                    kpqc_entropy_callback callback, void *context)
{
    int result;
    aimer_entropy_begin(callback, context);
    result = crypto_sign_signature(signature, signature_length, message,
                                   message_length, NULL, 0, private_key);
    if (aimer_entropy_end() != 0) {
        memset(signature, 0, CRYPTO_BYTES);
        *signature_length = 0;
        return -1;
    }
    return result;
}

int kpqc_aimer_verify(const uint8_t *signature, size_t signature_length,
                      const uint8_t *message, size_t message_length,
                      const uint8_t *public_key)
{
    return crypto_sign_verify(signature, signature_length, message,
                              message_length, NULL, 0, public_key);
}
