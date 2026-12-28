# Autobricks KpqC Test Cases

This document defines the complete functional and performance test scope for
Autobricks KpqC 1.0.14. See [TC-057](test/TC-057-openssl-compatibility.md) for source compatibility and [TC-058](test/TC-058-binary-matrix.md) for packaged binary compatibility. Test evidence and measured results are recorded in
`REPORT.md`.

See [TC-059](test/TC-059-stream.md) for streaming signature regression and
[TC-060](test/TC-060-package-boundary.md) for package isolation.
[TC-061](test/TC-061-provider-post.md) covers module integrity and startup tests.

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
  revision with only the recorded local patches applied.
- Preconditions: `vendor/manifest.json` and all four source trees exist.
- Procedure: verify source URL, commit or distribution version, archive SHA-256, extraction
  directory, license file and enabled profile list.
- Expected result: every recorded value matches the checked-in material.
- Evidence: manifest validation output and repository diff check.

## TC-002 — Native adapters and entropy failure

- Objective: prove that the Rust library and native adapters handle successful
  operations, malformed input and entropy failure safely.
- Preconditions: Rust 1.85 or later, a C11 compiler and OpenSSL 3.0 through 3.6 headers and
  libraries.
- Procedure: run `cargo test` with successful and failing entropy callbacks.
- Expected result: all native tests pass; failed randomized operations do not
  return partial secret material.
- Evidence: Rust unit-test output.

## TC-003 — Build, provider loading and discovery

- Objective: prove that all native profile variants and the OpenSSL provider
  build and load with both supported OpenSSL installations.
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
- Expected result: verification returns zero after successful setup.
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

## Build and exchange cases introduced in 1.0.2

Each procedure applies to all compatible profiles and records the selected
OpenSSL header/runtime pair, commit and evidence log.

| ID | Objective and procedure | Expected result and evidence |
| --- | --- | --- |
| TC-013 | Build with OpenSSL 3.5 and 3.6; verify version, exact algorithm names, and adapter/header incremental rebuilds. | Both runtimes report the current VERSION and all 16 names; rebuild evidence is retained. |
| TC-014 | Supply KPQC_ARCHIVES and run scripts/verify-vendor.py with Python 3.10+. Extract the pinned archives and replay all patches. | All hashes, file sets, bytes and license copies agree. Missing ZIPs are BLOCKED. |
| TC-015 | Regenerate the pinned KAT response files for all profiles with `scripts/kat.sh`. | Sixteen profiles match byte-for-byte with zero omissions or mismatches. |
| TC-016 | Export, import and re-export raw public bytes for every profile. | Re-export is byte-identical; benchmark `public_exchange=PASS` is evidence. |
| TC-017 | Request private/keypair transfer and attempt private operations with public-only keys. | Transfer, signing and decapsulation fail without private output. |
| TC-018 | Use the provider callback and EVP to submit absent, duplicate, null, wrong-type, short, long and private inputs. Check reserved coefficient values and a mislabeled AIMer-128 key in the exchange. | Invalid input is rejected without changing a valid key. |
| TC-019 | Exchange signature public keys between exec-created processes for every 3.5/3.6 direction. | Nine profiles verify the message. Modified message, modified signature and unrelated key must each return zero after setup. |
| TC-020 | Exchange KEM public keys between exec-created processes for every version direction. | Truncation returns zero. A bit flip returns zero for NTRU+ and success with a different secret for SMAUG-T. Test before tag verification. |
| TC-021 | Fail request one and, when present, request two of key generation. Fail signing or encapsulation entropy. Fail dispatcher key, import, validation and operation allocations. Retry on the same thread within 20 s per profile. | No partial secret or hang; subsequent operations succeed. |
| TC-022 | Run 2, 4, 8, 16 and 32 independent workers across all profiles. | No corruption, hang or unexpected failure; worker output is evidence. |
| TC-023 | Run C adapters, dispatcher and vendored code with ASan and UBSan. | No unresolved sanitizer finding; unavailable race coverage is recorded separately. |
| TC-024 | Run 1,000 benchmark samples for every profile on each recorded runtime. | Per run: 16,000 sample rows, 48 summaries and 16 functional results. |

## Communication cases introduced in 1.0.3

| ID | Objective and procedure | Expected result and evidence |
| --- | --- | --- |
| TC-025 | Issue recipient KEM and sender signature key pairs, exchange only public keys between independent processes, derive a per-message key and send an authenticated AES-256-GCM ciphertext. | Each KEM works with both designated AIMer and HAETAE profiles. Compare exact plaintext, reject a modified signature and require a modified tag to fail at GCM finalization. |
| TC-026 | Issue an RSA-3072 private key and derived public key with the OpenSSL default provider, encrypt with RSA-OAEP SHA-256 and decrypt with the private key. | Plaintext matches byte-for-byte and an unrelated private key is rejected. |
| TC-027 | Create a one-day self-signed X.509 CA test certificate from the RSA key, verify it with `-check_ss_sig` and compare its public key with the issued public key. | Certificate verification and public-key comparison pass. This is not a KpqC certificate. |

## Additional 1.0.4 cases

Use matching OpenSSL development files, the pinned source and response sets,
and separate build directories for each runtime. Record the version, module
digest, per-case output and exit status. The matrix requires two runtime
installations. Sanitizer runs use separate builds.

| ID | Objective and procedure | Expected result and evidence |
| --- | --- | --- |
| TC-028 | Generate two independent pairs per profile. Run full validation on both and on a test-only combination of unrelated halves. Exercise EVP pairwise validation too. | Both valid pairs pass. Mixed halves and a public-only pairwise check fail for all 16 profiles. Retain key_validation output. |
| TC-029 | Run adapter_kat against vendor/vectors.txt. Replay the reference DRBG, including HAETAE context generation. Compare both keys, signature or ciphertext and secret, then verify or decapsulate pinned inputs. | Exactly 100 indexed cases per profile and three operations per case. Record counts and failed operation only. |
| TC-030 | Start 2, 4, 8, 16 and 32 pthreads at a barrier. Share one provider and one AIMer-128f public key, then distribute all profiles across workers with fresh EVP contexts. Join before freeing keys. | Ten workloads finish within 120 s. Record worker count, workload and completed operations. |
| TC-031 | Run scripts/sanitize.sh with --tsan on the TC-030 workloads. | All ten workloads complete without a detector finding. Record the diagnostic and mark BLOCKED if the runtime cannot start. |
| TC-032 | Run scripts/validate.sh with --peer-prefix. Match both child header versions, loaded runtimes and provider versions against the requested builds. | Four ordered pairs cover nine signatures and seven KEMs each. Reject wrong runtimes, duplicate or missing rows. Save both child versions per row. |
| TC-033 | Exercise the two signers per KEM in the README table on each runtime pair. Separately run --exhaustive for the Cartesian product. | Exactly 56 routine signed-message rows. Report the optional 252 rows separately, including the routine subset. |

## Key persistence and X.509 in 1.0.6

Run `scripts/validate.sh` on each supported OpenSSL installation with its
matching shared libraries and headers, the default and KpqC providers,
a writable private temporary directory and a working entropy source.
The native persistence test uses the OpenSSL encoder and decoder APIs.
`scripts/x509.py` uses independent CLI processes and removes the temporary
credentials on exit. Keep the runtime version, module digest, category
output and exit status. Exclude key bytes, passwords and secrets.

| ID | Objective and procedure | Expected result and evidence per runtime |
| --- | --- | --- |
| TC-034 | **Round-trip public keys and profile OIDs.** Generate by numeric OID. Encode and decode SPKI in DER and PEM, read the DER algorithm identifier, compare the public key and re-encode. | 16 named profiles and 32 identical round trips. Record format and byte count. |
| TC-035 | **Restore encrypted private keys.** Write an encrypted PKCS#8 key in each format. Inspect PBES2 in DER and the encrypted PEM label. Restore with the original passphrase and run EVP pairwise validation. | 32 matching public keys and valid restored pairs. Record the encrypted lengths. |
| TC-036 | **Reject invalid keys and unsafe exports.** Attempt raw keypair export, private encoding without a cipher and restoration with a wrong password in both formats. Also truncate DER SPKI, change its OID and damage the encrypted DER. | All attempts fail. Retain the 32 combined TC-034/035/036 PASS rows and the final profile count. |
| TC-037 | **Issue KpqC CA certificates.** Generate separate root and intermediate keys for each AIMer and HAETAE profile. Sign the root and issue the intermediate. Verify both with strict extension and root signature checks. | Nine self-signed roots and nine issuing CAs verify. Retain the signer rows. |
| TC-038 | **Verify three-certificate paths.** Rotate the nine issuers across all 16 leaf profiles. Provide the root as the sole trust anchor and the intermediate as untrusted. Verify the leaf, convert PEM to DER and back, compare bytes and verify again. | 16 valid paths before and after conversion. Record each subject profile and issuer. |
| TC-039 | **Use certified keys in fresh processes.** Compare extracted and original SPKI. Verify a fresh signature and reject an altered message, or encapsulate and decapsulate using the restored recipient key. | Nine signing profiles and seven KEMs pass. Each KEM produces equal 32-byte secrets. Retain the operation rows. |
| TC-040 | **Reject invalid chains and KEM signing.** Remove the intermediate, replace the trust anchor, check before issuance and after leaf expiry and change a signature byte, one fault at a time. Attempt self-signing with each KEM. | 80 certificate verification failures and seven denied signing attempts. Record the per-profile rows and X509 summary. |

## TLS 1.3 mutual authentication in 1.0.8

Run the [session validator](README.md#version-108-mutual-tls-sessions) with
both OpenSSL prefixes and their development libraries. Use isolated local
processes, distinct keys and a single signature profile per chain. Keep
the profile, both runtime versions, negotiated parameters, exchange result,
elapsed time and rejection reasons. Do not retain temporary credentials.

| ID | Objective and procedure | Expected result and evidence |
| --- | --- | --- |
| TC-041 | Issue a root, intermediate and separate client and server certificates with ML-DSA-44, 65 and 87. Require client authentication and TLS 1.3. Verify the chain, DNS SAN, both OIDs on each certificate and the peer signature. Exchange ping and pong and close the session. | Four runtime pairs per profile. Both peers must report X25519MLKEM768 and the same cipher. Retain 12 successful session rows. |
| TC-042 | Repeat TC-041 with the six AIMer and three HAETAE profiles using the explicit test-only TLS signature schemes. | Retain 36 successful session rows including the expected signature profile. |
| TC-043 | For every successful combination, separately omit the client certificate, replace the verifier's root on each side, request an incorrect server name, offer only X25519 and configure an incorrect client-chain OID on the server. | All 288 handshakes are rejected. Require the specific verifier or negotiation error from the rejecting endpoint. Setup errors, timeouts and generic child failures fail the test. |

### TC-044 — ML-DSA bidirectional application messages

Use the authenticated TC-041 sessions. Issue separate root, issuer, server
and client certificates for each of ML-DSA-44, ML-DSA-65 and ML-DSA-87.
Check the peer leaf's OpenSSL security bits (128, 192, 256 respectively),
public key length and signature length on both endpoints.

After ping and pong, exchange 1,000 request/reply pairs in each session.
Cycle through 16, 256, 1,024, 4,096 and 16,385 bytes per message. Derive
the expected binary payload from direction and sequence number at both
ends. Reassemble partial reads and compare every byte before shutdown.

Require 4,355,400 verified bytes per direction per session. Keep the
issuance rows, negotiated group, signature scheme, sizes, message counts
and close result. A missing profile or runtime pair fails the run. For the
two-runtime matrix expect 12 sessions and 24,000 verified binary messages.

## Production/test provider boundary

| Case | Procedure | Acceptance |
| --- | --- | --- |
| TC-045 | Build production with no features and a test provider with `test-mtls` in separate targets. Inspect native objects and modules; execute `scripts/provider-boundary.sh` on both runtimes. Exercise ordinary load, explicit opt-in and configuration activation in fresh contexts. | Production contains no test dispatch, state, code or markers; all three modes advertise zero private-use TLS schemes and reject selection. Test ordinary load remains disabled; test opt-in and config advertise exactly nine expected code points and accept selection. ML-DSA and X25519MLKEM768 continue to be available. Preserve all existing functional tests. |
| TC-046 | Build and stage only reviewed production files; verify the archive with `scripts/verify-release-archive.py` and an independently reviewed manifest. Verify the extracted module again on both runtimes. | Exact allowlist, digests, symlinks and ELF inventory; repeat TC-045 production checks, all 16 EVP profiles and ML-DSA TC-041/043/044. No test provider or harness in the package. |

For TC-045, run `scripts/check-provider-rebuild.sh PREFIX LIBDIR` for
each supported installation. Require production to build without the test
header even with `CARGO_FEATURE_TEST_MTLS=0` exported. The explicit test
build must fail until the header is restored. Touching that header must
rebuild only the test variant. Touching the shared entropy header and the
AIMer adapter must rebuild both. Keep the native compile trace, symbol
inventory, artifact digests and three load results for each variant.

For TC-046, start with the validated Ubuntu amd64 artifacts, dependency
table and reviewed `package/manifest.json`. Follow the
[package procedure](README.md#production-package-verification).
Require mode 0755 on directories and the benchmark, 0644 on other regular
files and 0777 on the two relative symlinks. Require UID and GID zero.
Reject a non-executable benchmark, writable provider, incorrect owner,
stale link, duplicate, extra or missing member, hard link, changed content
and test activation marker. Record each rejection, archive digest, runtime,
banner and help checks, restoration, X.509 and session summaries. Require
an empty alternate root after removal.

TC-041 and TC-044 use production modules. TC-042 uses only the isolated test
provider, with certificates issued by production. TC-043 keeps the six
rejection scenarios for each corresponding variant. TC-042 is not a positive
acceptance criterion for a distributed module. TC-001 through TC-046 retain their existing meanings.

## Completion rule

A 1.0.10 regression pass requires TC-001 through TC-045 and TC-047 through
TC-051 and TC-053 through TC-056 for every applicable profile. Distribution requires
TC-046 and TC-052 for each archive plus verification with the approved
release identity.
The focused `--mtls-only` result covers TC-041 through TC-045 only;
`--production-only` covers the ML-DSA subset (TC-041/043/044) only.

## Version 1.0.9 acceptance

Use the four pinned archives, both OpenSSL installations and the production
providers from 1.0.8 and the candidate in separate module directories.
Preserve the runtime versions, module digests and per-case results. Keep all
credentials disposable. Never retain private material in test logs.

| Case | Objective and procedure | Required evidence |
| --- | --- | --- |
| TC-047 | Run key_validation via scripts/native-tests.sh on each runtime. Exercise coefficients 3456 and 3457, malformed ciphertext and both encoded secret polynomials. | Three boundary passes, rejection of invalid inputs and zeroed failed outputs. |
| TC-048 | Run adapter KATs and scripts/version-interop.py. Verify same-version signatures and certificates, reject mismatched versions and reissue with the old encrypted key. | All three HAETAE profiles pass 100 vectors each. Both signature identifiers in each reissued certificate match the 1.0.9 identifier. SPKI is unchanged. |
| TC-049 | Inject key generation and encapsulation entropy failures in key_validation. Exchange SMAUG-T secrets across versions. | All four profiles clear partial output, recover and agree on the same 32-byte secret. |
| TC-050 | Set KPQC_ARCHIVES and run scripts/test-vendor-rejections.py. Check untampered archives before substituting each digest and omitting the NTRU+ patch in private copies. | Original inventory passes and all five altered inputs fail for the expected reason. |
| TC-051 | Run scripts/sanitize.sh and scripts/x509.py. Replay seed 109 for signature or ciphertext mutations and SPKI and encrypted PKCS#8 truncations. Truncate DER certificates at three positions. | Each profile rejects invalid encodings and signatures. Modified ciphertext must fail or yield a different secret. Retain counts and sanitizer status. |
| TC-052 | Run scripts/test-release-signature.sh with the selected OpenSSL executable and verified TC-046 archive. | Accept the ephemeral signer's signature. Reject a changed archive, unrelated signer or missing signature. This test does not authorize release signing. |
| TC-053 | Run scripts/version-interop.py OPENSSL BASELINE_MODULES CANDIDATE_MODULES with matching LD_LIBRARY_PATH. Use separate processes in both directions. | 32 rows, equal SPKI, restored encrypted keys and successful operations except for the mandatory HAETAE rejections in TC-048. |

## TC-054 — Private key erasure

**Objective.** Check the entire owned private key buffer at the last point
where reading it is valid. Never dereference a pointer after deallocation.

**Preconditions.** Use the native validator and Rust unit tests with matching
OpenSSL headers and libraries. Use disposable keys. The C fixture intercepts
the dispatcher's free calls, and the Rust unit-test allocator observes the
selected vector immediately before returning it to the system allocator.

**Procedure.** Run scripts/validate.sh for each supported runtime and repeat
the C checks with scripts/sanitize.sh. Also run the Rust test in release mode
with the same build environment.

```sh
cargo test --release --locked --no-default-features \
    native::key_release::private_keys_are_erased_before_deallocation \
    -- --exact --nocapture
```

1. For each of the 16 provider profiles, observe a generated key and a key
   restored from encrypted PKCS#8. Repeat restoration with a validation
   allocation failure after the key was copied. Force a key generator to
   return failure after filling the destination with a nonzero test pattern.
2. Require a nonzero buffer before cleanup and inspect every byte at release.
   Require exactly four observed releases per profile.
3. Drop all four Rust key pair variants after checking that their private
   vectors contain nonzero data. Confirm that the probe also detects an
   ordinary nonzero test vector released without clearing.

**Expected result and evidence.** Require zero residue on all key releases,
16 C and four Rust TC-054 pass rows per runtime, and no sanitizer finding.
Retain the build mode, runtime and pass counts. Never log key bytes or
addresses. This case covers the selected key allocations. OpenSSL internal
copies, stack temporaries, swap and crash dumps are outside its scope.

## TC-055 — Memory use

**Objective and prerequisites.** Observe a single process with the production
provider on Linux with glibc 2.33 or later and readable smaps_rollup.

**Procedure.** Run scripts/validate.sh on each supported runtime. Each round
generates and frees keys for all 16 profiles, exports and imports public keys,
verifies signatures and checks KEM agreement. After ten warmup rounds, sample
at round zero and every ten completed rounds through round 100. Each sample
follows object cleanup while the provider remains loaded. No timer is used.

**Acceptance and evidence.** Require all operations and 11 samples per run.
Track RSS and PSS in KiB and mallinfo2 arena, allocated and mapped bytes.
Fail on five consecutive increases in allocated plus mapped bytes. This
trend check flags growth for investigation. Shared-page accounting and
allocator caches can change independently of application allocations.
Retain baseline, range and final values. Use sanitizer results for leak
diagnosis. This bounded test does not establish long-duration stability.

## TC-056 — Rust AddressSanitizer

**Objective and prerequisites.** Check instrumentation of Rust key handling
and the entropy callback with a rustup nightly supporting Linux x86-64 ASan.
The runtime must permit leak detection.

**Procedure.** Run scripts/sanitize.sh --rust --openssl-prefix PREFIX with
each OpenSSL installation. Use --openssl-libdir when necessary. Inspect
the LLVM IR for the selected unit-test executable and run that executable
with leak detection enabled.

**Acceptance and evidence.** Require ASan report calls within Rust signature
and KEM key pair code and the entropy trampoline. Require all four native
Rust tests to run, exit successfully and produce no sanitizer finding.
Retain compiler identity, IR evidence and test status. This check covers
the project crate. The precompiled standard library and external OpenSSL
are outside its instrumentation scope.
