// SPDX-License-Identifier: MIT

#include "api.h"
#include "fips202.h"
#include "hash.h"
#include "indcpa.h"
#include "randombytes.h"
#include "secure_clear.h"
#include "verify.h"
#include <string.h>

/*************************************************
 * Name:        crypto_kem_keypair_internal
 *
 * Description: Generates a public key pk and a private key sk deterministically
 *              from the given randomness (i.e., d and seed)
 *              for the CCA-secure Module-Lizard key encapsulation mechanism.
 *
 * Arguments:   - uint8_t *pk: pointer to output public key
 *              - uint8_t *sk: pointer to output private key
 *              - uint8_t *d: pointer to input d (of length
 *              SMAUGT_T_BYTES)
 *              - uint8_t *seed: pointer to input seed (of length
 *              SMAUGT_CRYPTO_BYTES)
 *
 * Return: 0 (it does not fail)
 *
 * Specification: Implements @[KS X 123456, Algorithm 38, KEM.KeyGenInternal]
 **************************************************/
int crypto_kem_keypair_internal(uint8_t *pk, uint8_t *sk,
                                uint8_t d[SMAUGT_T_BYTES],
                                uint8_t seed[SMAUGT_CRYPTO_BYTES]) {
    int ret = 0;
    indcpa_keypair(pk, sk, seed);
    memcpy(sk + SMAUGT_PKE_SECRETKEY_BYTES, d, SMAUGT_T_BYTES);
    memcpy(sk + SMAUGT_PKE_SECRETKEY_BYTES + SMAUGT_T_BYTES, pk,
           SMAUGT_PUBLICKEY_BYTES);

    return ret;
}

/*************************************************
 * Name:        crypto_kem_keypair
 *
 * Description: Generates a public key pk and a private key sk probabilistically
 *              by internally sampling the required randomness (i.e., d and
 * seed) for the CCA-secure Module-Lizard key encapsulation mechanism.
 *
 * Arguments:   - uint8_t *pk: pointer to output public key
 *              - uint8_t *sk: pointer to output private key
 *
 * Return: 0 on success, -1 if randombytes fails (pk and sk are not written)
 *
 * Specification: Implements @[KS X 123456, Algorithm 35, KEM.KeyGen]
 **************************************************/
int crypto_kem_keypair(uint8_t *pk, uint8_t *sk) {
    int ret = 0;
    uint8_t d[SMAUGT_T_BYTES] = {0};
    uint8_t seed[SMAUGT_CRYPTO_BYTES] = {0};

    if (randombytes(d, SMAUGT_T_BYTES) != 0 ||
        randombytes(seed, SMAUGT_CRYPTO_BYTES) != 0) {
        smaugt_secure_clear(d, sizeof(d));
        smaugt_secure_clear(seed, sizeof(seed));
        return -1;
    }

    ret = crypto_kem_keypair_internal(pk, sk, d, seed);
    smaugt_secure_clear(d, sizeof(d));
    smaugt_secure_clear(seed, sizeof(seed));

    return ret;
}

/*************************************************
 * Name:        crypto_kem_enc_internal
 *
 * Description: Generates a shared secret ss and an associated ciphertext ctxt
 * deterministically for the given message mu using the provided public key pk.
 *
 * Arguments:   - uint8_t *ctxt: pointer to output ciphertext
 *              - uint8_t *ss: pointer to output shared secret
 *              (of length SMAUGT_CRYPTO_BYTES)
 *              - uint8_t *pk: pointer to input public key
 *              - uint8_t *mu: pointer to input message (of length
 *              SMAUGT_MSG_BYTES)
 *
 * Return: 0 (it does not fail)
 *
 * Specification: Implements @[KS X 123456, Algorithm 39, KEM.EncapInternal]
 **************************************************/
int crypto_kem_enc_internal(uint8_t *ctxt, uint8_t *ss, const uint8_t *pk,
                            const uint8_t *mu) {
    int ret = 0;
    uint8_t seed_r[SMAUGT_DELTA_BYTES + SMAUGT_CRYPTO_BYTES] = {0};
    hash_h(seed_r, pk, SMAUGT_PUBLICKEY_BYTES);
    hash_g(seed_r, SMAUGT_DELTA_BYTES + SMAUGT_CRYPTO_BYTES, mu,
           SMAUGT_MSG_BYTES, seed_r, SHA3_256_HashSize);

    memset(ss, 0, SMAUGT_CRYPTO_BYTES);
    indcpa_enc(ctxt, pk, mu, seed_r);
    cmov(ss, seed_r + SMAUGT_DELTA_BYTES, SMAUGT_CRYPTO_BYTES, 1);
    smaugt_secure_clear(seed_r, sizeof(seed_r));
    return ret;
}

/*************************************************
 * Name:        crypto_kem_enc
 *
 * Description: Generates a shared secret ss and an associated ciphertext ctxt
 * probabilistically by internally sampling the required randomness (i.e., mu)
 *              for the given public key.
 *
 * Arguments:   - uint8_t *ctxt: pointer to output ciphertext
 *              - uint8_t *ss: pointer to output  shared secret
 *              (of length SMAUGT_CRYPTO_BYTES)
 *              - uint8_t *pk: pointer to input public key
 *
 * Return: 0 on success, -1 if randombytes fails (ctxt and ss are not
 *         written)
 *
 * Specification: Implements @[KS X 123456, Algorithm 36, KEM.Encap]
 **************************************************/
int crypto_kem_enc(uint8_t *ctxt, uint8_t *ss, const uint8_t *pk) {
    int ret = 0;
    uint8_t mu[SMAUGT_MSG_BYTES] = {0}; // the message
    if (randombytes(mu, SMAUGT_MSG_BYTES) != 0) {
        smaugt_secure_clear(mu, sizeof(mu));
        return -1;
    }

    ret = crypto_kem_enc_internal(ctxt, ss, pk, mu);
    smaugt_secure_clear(mu, sizeof(mu));

    return ret;
}

/*************************************************
 * Name:        crypto_kem_dec_internal
 *
 * Description: Produces a shared secret ss deterministically
 *              for the given ciphertext ctxt using the provided private key sk.
 *
 * Arguments:   - uint8_t *ss: pointer to output shared secret
 *              (of length SMAUGT_CRYPTO_BYTES)
 *              - uint8_t *sk: pointer to input private key
 *              - uint8_t *ctxt: pointer to input ciphertext
 *
 * Return: 0. A ciphertext that fails the re-encryption check is not an
 *         error: ss is then the implicit-rejection value.
 *
 * Specification: Implements @[KS X 123456, Algorithm 40, KEM.DecapInternal]
 **************************************************/
int crypto_kem_dec_internal(uint8_t *ss, const uint8_t *ctxt,
                            const uint8_t *sk) {
    int ret = 0;
    uint8_t mu[SMAUGT_MSG_BYTES] = {0};
    uint8_t buf[SMAUGT_DELTA_BYTES + SMAUGT_CRYPTO_BYTES] = {
        0}; // shared secret and seed
    uint8_t buf_tmp[SMAUGT_DELTA_BYTES + SMAUGT_CRYPTO_BYTES] = {0};
    uint8_t hash_res[SHA3_256_HashSize] = {0};
    const uint8_t *pk = sk + SMAUGT_PKE_SECRETKEY_BYTES + SMAUGT_T_BYTES;

    indcpa_dec(mu, sk, ctxt);
    hash_h(hash_res, pk, SMAUGT_PUBLICKEY_BYTES);
    hash_g(buf, SMAUGT_DELTA_BYTES + SMAUGT_CRYPTO_BYTES, mu, SMAUGT_MSG_BYTES,
           hash_res, SHA3_256_HashSize);

    uint8_t ctxt_temp[SMAUGT_CIPHERTEXT_BYTES] = {0};
    indcpa_enc(ctxt_temp, pk, mu, buf);

    int fail = verify(ctxt, ctxt_temp, SMAUGT_CIPHERTEXT_BYTES);

    hash_h(hash_res, ctxt, SMAUGT_CIPHERTEXT_BYTES);
    hash_g(buf_tmp, SMAUGT_DELTA_BYTES + SMAUGT_CRYPTO_BYTES,
           sk + SMAUGT_PKE_SECRETKEY_BYTES, SMAUGT_T_BYTES, hash_res,
           SHA3_256_HashSize);

    memset(ss, 0, SMAUGT_CRYPTO_BYTES);
    cmov(buf + SMAUGT_DELTA_BYTES, buf_tmp + SMAUGT_DELTA_BYTES,
         SMAUGT_CRYPTO_BYTES, fail);
    cmov(ss, buf + SMAUGT_DELTA_BYTES, SMAUGT_CRYPTO_BYTES, 1);

    // the decrypted message, the derived keys and the re-encryption
    smaugt_secure_clear(mu, sizeof(mu));
    smaugt_secure_clear(buf, sizeof(buf));
    smaugt_secure_clear(buf_tmp, sizeof(buf_tmp));
    smaugt_secure_clear(hash_res, sizeof(hash_res));
    smaugt_secure_clear(ctxt_temp, sizeof(ctxt_temp));
    return ret;
}

/*************************************************
 * Name:        crypto_kem_dec
 *
 * Description: Produces a shared secret ss deterministically
 *              for the given ciphertext ctxt using the provided private key sk.
 *
 * Arguments:   - uint8_t *ss: pointer to output shared secret (of length
 *              SMAUGT_CRYPTO_BYTES). If the ciphertext fails the
 *              re-encryption check, ss is a pseudo-random value.
 *              - uint8_t *sk: pointer to input private key
 *              - uint8_t *ctxt: pointer to input ciphertext
 *
 * Return: 0. A ciphertext that fails the re-encryption check is not an
 *         error: ss is then the implicit-rejection value.
 *
 * Specification: Implements @[KS X 123456, Algorithm 37, KEM.Decap]
 **************************************************/
int crypto_kem_dec(uint8_t *ss, const uint8_t *ctxt, const uint8_t *sk) {
    int ret = 0;
    ret = crypto_kem_dec_internal(ss, ctxt, sk);
    return ret;
}
