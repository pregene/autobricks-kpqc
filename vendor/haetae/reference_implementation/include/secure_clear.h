// SPDX-License-Identifier: MIT

#ifndef HAETAE_SECURE_CLEAR_H
#define HAETAE_SECURE_CLEAR_H

#include <stddef.h>
#include <string.h>

/*
 * Clearing of secret values
 *
 * Buffers that hold secret seeds, randomness, the secret key or values derived
 * from them (secret vectors and their spectra, Gaussian samples, y, c*s, z,
 * XOF states that absorbed a secret) are cleared before the function that
 * owns them returns. Temporaries of polynomial arithmetic and packing are not
 * cleared, as in mlkem-native and mldsa-native: they are overwritten by the
 * next call. A temporary that holds a secret value and that nothing may
 * overwrite before the key pair or signature is returned is cleared too.
 * Copies that the compiler keeps in registers or spill slots cannot be cleared
 * this way.
 *
 * memset() is called through a volatile function pointer, in ISO C without
 * assembly or platform-specific functions. Reading a volatile object is a side
 * effect and its value may not be assumed, so the compiler cannot tell that
 * the call is memset() and remove it as a dead store. OpenSSL
 * (OPENSSL_cleanse) and Mbed TLS (mbedtls_platform_zeroize) use the same
 * construction. A compiler could only remove the clearing after replacing the
 * indirect call by a direct memset() call, which GCC and Clang do only with
 * profile-guided optimization (indirect-call promotion).
 */
static void *(*const volatile haetae_memset_volatile)(void *, int,
                                                      size_t) = memset;

static inline void haetae_secure_clear(void *ptr, size_t len) {
  if (len != 0)
    haetae_memset_volatile(ptr, 0, len);
}

#endif /* !HAETAE_SECURE_CLEAR_H */
