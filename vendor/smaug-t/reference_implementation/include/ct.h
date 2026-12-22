// SPDX-License-Identifier: MIT

#ifndef SMAUGT_CT_H
#define SMAUGT_CT_H

#include <stdint.h>

/*
 * Value barrier for code that must not branch on secret data.
 *
 * A mask computed without branches (0 or all-ones) is still a plain C value,
 * and a compiler that can tell so may turn its use back into a conditional
 * jump or a conditional load: clang does on targets without a conditional
 * move (x86 -march=i386, SPARC v8, 32-bit PowerPC). Passing the mask through
 * an XOR with a volatile zero hides its value from the compiler (as in
 * mlkem-native), at the cost of one load.
 *
 * The object is static: every file that includes this header has its own
 * copy, so nothing is exported.
 */
static volatile uint64_t ct_opt_blocker_u64 = 0;

static inline uint64_t ct_value_barrier_u64(uint64_t x) {
    return x ^ ct_opt_blocker_u64;
}

static inline uint32_t ct_value_barrier_u32(uint32_t x) {
    return x ^ (uint32_t)ct_opt_blocker_u64;
}

static inline int32_t ct_value_barrier_i32(int32_t x) {
    return x ^ (int32_t)ct_opt_blocker_u64;
}

#endif /* !SMAUGT_CT_H */
