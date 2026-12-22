// SPDX-License-Identifier: MIT

#ifndef SMAUGT_RANDOMBYTES_H
#define SMAUGT_RANDOMBYTES_H

#include <stddef.h>
#include <stdint.h>

/*
 * The library's own name: an unprefixed randombytes could be bound, in a
 * shared library on Linux, to the randombytes of the program or of a library
 * loaded earlier (a KAT DRBG, another PQC library), making the keys and the
 * encapsulation randomness its output.
 */
#define randombytes smaugt_randombytes
int randombytes(uint8_t *x, size_t xlen);

#endif /* !SMAUGT_RANDOMBYTES_H */
