#ifndef AUTOBRICKS_KPQC_NATIVE_H
#define AUTOBRICKS_KPQC_NATIVE_H

#include <stddef.h>
#include <stdint.h>

typedef int (*kpqc_entropy_callback)(void *context, uint8_t *output,
                                     size_t output_length);

#define KPQC_DECLARE_SIGNATURE(FAMILY, PROFILE)                                \
    size_t kpqc_##FAMILY##_##PROFILE##_public_key_bytes(void);                 \
    size_t kpqc_##FAMILY##_##PROFILE##_private_key_bytes(void);                \
    size_t kpqc_##FAMILY##_##PROFILE##_signature_bytes(void);                  \
    int kpqc_##FAMILY##_##PROFILE##_keypair(                                   \
        uint8_t *, uint8_t *, kpqc_entropy_callback, void *);                  \
    int kpqc_##FAMILY##_##PROFILE##_sign(                                      \
        uint8_t *, size_t *, const uint8_t *, size_t, const uint8_t *,         \
        kpqc_entropy_callback, void *);                                        \
    int kpqc_##FAMILY##_##PROFILE##_verify(                                    \
        const uint8_t *, size_t, const uint8_t *, size_t, const uint8_t *)

#define KPQC_DECLARE_KEM(FAMILY, PROFILE)                                      \
    size_t kpqc_##FAMILY##_##PROFILE##_public_key_bytes(void);                 \
    size_t kpqc_##FAMILY##_##PROFILE##_private_key_bytes(void);                \
    size_t kpqc_##FAMILY##_##PROFILE##_ciphertext_bytes(void);                 \
    size_t kpqc_##FAMILY##_##PROFILE##_shared_secret_bytes(void);              \
    int kpqc_##FAMILY##_##PROFILE##_keypair(                                   \
        uint8_t *, uint8_t *, kpqc_entropy_callback, void *);                  \
    int kpqc_##FAMILY##_##PROFILE##_encapsulate(                               \
        uint8_t *, uint8_t *, const uint8_t *, kpqc_entropy_callback, void *); \
    int kpqc_##FAMILY##_##PROFILE##_decapsulate(                               \
        uint8_t *, const uint8_t *, const uint8_t *)

KPQC_DECLARE_SIGNATURE(aimer, 128f);
KPQC_DECLARE_SIGNATURE(aimer, 128s);
KPQC_DECLARE_SIGNATURE(aimer, 192f);
KPQC_DECLARE_SIGNATURE(aimer, 192s);
KPQC_DECLARE_SIGNATURE(aimer, 256f);
KPQC_DECLARE_SIGNATURE(aimer, 256s);
KPQC_DECLARE_SIGNATURE(haetae, 2);
KPQC_DECLARE_SIGNATURE(haetae, 3);
KPQC_DECLARE_SIGNATURE(haetae, 5);
KPQC_DECLARE_KEM(ntruplus, 768);
KPQC_DECLARE_KEM(ntruplus, 864);
KPQC_DECLARE_KEM(ntruplus, 1152);
KPQC_DECLARE_KEM(smaug_t, 1);
KPQC_DECLARE_KEM(smaug_t, 3);
KPQC_DECLARE_KEM(smaug_t, 5);
KPQC_DECLARE_KEM(smaug_t, t);

size_t kpqc_aimer_public_key_bytes(void);
size_t kpqc_aimer_private_key_bytes(void);
size_t kpqc_aimer_signature_bytes(void);
int kpqc_aimer_keypair(uint8_t *, uint8_t *, kpqc_entropy_callback, void *);
int kpqc_aimer_sign(uint8_t *, size_t *, const uint8_t *, size_t,
                    const uint8_t *, kpqc_entropy_callback, void *);
int kpqc_aimer_verify(const uint8_t *, size_t, const uint8_t *, size_t,
                      const uint8_t *);

size_t kpqc_haetae_public_key_bytes(void);
size_t kpqc_haetae_private_key_bytes(void);
size_t kpqc_haetae_signature_bytes(void);
int kpqc_haetae_keypair(uint8_t *, uint8_t *, kpqc_entropy_callback, void *);
int kpqc_haetae_sign(uint8_t *, size_t *, const uint8_t *, size_t,
                     const uint8_t *, kpqc_entropy_callback, void *);
int kpqc_haetae_verify(const uint8_t *, size_t, const uint8_t *, size_t,
                       const uint8_t *);

size_t kpqc_ntruplus_public_key_bytes(void);
size_t kpqc_ntruplus_private_key_bytes(void);
size_t kpqc_ntruplus_ciphertext_bytes(void);
size_t kpqc_ntruplus_shared_secret_bytes(void);
int kpqc_ntruplus_keypair(uint8_t *, uint8_t *, kpqc_entropy_callback, void *);
int kpqc_ntruplus_encapsulate(uint8_t *, uint8_t *, const uint8_t *,
                              kpqc_entropy_callback, void *);
int kpqc_ntruplus_decapsulate(uint8_t *, const uint8_t *, const uint8_t *);

size_t kpqc_smaug_t_public_key_bytes(void);
size_t kpqc_smaug_t_private_key_bytes(void);
size_t kpqc_smaug_t_ciphertext_bytes(void);
size_t kpqc_smaug_t_shared_secret_bytes(void);
int kpqc_smaug_t_keypair(uint8_t *, uint8_t *, kpqc_entropy_callback, void *);
int kpqc_smaug_t_encapsulate(uint8_t *, uint8_t *, const uint8_t *,
                             kpqc_entropy_callback, void *);
int kpqc_smaug_t_decapsulate(uint8_t *, const uint8_t *, const uint8_t *);

#endif
