// SPDX-License-Identifier: MIT

#include "field.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void gf_to_bytes(uint8_t *out, const gf in)
{
  for (size_t i = 0; i < AIM3_NUM_WORDS_FIELD; i++)
  {
    uint64_t u = in[i];
    for (size_t j = 0; j < 8; j++)
    {
      out[8 * i + j] = (uint8_t)u;
      u >>= 8;
    }
  }
}

void gf_from_bytes(gf out, const uint8_t *in)
{
  for (size_t i = 0; i < AIM3_NUM_WORDS_FIELD; i++)
  {
    uint64_t u = 0;
    for (int j = 7; j >= 0; j--)
    {
      u = (u << 8) | in[8 * i + j];
    }
    out[i] = u;
  }
}

void gf_set0(gf a)
{
  for (size_t i = 0; i < AIM3_NUM_WORDS_FIELD; i++)
  {
    a[i] = 0;
  }
}

bool gf_is0(const gf a)
{
  uint64_t result = 0;
  for (size_t i = 0; i < AIM3_NUM_WORDS_FIELD; i++)
  {
    result |= a[i];
  }
  return result == 0;
}

void gf_copy(gf out, const gf in)
{
  for (size_t i = 0; i < AIM3_NUM_WORDS_FIELD; i++)
  {
    out[i] = in[i];
  }
}

void gf_add(gf c, const gf a, const gf b)
{
  for (size_t i = 0; i < AIM3_NUM_WORDS_FIELD; i++)
  {
    c[i] = a[i] ^ b[i];
  }
}

void gf_inv(gf c, const gf a)
{
  gf temp;

  gf_copy(temp, a);
  gf_set0(c);
  c[0] = 1;

  // c = a^{2^n - 2} = prod_{i = 1}^{n-1} a^{2^i}
  for (size_t i = 1; i < AIM3_NUM_BITS_FIELD; i++)
  {
    gf_sqr(temp, temp); // temp = a^{2^i}
    gf_mul(c, c, temp);
  }
}

// c += a * b
void gf_mul_add(gf c, const gf a, const gf b)
{
  gf r;
  gf_mul(r, a, b);
  gf_add(c, c, r);
}

// c += sum_i a[i] * b[i]
void gf_mat_vec_mul_add(gf c, const gf a, const gf b[AIM3_NUM_BITS_FIELD])
{
  gf r;
  gf_mat_vec_mul(r, a, b);
  gf_add(c, c, r);
}

// in-place transpose of a 64 x 64 bit matrix, bit j of x[i] = entry (i, j)
static void transpose_64x64(uint64_t x[64])
{
  uint64_t mask = 0x00000000FFFFFFFFULL;
  for (unsigned j = 32; j != 0; j >>= 1, mask ^= mask << j)
  {
    for (unsigned k = 0; k < 64; k = ((k | j) + 1) & ~j)
    {
      uint64_t t = ((x[k] >> j) ^ x[k | j]) & mask;
      x[k] ^= t << j;
      x[k | j] ^= t;
    }
  }
}

// diagonal block (R, R): transpose in place
static void transpose_diag_block(gf m[AIM3_NUM_BITS_FIELD], size_t R)
{
  uint64_t x[64];

  for (size_t i = 0; i < 64; i++)
  {
    x[i] = m[64 * R + i][R];
  }
  transpose_64x64(x);
  for (size_t i = 0; i < 64; i++)
  {
    m[64 * R + i][R] = x[i];
  }
}

// off-diagonal blocks (R, C) and (C, R), R != C: transpose and swap them
static void transpose_swap_blocks(gf m[AIM3_NUM_BITS_FIELD], size_t R, size_t C)
{
  uint64_t x[64], y[64];

  for (size_t i = 0; i < 64; i++)
  {
    x[i] = m[64 * R + i][C];
    y[i] = m[64 * C + i][R];
  }
  transpose_64x64(x);
  transpose_64x64(y);
  for (size_t i = 0; i < 64; i++)
  {
    m[64 * C + i][R] = x[i];
    m[64 * R + i][C] = y[i];
  }
}

// m = transpose(m), computed on 64 x 64 blocks:
// block (R, C) of transpose(m) = transpose(block (C, R) of m),
// where block (R, C) of m is word C of rows 64R, ..., 64R + 63
void gf_mat_rowpar_layout(gf m[AIM3_NUM_BITS_FIELD])
{
  for (size_t R = 0; R < AIM3_NUM_WORDS_FIELD; R++)
  {
    transpose_diag_block(m, R);
    for (size_t C = R + 1; C < AIM3_NUM_WORDS_FIELD; C++)
    {
      transpose_swap_blocks(m, R, C);
    }
  }
}

// XOR the two halves of every 2 * sh-bit lane:
// the result of x goes to the lower halves, that of y to the upper halves
static inline uint64_t parity_merge(uint64_t x, uint64_t y,
                                    unsigned sh, uint64_t lo)
{
  return ((x ^ (x >> sh)) & lo) | ((y ^ (y << sh)) & ~lo);
}

#define PARITY_LEVEL(n, SH, LO)                                   \
  for (size_t i = 0; i < (n); i++)                                \
  {                                                               \
    s[i] = parity_merge(s[i], s[i + (n)], (SH), (LO));            \
  }

// bit j of the result = parity(s[j])
static uint64_t parity_64x64(uint64_t s[64])
{
  PARITY_LEVEL(32, 32, 0x00000000FFFFFFFFULL)
  PARITY_LEVEL(16, 16, 0x0000FFFF0000FFFFULL)
  PARITY_LEVEL( 8,  8, 0x00FF00FF00FF00FFULL)
  PARITY_LEVEL( 4,  4, 0x0F0F0F0F0F0F0F0FULL)
  PARITY_LEVEL( 2,  2, 0x3333333333333333ULL)
  PARITY_LEVEL( 1,  1, 0x5555555555555555ULL)
  return s[0];
}

#undef PARITY_LEVEL

// c = sum_i a[i] * b[i], where p = transpose(b):
// bit r of c = parity(a & p[r])
void gf_mat_vec_mul_rowpar(gf c, const gf a, const gf p[AIM3_NUM_BITS_FIELD])
{
  gf a_copy;
  gf out;
  uint64_t s[64];

  gf_copy(a_copy, a);

  for (size_t w = 0; w < AIM3_NUM_WORDS_FIELD; w++)
  {
    for (size_t j = 0; j < 64; j++)
    {
      const uint64_t *row = p[64 * w + j];
      uint64_t acc = 0;
      for (size_t k = 0; k < AIM3_NUM_WORDS_FIELD; k++)
      {
        acc ^= a_copy[k] & row[k];
      }
      s[j] = acc;
    }
    out[w] = parity_64x64(s);
  }

  gf_copy(c, out);
}

// c += sum_i a[i] * b[i], where p = transpose(b)
void gf_mat_vec_mul_rowpar_add(gf c, const gf a,
                               const gf p[AIM3_NUM_BITS_FIELD])
{
  gf r;
  gf_mat_vec_mul_rowpar(r, a, p);
  gf_add(c, c, r);
}
