# Autobricks KpqC Test Cases

This document defines the complete functional and performance test scope for
Autobricks KpqC 1.0.14. The [test case registry](test/README.md) lists
TC-001 through TC-061. [REPORT.md](REPORT.md) records test evidence and
measured results.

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

## TC-057 — OpenSSL compatibility

**Objective.** Verify the production provider on OpenSSL 3.0 through 3.6 and test TLS
interoperability on 3.2 through 3.6. This targeted suite excludes release
packaging, sanitizers, performance qualification and the full KAT suite.

**Preconditions.** Use the build prerequisites in the README and matching headers, CLI and
shared libraries for each prefix. For any 3.2–3.4 TLS endpoint, export
`KPQC_PQC_MODULE` with the absolute path to the Autobricks PQC 1.0.4 module.
Allow local socket pairs. Use distinct patch versions for paired tests.

**Procedure.** Run the first command per installation. Run the second for each pair.
Use `--openssl-libdir` and `--peer-libdir` for nonstandard library layouts.

```sh
scripts/validate.sh --compat-only --openssl-prefix "$OPENSSL_PREFIX"
scripts/validate.sh --compat-only --openssl-prefix "$OPENSSL_PREFIX" --peer-prefix "$PEER_PREFIX"
```

**Acceptance.** All 16 profiles complete key persistence, independent process exchange,
certificate validation and one benchmark sample. Nine signers create and verify CSRs and issue chains.
All seven KEM recipients recover matching secrets and cannot issue certificates.
Use the EVP probe for older readers without CLI encapsulation. Reject altered
chains and mismatched keys. Paired runs read certificates in both directions.

Exclude TLS when either endpoint is below 3.2. Otherwise require TLS 1.3 with
X25519MLKEM768, three production ML-DSA controls and nine experimental
AIMer / HAETAE profiles. Require six rejected handshakes per successful
session. The production KPQC module must exclude private TLS capabilities.

**Evidence.** Keep the CLI and library versions, module identities, per-profile results,
certificate counts, applicable handshake and rejection totals, and the
TC-057 PASS line. Record exclusions and failures in REPORT.md.

## TC-058 — Packaged binary compatibility

**Objective.** Run each unchanged integration package against seven OpenSSL runtimes.
Keep this evidence separate from TC-057, which rebuilds against each version.

**Preconditions.** Use a Linux x86-64 WSL host with Python 3.12, Docker with ARM64 emulation,
Windows executable interop, and the matching OpenSSL shared libraries.
Provide the five archives in `build/` and a private JSON configuration.
The `images` object maps each Ubuntu platform in `package/manifest.json`
to its matching Docker image. Each of `amd64`, `arm64` and `windows` maps
all seven version strings below to absolute paths. Use the directory
containing libcrypto.so.3 on Linux and the complete path to libcrypto-3-x64.dll
on Windows. Set `windows_temp` to a writable Windows directory mounted in WSL.

**Procedure.**

1. Run `python3 package/build-archive.py --check-version`. Confirm that
   replacing the manifest or dependency file with the preceding version in
   a disposable checkout fails the same check.
2. Build the five archives following the repository README. Repeat the
   build in a fresh directory and compare the archive SHA-256 values.
3. Run `python3 scripts/binary-matrix.py "$CONFIG"`. Extract each package
   once. Run the same benchmark and provider on 3.0.2, 3.1.8, 3.2.6, 3.3.7,
   3.4.8, 3.5.10 and 3.6.5. Change only the runtime between executions.

**Acceptance.** Require matching archive, benchmark and module digests. Check the version
banner and help sections on 3.5.10. Require 3.5.10 build headers, the exact
requested runtime, 16 distinct functional passes, 48 samples and a final
`result=PASS` for each invocation. The runner must report 35 successful
combinations. The benchmark does not test certificates or TLS.

**Evidence.** Record all platform/runtime results, emulation, build environment and
archive hashes in REPORT.md or the linked manifest. Keep failures and
retest outcomes separate. Identify release candidates separately from
published assets.

**Per-run records.** Set `evidence_directory` in the private JSON to an existing empty directory
to retain command arguments, exit codes, output and pinned artifact hashes
for each platform and version. Use a new directory for a rerun. These logs
contain local paths and should remain private.

## TC-059 — Streaming signature callbacks

**Objective.** Exercise the production streaming callbacks in `stream.h` through the
test fixture, including recovery when buffer allocation fails.

**Preconditions.** Use a Linux x86-64 development build with the OpenSSL headers and libraries
for the selected runtime. Enable the C address and undefined behavior
sanitizers for the second run.

**Procedure.**

1. Run `scripts/validate.sh --openssl-prefix "$prefix"` and
   `scripts/sanitize.sh --openssl-prefix "$prefix"` for each selected runtime.
2. Check the TC-059 rows from `src/test/stream.c`. The fixture exercises
   uninitialized and empty input, a null pointer with nonzero length,
   overflow, failed growth and failed duplication. The allocation hook
   is local to the test translation unit.
3. Resume the same operation with a fragmented 65,537-byte binary message.
   Check independent copies, short signature output, a modified message,
   a modified signature, reinitialization and release of the original.
4. Repeat reset, update, duplicate and free 100 times for each profile.

**Acceptance and evidence.** Require nine distinct PASS rows per run, each with the byte and cycle counts.
Keep the runtime, build mode, exit status and sanitizer diagnostics. Any
unexpected acceptance, state loss, leak or sanitizer error fails the case.

## TC-060 — Package isolation of experimental TLS signatures

**Objective.** Check the extracted production module on every platform against a separate
positive control built with the same version and target architecture.

**Preconditions.** Use the five pinned archives and the [TC-058 configuration](test/TC-058-binary-matrix.md).
Supply OpenSSL 3.5.10 libssl beside libcrypto. Add a `probes` object mapping
`amd64`, `arm64` and `windows` to private control directories. Use the
corresponding compiler, Rust target and OpenSSL development prefix for each.
Use Ubuntu 22.04 controls on both Ubuntu versions.

**Procedure.**

1. Build `src/test/provider_boundary.c` outside the archive using the target
   compiler with `-DAUTOBRICKS_KPQC_VERSION="$(cat VERSION)"`, OpenSSL include
   and library paths and `-lssl -lcrypto`. Save as `probe` or `probe.exe`.
2. In a separate Cargo target directory run
   `cargo build --locked --release --no-default-features --features test-mtls --target "$target"`.
   Copy the resulting module into the control directory as
   `test/autobricks-kpqc.so` or `test/autobricks-kpqc.dll`.
3. Run `python3 scripts/package-boundary.py CONFIG.json`. The runner verifies
   archive, module and benchmark digests and checks both binaries for test
   markers and ASan/TSan initialization symbols. It requires the four TLS
   test markers in the control.
4. Run the probe in a new process for each module and each load mode.
   Use default loading, explicit activation via the provider API and
   configuration-file activation. Run ARM64 under emulation and execute
   Windows programs via WSL interop.

**Acceptance and evidence.** Record all 30 TC-060 rows with their TC-045 probe output. Production has no
provider capability callback and advertises zero experimental signatures in
all modes. The control advertises zero by default and nine when enabled
through either explicit path. Check the provider name and version, private
signature selection and availability of standard ML-DSA and X25519MLKEM768.

## TC-061 — Provider initialization and power-on self-tests

**Objective.** Verify that the OpenSSL module and a separate Rust consumer require a valid
final image and successful known-answer tests before key generation.

**Preconditions.** Use a Linux release build from the project root with OpenSSL 3, Python 3,
Rust and a C compiler. Set OPENSSL_DIR, OPENSSL_LIBDIR and LD_LIBRARY_PATH
for the selected OpenSSL installation. Use its matching module and rlib.

**Procedure.** Run the TC-061 step of scripts/validate.sh or run the following command
from the repository root with the default Cargo target directory.

```sh
python3 scripts/provider-post.py "$OPENSSL_DIR/bin/openssl" \
    bin/cargo/release/libautobricks_kpqc.so \
    bin/cargo/release/libautobricks_kpqc.rlib
```

1. Exercise encrypted AIMer key generation through OpenSSL in a fresh process.
2. Link a standalone Rust consumer and attempt NTRUplus key generation twice.
3. Exercise the internal query and generation callbacks before initialization
   and twice after initialization. Keep this unit evidence separate.
4. Repeat each path with an empty digest, an incorrect digest, an appended
   byte, and an intentionally incorrect known answer with a matching image
   digest. The runner changes only temporary copies.

**Acceptance and evidence.** Keep the OpenSSL version, input image hash, exit status and all 15 result
lines. The normal image produces an encrypted key and permits Rust generation.
Each invalid module fails initialization without output or a signal.
Rust must return an operation error twice without requesting entropy.
The callback test must deny discovery and generation before initialization
and retain the error state on repeated failure. No private keys are logged.

**Extracted package checks.** After TC-058, run `python3 scripts/package-post.py "$CONFIG"` with the same
private runtime configuration. The runner verifies each archive and extracted
binary against the manifest before copying the module to a private directory.
Each of the 35 combinations requires a normal benchmark pass and four
initialization failures. Missing and incorrect references, an appended byte,
and a wrong known answer with a matching file digest must each produce exit
code 1, an OpenSSL initialization failure and no benchmark output.
Retain all per-case exit codes. The original archives remain unchanged.
