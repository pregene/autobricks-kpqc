/*
 * test_sampler.c — Statistical + security-proof verification of HAETAE Gaussian
 * sampler.
 *
 * Tests 1-3: CDT83 table and the CDT lookup sample_gauss83 of the library,
 *            fed by a xoshiro256** PRNG.
 *   (1) CDT83 monotonicity
 *   (2) Per-k chi-squared goodness-of-fit (D_{Z+,16}, k=0..14 + tail)
 *   (3) E[X] and E[X²] vs discrete half-Gaussian theory
 *
 * Test 4: Full sampler via HAETAE library (sample_gauss).
 *   (4) Acceptance rate of sample_gauss_sigma76
 *       Expected: Z_accept ≈ 1 − P_CDT[0]/2 ≈ 0.9757
 *
 * Test 5: Security proof conditions for approx_exp (direct R_α bound).
 *   [C1] Ceiling property: P(xi) ≥ f(xi) for all xi ∈ [0, X_max]
 *        Phase 1: exhaustive xi ∈ [0, 2^28] (~268M values)
 *        Phase 2: dense octave scan xi ∈ [2^28, X_max] (2M pts/octave)
 *   [C2] K₁ = -log₂(max (P-f)/f) ≥ K_req = 44.022
 *   [C3] R_511 - 1 ≤ 1/(4Q),  Q ≤ 2^{78.05}
 *
 * The CDT, sample_gauss83 and approx_exp are static in src/sampler.c, so the
 * test includes that file instead of keeping copies of them. The PRNG has a
 * fixed seed, so the test is deterministic.
 *
 * Built as haetae-mode5-test-sampler and run in CI.
 */

#include "fixpoint.h"
#include "params.h"
#include "sampler.h"
#include "symmetric.h"

// the tables and static functions under test
#include "../src/sampler.c"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ─── xoshiro256** PRNG (for CDT-direct tests) ──────────────────────────── */
static uint64_t xstate[4];

// fixed seed: the test is deterministic
static void xseed(void) {
  xstate[0] = UINT64_C(0x48414554414553ab);
  xstate[1] = UINT64_C(0x9e3779b97f4a7c15);
  xstate[2] = UINT64_C(0xbf58476d1ce4e5b9);
  xstate[3] = UINT64_C(0x94d049bb133111eb);
}

static inline uint64_t rotl64(uint64_t x, int k) {
  return (x << k) | (x >> (64 - k));
}

static uint64_t xrand(void) {
  uint64_t r = rotl64(xstate[1] * 5, 7) * 9;
  uint64_t t = xstate[1] << 17;
  xstate[2] ^= xstate[0];
  xstate[3] ^= xstate[1];
  xstate[1] ^= xstate[2];
  xstate[0] ^= xstate[3];
  xstate[2] ^= t;
  xstate[3] = rotl64(xstate[3], 45);
  return r;
}

/* ─── random bytes from the PRNG ────────────────────────────────────────── */
static void fill_xrand(uint8_t *buf, size_t n) {
  for (size_t i = 0; i < n; i += 8) {
    uint64_t r = xrand();
    for (size_t j = 0; j < 8 && i + j < n; j++)
      buf[i + j] = (uint8_t)(r >> (8 * j));
  }
}

/* ─── CDT83 entries ───────────────────────────────────────────────────────
 * CDT83[k] = hi * 2^64 + CDT83_LO[k]. src/sampler.c stores the upper 19 bits
 * hi only for the first CDTHILEN entries; those of the others are 2^19 - 1.
 * No 128-bit integers, which 32-bit targets do not have. */
static uint64_t cdt83_hi(unsigned k) {
  return (k < CDTHILEN) ? CDT83_HI[k] : UINT64_C(0x7ffff);
}

/* CDT83[a] < CDT83[b] */
static int cdt83_lt(unsigned a, unsigned b) {
  const uint64_t ha = cdt83_hi(a), hb = cdt83_hi(b);
  return ha < hb || (ha == hb && CDT83_LO[a] < CDT83_LO[b]);
}

/* ─── theoretical D_{Z+,16} probabilities ──────────────────────────────── */
static double theory_prob(int k) {
  static double Z_half = 0.0;
  if (Z_half == 0.0)
    for (int j = 0; j < 10000; j++)
      Z_half += exp(-(double)j * j / 512.0);
  return exp(-(double)k * k / 512.0) / Z_half;
}

/* ─── Test 1: CDT83 monotonicity ────────────────────────────────────────── */
static int test_cdt_monotonicity(void) {
  printf("=== Test 1: CDT83 Monotonicity ===\n");
  int ok = 1;
  for (unsigned i = 1; i < CDTLEN; i++) {
    if (cdt83_lt(i, i - 1)) {
      printf("  FAIL: CDT83[%u] < CDT83[%u]\n", i, i - 1);
      ok = 0;
    }
  }
  // 2^83 - CDT83[CDTLEN - 1]: with hi = 2^19 - 1 this is 2^64 - CDT83_LO,
  // which fits in 64 bits unless CDT83_LO is 0 (then the gap is 2^64)
  const uint64_t last_lo = CDT83_LO[CDTLEN - 1];
  const uint64_t tail_gap =
      (cdt83_hi(CDTLEN - 1) == UINT64_C(0x7ffff) && last_lo != 0)
          ? (uint64_t)0 - last_lo
          : UINT64_MAX;
  printf("  2^83 - CDT83[%d] = %llu (should be ≤ 16)\n", CDTLEN - 1,
         (unsigned long long)tail_gap);
  printf("  Monotonicity: %s\n\n", ok ? "PASS" : "FAIL");
  return ok;
}

/* ─── Tests 2-3: CDT83 chi-squared, E[X], E[X²] ────────────────────────── */
static int test_cdt_stats(void) {
  const long N = 20000000L;
  printf("=== Tests 2-3: CDT83 statistics (N=%ld) ===\n\n", N);

  long cnt[200] = {0};
  long long sum_x = 0, sum_x2 = 0;

  for (long i = 0; i < N; i++) {
    uint64_t rlo = xrand();
    uint32_t rhi = (uint32_t)(xrand() & UINT32_C(0x7FFFF));
    uint64_t x = sample_gauss83(rlo, rhi);
    if (x < 200)
      cnt[x]++;
    sum_x += (long long)x;
    sum_x2 += (long long)(x * x);
  }

  printf("=== Test 2: Per-k chi-squared (k=0..14 + tail) ===\n");
  printf("  %-4s  %-12s  %-12s  %8s\n", "k", "empirical", "theory", "pull(σ)");

  double chi2 = 0.0;
  int dof = 0;
  for (int k = 0; k <= 14; k++) {
    double p_th = theory_prob(k);
    double p_obs = (double)cnt[k] / N;
    double pull = (p_obs - p_th) / sqrt(p_th * (1.0 - p_th) / N);
    chi2 += pull * pull;
    dof++;
    printf("  k=%-2d  %.8f    %.8f    %+7.2f\n", k, p_obs, p_th, pull);
  }
  long tail_cnt = 0;
  for (int k = 15; k < 200; k++)
    tail_cnt += cnt[k];
  double p_tail_th = 0.0;
  for (int k = 15; k < 10000; k++)
    p_tail_th += theory_prob(k);
  double p_tail_obs = (double)tail_cnt / N;
  double pull_tail =
      (p_tail_obs - p_tail_th) / sqrt(p_tail_th * (1.0 - p_tail_th) / N);
  chi2 += pull_tail * pull_tail;
  dof++;
  printf("  k≥15  %.8f    %.8f    %+7.2f\n", p_tail_obs, p_tail_th, pull_tail);

  double chi2_thresh = dof + 4.0 * sqrt(2.0 * dof);
  printf("\n  chi²(%d dof) = %.2f  (PASS if < %.1f)\n", dof, chi2, chi2_thresh);
  int chi2_ok = (chi2 < chi2_thresh);
  printf("  Chi-squared: %s\n\n", chi2_ok ? "PASS" : "FAIL");

  /* Discrete half-Gaussian theory moments */
  double Z_half = 0.0;
  for (int k = 0; k < 10000; k++)
    Z_half += exp(-(double)k * k / 512.0);
  double EX_th = 0.0, EX2_th = 0.0, EX4_th = 0.0;
  for (int k = 0; k < 10000; k++) {
    double pk = exp(-(double)k * k / 512.0) / Z_half;
    EX_th += k * pk;
    EX2_th += (double)k * k * pk;
    EX4_th += (double)k * k * k * k * pk;
  }

  double EX_obs = (double)sum_x / N;
  double EX2_obs = (double)sum_x2 / N;
  double pull_EX = (EX_obs - EX_th) / sqrt((EX2_th - EX_th * EX_th) / N);
  double pull_EX2 = (EX2_obs - EX2_th) / sqrt((EX4_th - EX2_th * EX2_th) / N);

  printf("=== Test 3: Moments (discrete half-Gaussian) ===\n");
  printf("  E[X]:  obs=%.6f  theory=%.6f  pull=%+.2fσ  %s\n", EX_obs, EX_th,
         pull_EX, fabs(pull_EX) < 4.0 ? "PASS" : "FAIL");
  printf("  E[X²]: obs=%.6f  theory=%.6f  pull=%+.2fσ  %s\n\n", EX2_obs, EX2_th,
         pull_EX2, fabs(pull_EX2) < 4.0 ? "PASS" : "FAIL");

  return chi2_ok && fabs(pull_EX) < 4.0 && fabs(pull_EX2) < 4.0;
}

/* ─── discrete half-Gaussian (for acceptance rate test) ─────────────────── */
static double Z_half_g = 0.0;
static double rho_k(int k) { return exp(-(double)k * k / 512.0); }
static double p_cdt(int k) {
  if (Z_half_g == 0.0)
    for (int j = 0; j < 10000; j++)
      Z_half_g += rho_k(j);
  return rho_k(k) / Z_half_g;
}

/* ─── Test 4: acceptance rate ───────────────────────────────────────────── */
static int test_acceptance_rate(void) {
  printf("=== Test 4: Acceptance rate of sample_gauss_sigma76 ===\n");

  const size_t N_TRIALS = 2000000;
  const size_t BUFSIZE = N_TRIALS * GAUSS_RAND_BYTES;
  uint8_t *buf = malloc(BUFSIZE);
  if (!buf) {
    fprintf(stderr, "OOM\n");
    exit(1);
  }
  fill_xrand(buf, BUFSIZE);

  fp96_76 *out = calloc(N_TRIALS, sizeof(fp96_76));
  fp96_76 sqsum = {{0, 0}};

  long accepted = sample_gauss(out, &sqsum, buf, BUFSIZE, N_TRIALS + 1, 0);
  double rate = (double)accepted / N_TRIALS;
  double z_accept_th = 1.0 - 0.5 * p_cdt(0);
  double pull =
      (rate - z_accept_th) / sqrt(z_accept_th * (1.0 - z_accept_th) / N_TRIALS);

  printf("  Trials      = %zu\n", N_TRIALS);
  printf("  Accepted    = %ld\n", accepted);
  printf("  Accept rate = %.4f  (theory = %.4f)\n", rate, z_accept_th);
  printf("  Pull        = %+.2fσ  %s\n\n", pull,
         fabs(pull) < 5.0 ? "PASS" : "FAIL");

  free(buf);
  free(out);
  return fabs(pull) < 5.0;
}

/* ─── Test 5: R_α proof conditions ─────────────────────────────────────── */
#define T5_XMAX                                                                \
  UINT64_C(0xa68000000000) /* floor(333/512 * 2^48): max xi in domain          \
                            */
#define T5_ALPHA 511       /* Rényi order = 2λ-1, λ=256 */
#define T5_LOG2_Q 78.05    /* log₂(Q), Q = Q_sign × M × (nk+2) */
#define T5_OCTAVE_N UINT64_C(2000000) /* dense sampling: 2M pts per octave */
#define T5_SCALE ((double)(UINT64_C(1) << 48))

static int test_Ralpha_proof(void) {
  printf("=== Test 5: R_α proof conditions (approx_exp) ===\n\n");

  double alpha = (double)T5_ALPHA;
  double log2_Q = T5_LOG2_Q;
  double K_req = 0.5 * (1.0 + log2(alpha - 1.0) + log2_Q);
  double one_over_4Q = pow(2.0, -(2.0 + log2_Q));

  printf("  α=%d, log₂(Q)=%.2f, K_req=%.4f, 1/(4Q)=%.4e\n\n", T5_ALPHA, log2_Q,
         K_req, one_over_4Q);

  /* Phase 1: exhaustive xi ∈ [1, 2^28] */
  double max_c1_p1 = 0.0;
  uint64_t under_p1 = 0;
  printf("  [Phase 1] Exhaustive xi ∈ [0, 2^28]  (%u values) ...\n",
         (UINT32_C(1) << 28) + 1);
  fflush(stdout);
  // xi = 0 included: approx_exp(0) = 2^48 + 1 (c_0 lifted by 1 for the
  // ceiling property), relative excess 2^-48
  for (uint64_t xi = 0; xi <= (UINT64_C(1) << 28); xi++) {
    double fz = exp(-(double)xi / T5_SCALE);
    double pz = (double)approx_exp(xi) / T5_SCALE;
    if (pz < fz - 0.5 / T5_SCALE)
      under_p1++;
    double c1 = (pz - fz) / fz;
    if (c1 > max_c1_p1)
      max_c1_p1 = c1;
  }
  double K1_p1 = (max_c1_p1 > 0) ? -log2(max_c1_p1) : 300.0;
  printf("  Phase 1: K₁=%.4f, under-accepts=%llu\n\n", K1_p1,
         (unsigned long long)under_p1);

  /* Phase 2: dense octave scan xi ∈ [2^28, X_max] */
  double max_c1_p2 = 0.0;
  uint64_t under_p2 = 0;
  printf(
      "  [Phase 2] Dense octave scan xi ∈ [2^28, X_max]  (%llu pts/oct) ...\n",
      (unsigned long long)T5_OCTAVE_N);
  for (int oct = 28; oct <= 47; oct++) {
    uint64_t lo = (UINT64_C(1) << oct);
    uint64_t hi = (oct < 47) ? (UINT64_C(1) << (oct + 1)) - 1 : T5_XMAX;
    if (lo > T5_XMAX)
      break;
    if (hi > T5_XMAX)
      hi = T5_XMAX;
    uint64_t range = hi - lo + 1;
    uint64_t step = range / T5_OCTAVE_N;
    if (step == 0)
      step = 1;
    double max_c1_oct = 0.0;
    uint64_t under_oct = 0;
    for (uint64_t xi = lo; xi <= hi; xi += step) {
      double fz = exp(-(double)xi / T5_SCALE);
      double pz = (double)approx_exp(xi) / T5_SCALE;
      if (pz < fz - 0.5 / T5_SCALE)
        under_oct++;
      double c1 = (pz - fz) / fz;
      if (c1 > max_c1_oct)
        max_c1_oct = c1;
    }
    double K1o = (max_c1_oct > 0) ? -log2(max_c1_oct) : 300.0;
    printf("  oct=%2d: K₁=%.4f  under=%llu  %s\n", oct, K1o,
           (unsigned long long)under_oct,
           (K1o >= K_req && under_oct == 0) ? "OK" : "*** FAIL ***");
    if (max_c1_oct > max_c1_p2)
      max_c1_p2 = max_c1_oct;
    under_p2 += under_oct;
  }

  /* Final results */
  double max_c1 = (max_c1_p1 > max_c1_p2) ? max_c1_p1 : max_c1_p2;
  double K1 = (max_c1 > 0) ? -log2(max_c1) : 300.0;
  uint64_t total_under = under_p1 + under_p2;
  double Rminus1 = (alpha - 1.0) / 2.0 * pow(2.0, -2.0 * K1);

  int pass_C1 = (total_under == 0);
  int pass_C2 = (K1 >= K_req);
  int pass_C3 = (Rminus1 <= one_over_4Q);

  printf("\n  [C1] Ceiling  — under-accepts=%llu  →  %s\n",
         (unsigned long long)total_under, pass_C1 ? "PASS" : "FAIL");
  printf("  [C2] K₁=%.4f ≥ K_req=%.4f (margin %.4f bits)  →  %s\n", K1, K_req,
         K1 - K_req, pass_C2 ? "PASS" : "FAIL");
  printf("  [C3] R_α-1=%.4e ≤ 1/(4Q)=%.4e (margin %.4f bits)  →  %s\n\n",
         Rminus1, one_over_4Q, log2(one_over_4Q) - log2(Rminus1),
         pass_C3 ? "PASS" : "FAIL");

  return pass_C1 && pass_C2 && pass_C3;
}

/* ─── main ──────────────────────────────────────────────────────────────── */
int main(void) {
  xseed();
  (void)p_cdt(0); /* warm up Z_half_g */

  int ok = 1;
  ok &= test_cdt_monotonicity();
  ok &= test_cdt_stats();
  ok &= test_acceptance_rate();
  ok &= test_Ralpha_proof();

  printf("=== Overall: %s ===\n", ok ? "ALL PASS" : "SOME FAIL");
  return ok ? 0 : 1;
}
