# Autobricks KpqC Test Cases

This document defines the complete functional and performance test scope for
Autobricks KpqC 1.0.2. Test evidence and measured results are recorded in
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

## Version 1.0.2 acceptance cases

Each procedure applies to all compatible profiles and records the selected
OpenSSL header/runtime pair, commit and evidence log.

| ID | Objective and procedure | Expected result and evidence |
| --- | --- | --- |
| TC-013 | Build with OpenSSL 3.5 and 3.6; verify version, exact algorithm names, and adapter/header incremental rebuilds. | Both runtimes report 1.0.2 and all 16 names; rebuild evidence is retained. |
| TC-014 | Reconcile the four manifest records, licenses, archive hashes and local patch files. | Every imported source and patch is attributable; manifest/patch check output is evidence. |
| TC-015 | Regenerate the pinned KAT response files for all profiles with `scripts/kat.sh`. | Sixteen profiles match byte-for-byte with zero omissions or mismatches. |
| TC-016 | Export, import and re-export raw public bytes for every profile. | Re-export is byte-identical; benchmark `public_exchange=PASS` is evidence. |
| TC-017 | Request private/keypair transfer and attempt private operations with public-only keys. | Transfer, signing and decapsulation fail without private output. |
| TC-018 | Submit missing, duplicate, wrong-type/length and wrong-profile key input. | Invalid input is rejected without changing a valid key. |
| TC-019 | Exchange signature public keys between exec-created processes for every 3.5/3.6 direction. | Nine profiles verify valid data and reject altered data and unrelated keys. |
| TC-020 | Exchange KEM public keys between exec-created processes for every version direction. | Seven profiles agree; malformed/altered ciphertext follows the recorded rejection rule. |
| TC-021 | Inject entropy and allocation failures with bounded execution, then retry healthy operations. | No partial secret or hang; subsequent operations succeed. |
| TC-022 | Run 2, 4, 8, 16 and 32 independent workers across all profiles. | No corruption, hang or unexpected failure; worker output is evidence. |
| TC-023 | Run C adapters, dispatcher and vendored code with ASan and UBSan. | No unresolved sanitizer finding; unavailable race coverage is recorded separately. |
| TC-024 | Run 1,000 benchmark samples for every profile on each recorded runtime. | Per run: 16,000 sample rows, 48 summaries and 16 functional results. |

## Version 1.0.3 secure communication cases

| ID | Objective and procedure | Expected result and evidence |
| --- | --- | --- |
| TC-025 | Issue recipient KEM and sender signature key pairs, exchange only public keys between independent processes, derive a per-message key and send an authenticated AES-256-GCM ciphertext. | All seven KEM profiles decrypt the exact binary message; altered GCM tags fail; every transcript has a valid KpqC signature. |
| TC-026 | Issue an RSA-3072 private key and derived public key with the OpenSSL default provider, encrypt with RSA-OAEP SHA-256 and decrypt with the private key. | Plaintext matches byte-for-byte and an unrelated private key is rejected. |
| TC-027 | Create a one-day self-signed X.509 CA test certificate from the RSA key, verify it and compare its public key with the issued public key. | Certificate verification and public-key comparison pass. This is not a KpqC certificate. |

## Completion rule

The final result is `PASS` only when TC-001 through TC-027 pass and every
applicable profile is present. Build success alone is not functional proof.
