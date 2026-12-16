#include "entropy_bridge.h"
#include "api.h"

KPQC_ENTROPY_BRIDGE(haetae)

int kpqc_haetae_randombytes(uint8_t *output, size_t length)
{
    return haetae_entropy_fill(output, length);
}

size_t kpqc_haetae_public_key_bytes(void) { return CRYPTO_PUBLICKEYBYTES; }
size_t kpqc_haetae_private_key_bytes(void) { return CRYPTO_SECRETKEYBYTES; }
size_t kpqc_haetae_signature_bytes(void) { return CRYPTO_BYTES; }

int kpqc_haetae_keypair(uint8_t *public_key, uint8_t *private_key,
                        kpqc_entropy_callback callback, void *context)
{
    int result;
    haetae_entropy_begin(callback, context);
    result = crypto_sign_keypair(public_key, private_key);
    if (haetae_entropy_end() != 0) {
        memset(public_key, 0, CRYPTO_PUBLICKEYBYTES);
        memset(private_key, 0, CRYPTO_SECRETKEYBYTES);
        return -1;
    }
    return result;
}

int kpqc_haetae_sign_context(uint8_t *signature, size_t *signature_length,
                     const uint8_t *message, size_t message_length,
                     const uint8_t *private_key,
                     const uint8_t *ctx, size_t ctxlen,
                     kpqc_entropy_callback callback, void *context)
{
    int result;
    haetae_entropy_begin(callback, context);
    result = crypto_sign_signature(signature, signature_length, message,
                                   message_length, ctx, ctxlen, private_key);
    if (haetae_entropy_end() != 0) {
        memset(signature, 0, CRYPTO_BYTES);
        *signature_length = 0;
        return -1;
    }
    return result;
}

int kpqc_haetae_sign(uint8_t *signature, size_t *signature_length,
                    const uint8_t *message, size_t message_length,
                    const uint8_t *private_key,
                    kpqc_entropy_callback callback, void *context)
{
    return kpqc_haetae_sign_context(signature, signature_length, message,
                                    message_length, private_key, NULL, 0,
                                    callback, context);
}

int kpqc_haetae_verify_context(const uint8_t *signature, size_t signature_length,
                       const uint8_t *message, size_t message_length,
                       const uint8_t *public_key,
                      const uint8_t *ctx, size_t ctxlen)
{
    return crypto_sign_verify(signature, signature_length, message,
                              message_length, ctx, ctxlen, public_key);
}

int kpqc_haetae_verify(const uint8_t *signature, size_t signature_length,
                      const uint8_t *message, size_t message_length,
                      const uint8_t *public_key)
{
    return kpqc_haetae_verify_context(signature, signature_length, message,
                                      message_length, public_key, NULL, 0);
}
