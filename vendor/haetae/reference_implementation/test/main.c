// SPDX-License-Identifier: MIT

#include "api.h"
#include "packing.h"
#include "params.h"
#include "poly.h"
#include "polyvec.h"
#include "randombytes.h"

#include <stdio.h>
#include <string.h>

#define BUF_BYTES (1)
// #define Iterations (1000000)
#define Iterations (100)

uint8_t print_flag = 1;
uint8_t extended_flag = 1;

int sign_verify_test(void);
int extended_test(void);
int vk_range_test(void);
int challenge_mu_test(void);

int main(void) {
  printf("HAETAE mode = %s\n", CRYPTO_ALGNAME);
  printf("CRYPTO_ALGNAME: %s\n", CRYPTO_ALGNAME);
  printf("CRYPTO_SECRETKEYBYTES: %d\n", CRYPTO_SECRETKEYBYTES);
  printf("CRYPTO_PUBLICKEYBYTES: %d\n", CRYPTO_PUBLICKEYBYTES);
  printf("CRYPTO_BYTES: %d\n\n", CRYPTO_BYTES);
  size_t count = 1;
  int fail = 0;
  if (vk_range_test() || challenge_mu_test()) {
    return 1;
  }
  for (int i = 0; i < Iterations; ++i) {
    if (sign_verify_test()) {
      printf("Invalid on %d-th test\n", i);
      fail = 1;
      break;
    }
    if (extended_flag && extended_test()) {
      printf("Extended %d-th test failed\n", i);
      fail = 1;
      break;
    }

    if (!(i % (Iterations / 10))) {
      printf("...%zu%%", count * 10);
      fflush(stdout);
      ++count;
    }
  }
  printf("\n");

  return fail;
}

int sign_verify_test(void) {
  if (print_flag) {
    printf(">> sign and verify test\n");
    print_flag = 0;
  }

  uint8_t pk[CRYPTO_PUBLICKEYBYTES] = {0};
  uint8_t sk[HAETAE_CRYPTO_SECRETKEYBYTES] = {0};

  if (crypto_sign_keypair(pk, sk)) {
    return 1;
  }

  size_t siglen = 0;
  uint8_t sig[CRYPTO_BYTES] = {0};
  uint8_t msg[HAETAE_SEEDBYTES] = {0};
  randombytes(msg, HAETAE_SEEDBYTES);
  if (crypto_sign_signature(sig, &siglen, msg, HAETAE_SEEDBYTES, NULL, 0, sk)) {
    return 1;
  }

  if (crypto_sign_verify(sig, siglen, msg, HAETAE_SEEDBYTES, NULL, 0, pk)) {
    return 1;
  }

  return 0;
}

int extended_test(void) {
  uint8_t pk1[HAETAE_CRYPTO_PUBLICKEYBYTES] = {0};
  uint8_t sk1[HAETAE_CRYPTO_SECRETKEYBYTES] = {0};
  uint8_t pk2[HAETAE_CRYPTO_PUBLICKEYBYTES] = {0};
  uint8_t sk2[HAETAE_CRYPTO_SECRETKEYBYTES] = {0};

  if (crypto_sign_keypair(pk1, sk1) || crypto_sign_keypair(pk2, sk2)) {
    return 1;
  }

  size_t siglen1 = 0;
  uint8_t sig1[HAETAE_CRYPTO_BYTES] = {0};
  uint8_t msg1[HAETAE_SEEDBYTES] = {0};
  size_t siglen2 = 0;
  uint8_t sig2[HAETAE_CRYPTO_BYTES] = {0};
  uint8_t msg2[HAETAE_SEEDBYTES] = {0};

  randombytes(msg1, HAETAE_SEEDBYTES);
  if (crypto_sign_signature(sig1, &siglen1, msg1, HAETAE_SEEDBYTES, NULL, 0,
                            sk1) ||
      crypto_sign_verify(sig1, siglen1, msg1, HAETAE_SEEDBYTES, NULL, 0, pk1)) {
    return 1;
  }

  if (!crypto_sign_verify(sig1, siglen1, msg1, HAETAE_SEEDBYTES, NULL, 0,
                          pk2)) {
    printf("False positive: key missmatch\n");
    return 1; // exptect a failure due to sk - pk missmatch
  }

  randombytes(msg2, HAETAE_SEEDBYTES);

  if (!crypto_sign_verify(sig1, siglen1, msg2, HAETAE_SEEDBYTES, NULL, 0,
                          pk1)) {
    printf("False positive: msg missmatch\n");
    return 1; // exptect a failure due to sig - msg missmatch
  }

  uint8_t rand[2];
  uint16_t r_index = 0xFFFF;
  uint8_t r_bit = 1;
  while (r_index >= HAETAE_CRYPTO_BYTES) {
    randombytes(rand, 2);
    r_index = (((uint16_t)rand[1]) << 4) ^ (uint16_t)rand[0];
  }
  r_bit = 1 << (rand[1] & 0x7);

  memcpy(sig2, sig1, siglen1);
  sig2[r_index] ^= r_bit; // flip a random bit

  if (!crypto_sign_verify(sig2, siglen1, msg1, HAETAE_SEEDBYTES, NULL, 0,
                          pk1)) {
    printf(" False positive: sig tampering: index = %u, bit = %u\n", r_index,
           r_bit);
    return 1; // exptect a failure due to tampered signature
  }

  return 0;
}

// Largest coefficient of the packed b that key generation outputs:
// HighBits(b) <= (q - 1) / 2 in modes 2 and 3, a residue <= q - 1 in mode 5.
#if (HAETAE_MODE == HAETAE_MODE2) || (HAETAE_MODE == HAETAE_MODE3)
#define VK_COEFF_MAX ((HAETAE_Q - 1) / 2)
#else
#define VK_COEFF_MAX (HAETAE_Q - 1)
#endif

// Changes the first polynomial of b in pk, and sk with it, so that one
// coefficient is above VK_COEFF_MAX and sk still signs for pk:
//   modes 2 and 3: b1 + (q + 1) / 2 in place of b1, which still fits the 15
//                  bits that are stored. It changes 2 * b1 to 2 * b1 + 1 mod q,
//                  and s2 + 1 in place of s2 makes up for that.
//   mode 5:        v + q in place of v, which acts as v (16 bits are stored).
// Signing does not validate its secret key (see unpack_sk), so it accepts the
// changed key; only verification checks the range.
// Returns 0 if no coefficient of the key pair allows it.
static int vk_second_encoding(uint8_t *pk, uint8_t *sk) {
  uint8_t *p = pk + HAETAE_SEEDBYTES;
  poly b;
  unsigned int j;

  unpack_poly_q(&b, p);
#if (HAETAE_MODE == HAETAE_MODE2) || (HAETAE_MODE == HAETAE_MODE3)
  uint8_t *p2 =
      sk + CRYPTO_PUBLICKEYBYTES + HAETAE_M * HAETAE_POLYETA_PACKEDBYTES;
  poly s2;

  unpack_poly2_eta(&s2, p2);
  for (j = 0; j < HAETAE_N; ++j) {
    // s2 + 1 must fit its packing, which holds values up to 2
    if (b.coeffs[j] + (HAETAE_Q + 1) / 2 <= 0x7fff && s2.coeffs[j] <= 1) {
      break;
    }
  }
  if (j == HAETAE_N) {
    return 0;
  }
  b.coeffs[j] += (HAETAE_Q + 1) / 2;
  s2.coeffs[j] += 1;
  pack_poly2_eta(p2, &s2);
#else
  for (j = 0; j < HAETAE_N && b.coeffs[j] + HAETAE_Q > 0xffff; ++j)
    ;
  if (j == HAETAE_N) {
    return 0;
  }
  b.coeffs[j] += HAETAE_Q;
#endif
  pack_poly_q(p, &b);
  memcpy(sk, pk, CRYPTO_PUBLICKEYBYTES); // sk starts with the public key
  return 1;
}

// A public key with a coefficient above VK_COEFF_MAX must be rejected.
int vk_range_test(void) {
  static const unsigned int pos[] = {
      0, 1, 2, 3, 4, 5, 6, 7, HAETAE_N / 2, HAETAE_N - 1};
  uint8_t pk[CRYPTO_PUBLICKEYBYTES] = {0};
  uint8_t pk2[CRYPTO_PUBLICKEYBYTES] = {0};
  uint8_t sk[CRYPTO_SECRETKEYBYTES] = {0};
  uint8_t sig[CRYPTO_BYTES] = {0};
  uint8_t msg[HAETAE_SEEDBYTES] = {0};
  size_t siglen = 0;
  polyvecl A[HAETAE_K];
  poly b;
  unsigned int i, j;

  printf(">> public key range test\n");

  if (crypto_sign_keypair(pk, sk) || unpack_vk(A, pk) ||
      crypto_sign_signature(sig, &siglen, msg, sizeof(msg), NULL, 0, sk) ||
      crypto_sign_verify(sig, siglen, msg, sizeof(msg), NULL, 0, pk)) {
    printf("Generated key rejected\n");
    return 1;
  }

  for (i = 0; i < HAETAE_K; ++i) {
    uint8_t *p = pk2 + HAETAE_SEEDBYTES + i * HAETAE_POLYQ_PACKEDBYTES;
    for (j = 0; j < sizeof(pos) / sizeof(pos[0]); ++j) {
      memcpy(pk2, pk, sizeof(pk));
      unpack_poly_q(&b, p);
      b.coeffs[pos[j]] = VK_COEFF_MAX;
      pack_poly_q(p, &b);
      if (unpack_vk(A, pk2)) {
        printf("Largest coefficient rejected: b[%u][%u]\n", i, pos[j]);
        return 1;
      }
      b.coeffs[pos[j]] = VK_COEFF_MAX + 1;
      pack_poly_q(p, &b);
      if (!unpack_vk(A, pk2)) {
        printf("Coefficient above the range accepted: b[%u][%u]\n", i, pos[j]);
        return 1;
      }
    }
  }

  // The loop above tests unpack_vk only. That verification uses its result is
  // tested with a second public key that the signing key signs under: only the
  // range check rejects that signature.
  while (!vk_second_encoding(pk, sk)) {
    if (crypto_sign_keypair(pk, sk)) {
      return 1;
    }
  }
  if (crypto_sign_signature(sig, &siglen, msg, sizeof(msg), NULL, 0, sk)) {
    return 1;
  }
  if (!crypto_sign_verify(sig, siglen, msg, sizeof(msg), NULL, 0, pk)) {
    printf("Second encoding of a public key accepted\n");
    return 1;
  }

  return 0;
}

// The challenge must depend on every byte of mu: flipping one bit in any of
// the HAETAE_CRHBYTES bytes has to change it. With only the first 32 bytes
// absorbed, two messages whose mu agree in them share every signature, and
// finding such a pair is a collision search of about 2^128 hash calls, below
// the security targets of modes 3 and 5.
int challenge_mu_test(void) {
  uint8_t buf[HAETAE_POLYVECK_HIGHBITS_PACKEDBYTES + HAETAE_POLYC_PACKEDBYTES] =
      {0};
  uint8_t mu[HAETAE_CRHBYTES] = {0};
  poly c, c2;
  unsigned int i;

  printf(">> challenge and mu test\n");

  randombytes(buf, sizeof(buf));
  randombytes(mu, sizeof(mu));
  poly_challenge(&c, buf, mu);
  for (i = 0; i < HAETAE_CRHBYTES; ++i) {
    mu[i] ^= 1;
    poly_challenge(&c2, buf, mu);
    mu[i] ^= 1;
    if (!memcmp(&c, &c2, sizeof(c))) {
      printf("Challenge does not depend on byte %u of mu\n", i);
      return 1;
    }
  }
  poly_challenge(&c2, buf, mu);
  if (memcmp(&c, &c2, sizeof(c))) {
    printf("Challenge is not deterministic\n");
    return 1;
  }
  return 0;
}
