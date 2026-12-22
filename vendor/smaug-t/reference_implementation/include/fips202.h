// SPDX-License-Identifier: MIT

#ifndef SMAUGT_FIPS202_H
#define SMAUGT_FIPS202_H

#include <stddef.h>
#include <stdint.h>

#define SHAKE128_RATE 168
#define SHAKE256_RATE 136
#define SHA3_256_RATE 136
#define SHA3_512_RATE 72

#define SHA3_256_HashSize 32
#define SHA3_512_HashSize 64

/*
 * The library's own names for its SHA-3 functions. Unprefixed global names
 * could be bound, in a shared library on Linux, to the functions of the
 * program or of a library loaded earlier (another PQC library's fips202.c,
 * with another keccak_state layout), and the other way round.
 */
#define shake128_init smaugt_shake128_init
#define shake128_absorb smaugt_shake128_absorb
#define shake128_finalize smaugt_shake128_finalize
#define shake128_squeeze smaugt_shake128_squeeze
#define shake128_absorb_once smaugt_shake128_absorb_once
#define shake128_squeezeblocks smaugt_shake128_squeezeblocks
#define shake256_init smaugt_shake256_init
#define shake256_absorb smaugt_shake256_absorb
#define shake256_finalize smaugt_shake256_finalize
#define shake256_squeeze smaugt_shake256_squeeze
#define shake256_absorb_once smaugt_shake256_absorb_once
#define shake256_squeezeblocks smaugt_shake256_squeezeblocks
#define shake128 smaugt_shake128
#define shake256 smaugt_shake256
#define sha3_256 smaugt_sha3_256
#define sha3_512 smaugt_sha3_512

typedef struct {
    uint64_t s[25];
    unsigned int pos;
} keccak_state;

void shake128_init(keccak_state *state);
void shake128_absorb(keccak_state *state, const uint8_t *in, size_t inlen);
void shake128_finalize(keccak_state *state);
void shake128_squeeze(uint8_t *out, size_t outlen, keccak_state *state);
void shake128_absorb_once(keccak_state *state, const uint8_t *in, size_t inlen);
void shake128_squeezeblocks(uint8_t *out, size_t nblocks, keccak_state *state);

void shake256_init(keccak_state *state);
void shake256_absorb(keccak_state *state, const uint8_t *in, size_t inlen);
void shake256_finalize(keccak_state *state);
void shake256_squeeze(uint8_t *out, size_t outlen, keccak_state *state);
void shake256_absorb_once(keccak_state *state, const uint8_t *in, size_t inlen);
void shake256_squeezeblocks(uint8_t *out, size_t nblocks, keccak_state *state);

void shake128(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen);
void shake256(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen);
void sha3_256(uint8_t h[32], const uint8_t *in, size_t inlen);
void sha3_512(uint8_t h[64], const uint8_t *in, size_t inlen);

#endif /* !SMAUGT_FIPS202_H */
