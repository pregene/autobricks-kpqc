#include "native.h"

extern int kpqc_ready(void);

#define SIGNATURE_COMPAT(FAMILY, PROFILE)                                     \
    size_t kpqc_##FAMILY##_public_key_bytes(void)                              \
    { return kpqc_##FAMILY##_##PROFILE##_public_key_bytes(); }                 \
    size_t kpqc_##FAMILY##_private_key_bytes(void)                             \
    { return kpqc_##FAMILY##_##PROFILE##_private_key_bytes(); }                \
    size_t kpqc_##FAMILY##_signature_bytes(void)                               \
    { return kpqc_##FAMILY##_##PROFILE##_signature_bytes(); }                  \
    int kpqc_##FAMILY##_keypair(uint8_t *pk, uint8_t *sk,                     \
                                kpqc_entropy_callback cb, void *ctx)           \
    { if (!kpqc_ready()) return -1;                                           \
      return kpqc_##FAMILY##_##PROFILE##_keypair(pk, sk, cb, ctx); }           \
    int kpqc_##FAMILY##_sign(uint8_t *sig, size_t *siglen,                    \
                             const uint8_t *msg, size_t msglen,                \
                             const uint8_t *sk, kpqc_entropy_callback cb,      \
                             void *ctx)                                        \
    { if (!kpqc_ready()) return -1;                                           \
      return kpqc_##FAMILY##_##PROFILE##_sign(                                \
          sig, siglen, msg, msglen, sk, cb, ctx); }                           \
    int kpqc_##FAMILY##_verify(const uint8_t *sig, size_t siglen,             \
                               const uint8_t *msg, size_t msglen,              \
                               const uint8_t *pk)                              \
    { if (!kpqc_ready()) return -1;                                           \
      return kpqc_##FAMILY##_##PROFILE##_verify(sig, siglen, msg, msglen, pk); }

#define KEM_COMPAT(FAMILY, PROFILE)                                           \
    size_t kpqc_##FAMILY##_public_key_bytes(void)                              \
    { return kpqc_##FAMILY##_##PROFILE##_public_key_bytes(); }                 \
    size_t kpqc_##FAMILY##_private_key_bytes(void)                             \
    { return kpqc_##FAMILY##_##PROFILE##_private_key_bytes(); }                \
    size_t kpqc_##FAMILY##_ciphertext_bytes(void)                              \
    { return kpqc_##FAMILY##_##PROFILE##_ciphertext_bytes(); }                 \
    size_t kpqc_##FAMILY##_shared_secret_bytes(void)                           \
    { return kpqc_##FAMILY##_##PROFILE##_shared_secret_bytes(); }              \
    int kpqc_##FAMILY##_keypair(uint8_t *pk, uint8_t *sk,                     \
                                kpqc_entropy_callback cb, void *ctx)           \
    { if (!kpqc_ready()) return -1;                                           \
      return kpqc_##FAMILY##_##PROFILE##_keypair(pk, sk, cb, ctx); }           \
    int kpqc_##FAMILY##_encapsulate(uint8_t *ct, uint8_t *ss,                 \
                                    const uint8_t *pk,                         \
                                    kpqc_entropy_callback cb, void *ctx)       \
    { if (!kpqc_ready()) return -1;                                           \
      return kpqc_##FAMILY##_##PROFILE##_encapsulate(ct, ss, pk, cb, ctx); }   \
    int kpqc_##FAMILY##_decapsulate(uint8_t *ss, const uint8_t *ct,           \
                                    const uint8_t *sk)                         \
    { if (!kpqc_ready()) return -1;                                           \
      return kpqc_##FAMILY##_##PROFILE##_decapsulate(ss, ct, sk); }

SIGNATURE_COMPAT(aimer, 256s)
SIGNATURE_COMPAT(haetae, 5)
KEM_COMPAT(ntruplus, 1152)
KEM_COMPAT(smaug_t, 5)
