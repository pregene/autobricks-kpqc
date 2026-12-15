# Autobricks KpqC Test Cases

This document defines the complete functional and performance test scope for
Autobricks KpqC 1.0.1. Test evidence and measured results are recorded in
`REPORT.md`.

## Profile matrix

| Family | Operation | Profiles |
| --- | --- | --- |
| AIMer | Signature | 128f, 128s, 192f, 192s, 256f, 256s |
| HAETAE | Signature | 2, 3, 5 |
| NTRU+ | KEM | 768, 864, 1152 |
| SMAUG-T | KEM | 1, 3, 5, T |

Every applicable test below must run for every profile in this matrix. A test
run is incomplete when any listed profile is skipped.

## TC-001 — Pinned upstream source

- Objective: prove that each vendored source tree is the recorded upstream
  HEAD and has not changed after acquisition.
- Preconditions: `vendor/manifest.json` and all four source trees exist.
- Procedure: verify repository URL, commit ID, archive SHA-256, extraction
  directory, license file and enabled profile list.
- Expected result: every recorded value matches the checked-in material.
- Evidence: manifest validation output and repository diff check.

## TC-002 — Native adapters and entropy failure

- Objective: prove that the Rust library and native adapters handle successful
  operations, malformed input and entropy failure safely.
- Preconditions: Rust 1.85 or later, a C11 compiler and OpenSSL 3.5 headers and
  libraries.
- Procedure: run `cargo test` with successful and failing entropy callbacks.
- Expected result: all native tests pass; failed randomized operations do not
  return partial secret material.
- Evidence: Rust unit-test output.

## TC-003 — Build, provider loading and discovery

- Objective: prove that all native profile variants and the OpenSSL provider
  build and load with OpenSSL 3.5.
- Procedure: build release mode, load the resulting shared object, and query
  provider, key-manager, signature and KEM lists.
- Expected result: the provider is active and all 16 profiles are discoverable.
- Evidence: build log and OpenSSL list output.

## TC-004 — Signature key generation

- Objective: verify signature key generation and measure its cost.
- Procedure: generate 1,000 independent keys for every AIMer and HAETAE
  profile through OpenSSL EVP.
- Expected result: all generations succeed; each sample is printed and final
  min, median, mean, p95 and max times are reported.
- Evidence: `keygen_us` sample and summary records.

## TC-005 — Signature generation and verification

- Objective: verify complete signature operation behavior.
- Procedure: for every signature profile, sign the fixed binary-safe test
  message and verify it 1,000 times through OpenSSL EVP.
- Expected result: every valid signature verifies; signature size and separate
  sign and verify timing statistics are reported.
- Evidence: sample, summary, size and `valid_signature=PASS` records.

## TC-006 — Signature tamper rejection

- Objective: ensure a modified signature is not accepted.
- Procedure: flip one bit in a valid signature and verify it with the matching
  public key for every signature profile.
- Expected result: verification does not return success.
- Evidence: `tampered_signature=PASS` for every signature profile.

## TC-007 — KEM key generation

- Objective: verify KEM key generation and measure its cost.
- Procedure: generate 1,000 independent keys for every NTRU+ and SMAUG-T
  profile through OpenSSL EVP.
- Expected result: all generations succeed and complete timing statistics are
  reported per profile.
- Evidence: `keygen_us` sample and summary records.

## TC-008 — KEM encapsulation and decapsulation

- Objective: verify the complete KEM exchange.
- Procedure: encapsulate and decapsulate 1,000 times per KEM profile and compare
  the two shared secrets with a constant-time comparison.
- Expected result: lengths match and all shared secrets are identical; separate
  encapsulation and decapsulation statistics are reported.
- Evidence: sample, summary, size and `shared_secret_match=PASS` records.

## TC-009 — KEM malformed input behavior

- Objective: verify rejection or implicit-rejection behavior for invalid KEM
  input without disclosing the valid shared secret.
- Procedure: flip one ciphertext bit and confirm the resulting secret differs;
  then submit a ciphertext one byte shorter than the required size.
- Expected result: a modified ciphertext never reproduces the valid secret and
  an invalid ciphertext length is rejected.
- Evidence: `tampered_ciphertext=PASS invalid_length=PASS` per KEM profile.

## TC-010 — Provider and CLI failure paths

- Objective: verify actionable failure behavior.
- Procedure: run without a provider path, with an absent provider, with an
  unsupported argument and with invalid sample counts; also run `--help` and
  `--version`.
- Expected result: invalid invocations fail with a defined KPQC error code;
  help and version follow the Autobricks banner contract.
- Evidence: validation-runner exit statuses and output assertions.

## TC-011 — Performance report and bottleneck analysis

- Objective: identify the expensive operation in each profile and family.
- Procedure: calculate min, median, mean, p95 and max independently for keygen,
  sign, verify, encapsulate and decapsulate as applicable, using 1,000 samples.
- Expected result: `REPORT.md` records every mean and identifies the highest
  mean operation per profile and across each family. No operation is combined
  into a single family-wide average.
- Evidence: benchmark summary records and the analysis in `REPORT.md`.

## TC-012 — Panic gate

- Objective: prevent an uncontrolled Rust panic, process abort or signal exit
  from crossing the distributed executable or provider boundary.
- Procedure: verify the release panic strategy; audit production Rust for
  direct panic, unwrap, expect, todo and unimplemented calls; compare the exact
  distributed binary version and help banners; exercise invalid arguments and
  an absent provider with defined exit statuses; and execute all 16 profiles.
- Expected result: production source contains no direct panic path, invalid
  input terminates with its defined status, and every profile completes without
  SIGABRT or another signal termination.
- Evidence: `scripts/panic-gate.sh` PG-001 through PG-005 output.

## Completion rule

The final result is `PASS` only when TC-001 through TC-012 pass and every
applicable profile is present. Build success alone is not functional proof.
