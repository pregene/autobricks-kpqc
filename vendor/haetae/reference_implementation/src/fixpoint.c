// SPDX-License-Identifier: MIT

#include "fixpoint.h"
#include "params.h"

#include <stdint.h>
#include <stdlib.h>

static void __cneg(fp96_76 *x, const uint8_t sign) {
  x->limb48[0] ^= (-(int64_t)sign) & ((UINT64_C(1) << 48) - 1);
  x->limb48[1] ^= -(int64_t)sign;
  x->limb48[0] += sign;
  renormalize(x);
}

static void __copy_cneg(fp96_76 *y, const fp96_76 *x, const uint8_t sign) {
  y->limb48[0] = ((-(int64_t)sign) & ((UINT64_C(1) << 48) - 1)) ^ x->limb48[0];
  ;
  y->limb48[1] = x->limb48[1] ^ (-(int64_t)sign);
  y->limb48[0] += sign;
  renormalize(y);
}

static void fixpoint_mul(fp96_76 *xy, const fp96_76 *x, const fp96_76 *y) {
  uint64_t tmp[2];
  mul48(&xy->limb48[0], x->limb48[0], y->limb48[0]);

  // shift right by 48, rounding
  xy->limb48[0] = xy->limb48[1] + (((xy->limb48[0] >> 47) + 1) >> 1);

  mul48(tmp, x->limb48[0], y->limb48[1]);
  xy->limb48[0] += tmp[0];
  xy->limb48[1] = tmp[1];
  mulacc48(&xy->limb48[0], x->limb48[1], y->limb48[0]);

  // shift right by 28, rounding
  xy->limb48[0] += UINT64_C(1) << 27;
  xy->limb48[0] >>= 28;
  xy->limb48[0] += (xy->limb48[1] << 20) & ((UINT64_C(1) << 48) - 1);
  xy->limb48[1] >>= 28;

  mul64(tmp, x->limb48[1], y->limb48[1]);
  xy->limb48[0] += (tmp[0] << 20) & ((UINT64_C(1) << 48) - 1);
  xy->limb48[1] += (tmp[0] >> 28) + (tmp[1] << 36);

  renormalize(xy);
}

static void fixpoint_unsigned_signed_mul(fp96_76 *xy, const fp96_76 *y) {
  fp96_76 x, z;
  uint8_t sign = (y->limb48[1] >> 63) & 1;
  __copy_cneg(&x, y, sign);
  fixpoint_mul(&z, &x, xy);
  __copy_cneg(xy, &z, sign);
}

static void fixpoint_sub_from_threehalves(fp96_76 *x) {
  __cneg(x, 1);
  x->limb48[1] += UINT64_C(3) << 27; // left shift by 28 would be "3"
  renormalize(x);
}

/*************************************************
 * Name:        fixpoint_square
 *
 * Description: square of a fixed point value. The two intermediate right
 *              shifts truncate, on purpose: the squares of the Gaussian
 *              samples (sample_gauss_sigma76) are computed with this
 *              function, so rounding here would change the outputs. The
 *              rounded variant is fixpoint_square_rnd, used by the Newton
 *              iteration only.
 *
 * Arguments:   - fp96_76 *sqx: pointer to output fixed point
 *              - const fp96_76 *x: pointer to input fixed point
 **************************************************/
void fixpoint_square(fp96_76 *sqx, const fp96_76 *x) {
  uint64_t tmp[2];
  sq48(&sqx->limb48[0], x->limb48[0]);

  // shift right by 48, truncating
  sqx->limb48[0] >>= 48;
  sqx->limb48[0] += sqx->limb48[1];

  // mul
  mul48(tmp, x->limb48[0], x->limb48[1]);
  sqx->limb48[0] += tmp[0] << 1;
  sqx->limb48[1] = tmp[1] << 1;

  // shift right by 28, truncating
  sqx->limb48[0] >>= 28;
  sqx->limb48[0] += (sqx->limb48[1] << 20) & ((UINT64_C(1) << 48) - 1);
  sqx->limb48[1] >>= 28;

  sq64(tmp, x->limb48[1]);
  sqx->limb48[0] += (tmp[0] << 20) & ((UINT64_C(1) << 48) - 1);
  sqx->limb48[1] += (tmp[0] >> 28) + (tmp[1] << 36);

  renormalize(sqx);
}

/*************************************************
 * Name:        fixpoint_square_rnd
 *
 * Description: square of a fixed point value, with the two intermediate
 *              right shifts rounded instead of truncated (fixpoint_square
 *              truncates)
 *
 * Arguments:   - fp96_76 *sqx: pointer to output fixed point
 *              - const fp96_76 *x: pointer to input fixed point
 **************************************************/
static void fixpoint_square_rnd(fp96_76 *sqx, const fp96_76 *x) {
  uint64_t tmp[2];
  sq48(&sqx->limb48[0], x->limb48[0]);

  // shift right by 48, rounding
  sqx->limb48[0] += UINT64_C(1) << 47;
  sqx->limb48[0] >>= 48;
  sqx->limb48[0] += sqx->limb48[1];

  // mul
  mul48(tmp, x->limb48[0], x->limb48[1]);
  sqx->limb48[0] += tmp[0] << 1;
  sqx->limb48[1] = tmp[1] << 1;

  // shift right by 28, rounding
  sqx->limb48[0] += UINT64_C(1) << 27;
  sqx->limb48[0] >>= 28;
  sqx->limb48[0] += (sqx->limb48[1] << 20) & ((UINT64_C(1) << 48) - 1);
  sqx->limb48[1] >>= 28;

  sq64(tmp, x->limb48[1]);
  sqx->limb48[0] += (tmp[0] << 20) & ((UINT64_C(1) << 48) - 1);
  sqx->limb48[1] += (tmp[0] >> 28) + (tmp[1] << 36);

  renormalize(sqx);
}

// invsqrt_start = hex(round(2^76 * sqrt(2^INVSQRT_SHIFT / ((K + L)*N + 2)))),
// the starting value of the rescaled Newton iteration
#if HAETAE_MODE == HAETAE_MODE2
static const fp96_76 invsqrt_start = {
    .limb48 = {UINT64_C(0x1a0823cc4a40), UINT64_C(0xd0e31de)}};
#elif HAETAE_MODE == HAETAE_MODE3
static const fp96_76 invsqrt_start = {
    .limb48 = {UINT64_C(0xcdae3040dde9), UINT64_C(0x1552f6e9)}};
#elif HAETAE_MODE == HAETAE_MODE5
static const fp96_76 invsqrt_start = {
    .limb48 = {UINT64_C(0xe6b96d27883d), UINT64_C(0x134a3563)}};
#endif

/*************************************************
 * Name:        fixpoint_newton_invsqrt_scaled
 *
 * Description: rescaled Newton iteration for the inverse square root:
 *              computes w = 2^(INVSQRT_SHIFT / 2) / sqrt(x). The iteration
 *              runs on xs = x / 2^(INVSQRT_SHIFT + 1), so that all iterates
 *              are close to 1 and every intermediate value keeps about 76
 *              bits of relative precision.
 *
 * Arguments:   - fp96_76 *w: pointer to output fixed point
 *              - const fp96_76 *x: pointer to input fixed point (normalized)
 **************************************************/
void fixpoint_newton_invsqrt_scaled(fp96_76 *w, const fp96_76 *x) {
  fp96_76 xs, tmp, tmp2;
  const unsigned int s = INVSQRT_SHIFT + 1;

  // xs = round(x / 2^(INVSQRT_SHIFT + 1)): the halved and rescaled input,
  // with a single rounding
  xs.limb48[0] = (x->limb48[0] + (UINT64_C(1) << (s - 1))) >> s;
  xs.limb48[0] += (x->limb48[1] << (48 - s)) & ((UINT64_C(1) << 48) - 1);
  xs.limb48[1] = x->limb48[1] >> s;
  renormalize(&xs);

  *w = invsqrt_start;
  for (int i = 0; i < 7; i++) {
    fixpoint_square_rnd(&tmp, w);           // tmp = w^2
    fixpoint_mul(&tmp2, &xs, &tmp);         // tmp2 = xs * w^2
    fixpoint_sub_from_threehalves(&tmp2);   // tmp2 = 3/2 - xs * w^2
    fixpoint_unsigned_signed_mul(w, &tmp2); // w = w * (3/2 - xs * w^2)
  }
}

int32_t fixpoint_mul_rnd13(const fp96_76 *x, const fp96_76 *y,
                           const uint8_t sign) {
  int64_t res;
  fp96_76 tmp;
  fixpoint_mul(&tmp, x, y);
  res = (tmp.limb48[1] + (UINT64_C(1) << 14)) >> 15; // rounding
  return (1 - 2 * (int32_t)sign) * res;
}
