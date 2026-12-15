# Autobricks KpqC Test Report

## Result

**DEVELOPMENT CANDIDATE — OPEN.** Version 1.0.3 adds signed KpqC KEM plus
AES-256-GCM message exchange and RSA/X.509 integration tests. The prior 1.0.1
1,000-sample result remains below as a performance baseline. A new 1.0.2
1,000-sample run, complete invalid-import/fault-injection coverage, shared-key
race coverage and final sanitizer rerun are not yet recorded, so the candidate
must not be reported as a complete PASS.

- Test dates: 2026-12-15 through 2026-12-16 (Asia/Seoul)
- Product under test: Autobricks KpqC 1.0.3
- Baseline commit: `49091b96f5c57725fcee6db8021c305401bd0292`
- Test specification: `TESTCASE.md` TC-001 through TC-027

## Version 1.0.3 secure communication evidence

| Case | Result | Evidence |
| --- | --- | --- |
| TC-025 | PASS on OpenSSL 3.5.10 and 3.6.5 | Seven independent-process KEM profiles issued recipient keys, exchanged public keys, decrypted signed AES-256-GCM messages and rejected altered tags. |
| TC-026 | PASS on OpenSSL 3.5.10 and 3.6.5 | RSA-3072 OAEP/SHA-256 public encryption and private decryption matched; an unrelated private key was rejected. |
| TC-027 | PASS on OpenSSL 3.5.10 and 3.6.5 | Self-signed X.509 verification passed and the certificate public key matched the issued RSA public key. This is default-provider RSA evidence, not KpqC certificate support. |

## Version 1.0.2 evidence status

| Cases | Status | Evidence / limitation |
| --- | --- | --- |
| TC-001–TC-012 | PASS on the recorded 1.0.1 baseline | Existing full validation and 1,000-sample evidence below; regression validation was also run during 1.0.2 development. |
| TC-013 | PASS | OpenSSL 3.5.10 and 3.6.5 full validators pass; adapter-only and header-only touches each produced a Cargo `Dirty` rebuild without cleaning. |
| TC-014–TC-015 | PASS | Four manifest records and reproducible HAETAE/SMAUG-T patches are present; KAT result: 16 profiles, zero mismatches. |
| TC-016–TC-017 | PASS | All benchmark profiles report `public_exchange=PASS`; private/keypair export and public-only private operations are rejected. |
| TC-018 | PARTIAL | Length and private-selection checks pass; the complete missing/duplicate/wrong-type/wrong-profile matrix remains open. |
| TC-019–TC-020 | PASS | Independent exec-created process pairs passed 3.5→3.5, 3.5→3.6, 3.6→3.5 and 3.6→3.6. |
| TC-021 | PARTIAL | Existing entropy failure test passes; later-request entropy and allocation fault injection remain open. |
| TC-022 | PARTIAL | Independent-context worker counts 2, 4, 8, 16 and 32 pass; shared read-only key and race-detector coverage remain open. |
| TC-023 | PARTIAL | ASan/UBSan found and prompted fixes for HAETAE zero-length context copies and SMAUG-T signed shifts; the final 16-profile run has no unresolved finding. ThreadSanitizer is not yet run. |
| TC-024 | NOT RUN for 1.0.2 | The 16,000-row results below are the 1.0.1 baseline, not 1.0.2 evidence. |

The provider artifact produced during the OpenSSL 3.5.10 and 3.6.5 checks was
byte-identical (`812e09ee1773f5ce6bf17b4d3d422fb72a8c30c718cef36a5c29865af8cf6d0d`).
The two installations use `lib` and `lib64` respectively, exercising both
supported layouts.

## Environment

| Item | Value |
| --- | --- |
| Runtime | WSL2, Linux 6.18.58.1-microsoft-standard-WSL2, x86-64 |
| CPU | Intel Core i9-13900F, 16 cores / 32 logical CPUs |
| OpenSSL | 3.5.10, 1 Dec 2026, user-local prefix |
| Rust | rustc 1.89.0 |
| C compiler | GCC 11.4.0, C11 mode |
| Build | Cargo release, LTO, one codegen unit |
| Clock | `CLOCK_MONOTONIC` |
| Samples | 1,000 per profile; no profile omitted |

The benchmark loads `autobricks-kpqc.so` dynamically through the OpenSSL 3.5
provider interface. Times include the corresponding EVP operation setup call
and are reported in microseconds. They do not combine unrelated operations.

## Commands

```sh
OPENSSL_PREFIX=<OpenSSL 3.5.10 installation prefix>

scripts/validate.sh \
    --openssl-prefix "$OPENSSL_PREFIX"

LD_LIBRARY_PATH="$OPENSSL_PREFIX/lib" \
    bin/bm-kpqc \
    --provider-path ./bin/providers \
    --samples 1000
```

## Functional results

| Scope | Profiles | Result |
| --- | ---: | --- |
| Provider load and algorithm discovery | 16 | PASS |
| Signature keygen, sign and valid verification | 9 | PASS |
| Modified-signature rejection | 9 | PASS |
| KEM keygen, encapsulation, decapsulation and secret match | 7 | PASS |
| Modified-ciphertext rejection or alternate-secret behavior | 7 | PASS |
| Invalid ciphertext-length rejection | 7 | PASS |
| Native malformed-input and entropy-failure tests | 4 baseline adapters | PASS |
| Missing-provider and CLI help/version paths | applicable paths | PASS |
| Panic gate PG-001 through PG-005 | release runtime boundary | PASS |

For modified KEM ciphertext, both permitted secure outcomes are accepted: an
explicit decapsulation failure, or successful implicit rejection producing a
secret different from the valid exchange. Reproducing the valid secret fails
the test.

## Version 1.0.1 signature performance baseline

Each timing cell is `min / median / mean / p95 / max` in microseconds.

| Profile | Key generation | Sign | Verify | Signature bytes |
| --- | --- | --- | --- | ---: |
| AIMer-128f | 60.13 / 64.16 / 66.53 / 73.07 / 197.83 | 893.61 / 967.36 / 990.21 / 1108.84 / 1772.76 | 753.27 / 815.55 / 835.00 / 933.41 / 1439.97 | 6,944 |
| AIMer-128s | 60.15 / 62.07 / 64.68 / 73.37 / 196.51 | 6962.08 / 7456.09 / 7516.29 / 7981.83 / 8951.16 | 6403.51 / 6879.78 / 6912.45 / 7281.20 / 8572.66 | 4,704 |
| AIMer-192f | 167.83 / 179.87 / 184.16 / 212.52 / 366.14 | 2739.94 / 2948.66 / 2976.65 / 3168.21 / 3955.66 | 2424.41 / 2575.86 / 2596.42 / 2791.46 / 3546.40 | 15,408 |
| AIMer-192s | 167.39 / 176.31 / 182.29 / 228.40 / 527.46 | 20827.16 / 22350.57 / 22411.82 / 23252.76 / 30893.78 | 19313.49 / 20835.86 / 20863.43 / 21562.38 / 23478.76 | 10,320 |
| AIMer-256f | 453.22 / 504.93 / 517.99 / 601.48 / 899.61 | 6023.73 / 6532.25 / 6572.05 / 6929.86 / 8692.43 | 4886.16 / 5371.61 / 5410.94 / 5737.44 / 7255.53 | 31,360 |
| AIMer-256s | 453.17 / 504.75 / 519.44 / 599.12 / 1028.31 | 45078.19 / 48486.16 / 48480.86 / 50409.06 / 57147.45 | 40060.84 / 42560.55 / 42556.92 / 44036.66 / 49370.54 | 20,224 |
| HAETAE-2 | 27.04 / 130.60 / 181.48 / 518.42 / 1202.18 | 116.29 / 411.37 / 626.26 / 1821.14 / 4382.18 | 29.14 / 30.43 / 32.28 / 38.10 / 174.18 | 1,474 |
| HAETAE-3 | 47.27 / 196.21 / 294.16 / 818.55 / 2377.86 | 180.76 / 523.64 / 778.28 / 2162.70 / 4918.27 | 49.62 / 51.85 / 53.90 / 61.42 / 213.67 | 2,349 |
| HAETAE-5 | 60.31 / 196.56 / 253.51 / 662.73 / 1288.87 | 213.36 / 777.77 / 1136.48 / 3030.28 / 7989.94 | 58.41 / 62.90 / 65.30 / 75.76 / 150.94 | 2,948 |

## Version 1.0.1 KEM performance baseline

Each timing cell is `min / median / mean / p95 / max` in microseconds.

| Profile | Key generation | Encapsulate | Decapsulate | Ciphertext / secret bytes |
| --- | --- | --- | --- | ---: |
| NTRUplus-768 | 25.96 / 26.30 / 27.04 / 29.13 / 131.84 | 12.60 / 13.18 / 14.17 / 16.59 / 114.57 | 13.49 / 13.95 / 15.23 / 19.56 / 106.82 | 1,152 / 32 |
| NTRUplus-864 | 30.95 / 31.29 / 33.31 / 41.30 / 129.51 | 15.46 / 16.18 / 16.44 / 17.29 / 96.26 | 16.88 / 17.67 / 18.13 / 18.84 / 94.38 | 1,296 / 32 |
| NTRUplus-1152 | 38.05 / 40.48 / 46.89 / 69.31 / 158.94 | 18.57 / 19.11 / 19.61 / 20.61 / 73.34 | 20.22 / 20.82 / 21.39 / 22.53 / 75.08 | 1,728 / 32 |
| SMAUG-T-1 | 17.43 / 17.89 / 18.33 / 19.31 / 113.78 | 14.85 / 15.24 / 15.56 / 17.30 / 51.85 | 19.77 / 20.43 / 21.02 / 24.02 / 107.88 | 672 / 32 |
| SMAUG-T-3 | 33.23 / 34.20 / 34.89 / 38.78 / 133.01 | 29.02 / 30.03 / 31.00 / 35.30 / 154.10 | 37.61 / 38.86 / 39.80 / 44.82 / 141.16 | 992 / 32 |
| SMAUG-T-5 | 48.84 / 50.10 / 51.73 / 58.59 / 210.56 | 47.44 / 48.47 / 49.89 / 57.01 / 118.15 | 58.85 / 59.93 / 61.33 / 69.34 / 175.56 | 1,376 / 32 |
| SMAUG-T-T | 17.39 / 17.69 / 18.06 / 18.44 / 75.76 | 14.55 / 14.80 / 15.19 / 17.02 / 71.51 | 19.46 / 19.93 / 20.55 / 23.38 / 127.32 | 608 / 32 |

## Bottleneck analysis

- AIMer is dominated by signing, followed closely by verification. AIMer-256s
  is the overall slowest profile: mean sign time is 48,480.86 us and mean
  verify time is 42,556.92 us. Key generation is only 519.44 us on average.
- The AIMer `s` variants trade smaller signatures for substantially higher
  sign and verify time than their same-bit `f` variants.
- HAETAE is dominated by signing. Verification remains between 32.28 us and
  65.30 us mean, while signing ranges from 626.26 us to 1,136.48 us mean.
  The wide sign-time tail is visible in the p95 values.
- NTRU+ spends the most mean time in key generation at every parameter size;
  encapsulation is the least expensive step.
- SMAUG-T-1 and SMAUG-T-T are dominated by decapsulation. SMAUG-T-3 and
  SMAUG-T-5 also have decapsulation as the largest exchange step, although
  key generation is close.
- Across all measured operations, AIMer-256s signing is the primary bottleneck.

## Evidence and limitations

- The final log contained exactly 1,000 sample records for each of the 16
  profiles; count checks found no missing profile.
- `cargo test`, shell syntax validation, JSON parsing and `git diff --check`
  passed.
- HAETAE and SMAUG-T warning causes were corrected as recorded local patches.
  Native C compilation treats warnings as errors, and the final validation log
  contains no compiler warning.
- Results describe this test environment and are not a cross-machine hardware
  comparison.
