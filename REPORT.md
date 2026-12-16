# Autobricks KpqC Test Report

## Version 1.0.4 result

**PASS — TC-001 through TC-033** on 2026-12-16 (Asia/Seoul).
This report covers the `v1.0.4` release on the 1.0.3 code baseline
`8ff2245fb1635456010b9d43c28a284820cc9079`. The public interface still exposes only
`OSSL_provider_init` from the module.

### What the results establish

Both OpenSSL installations loaded the same provider binary. Each ran all
16 profiles against the pinned vectors, through EVP and across a process
boundary. The four runtime directions covered every signing and KEM
combination. The exhaustive run includes the routine combinations.

| Question | Finding |
| --- | --- |
| Can two valid but unrelated keys pass as a pair? | All 16 mixed pairs failed on each runtime. The 32 original pairs passed. |
| Can a rejected import damage an existing key? | Each tested failure preserved the original bytes. A subsequent operation with the original pair succeeded. |
| Does a failed outer signature hide KEM errors? | The receiver tested modified and truncated KEM ciphertexts directly. It separately checked signature and AES-GCM failures. |
| Did the provider recover from resource failures? | Each build exercised 45 failed entropy requests and 110 failed allocations, followed by successful retries. |
| Where did the time go? | AIMer-256s signing averaged about 50.88 ms and verification about 45 ms. All seven KEM profiles had individual operation means below 67 µs. |

The result covers the [33 acceptance cases](TESTCASE.md) on the recorded
machine. It provides no evidence of certification, side-channel resistance,
trusted sender enrollment, long-running service availability or installation
on a second host.

**Report guide** · [Evidence by case](#acceptance-evidence) ·
[Validation details](#validation-details) · [Exchange matrix](#exchange-matrix) ·
[Performance](#version-104-performance) · [Reproduction](#reproducing-the-run) ·
[Earlier versions](#version-103-secure-communication-evidence)

### Environment and artifacts

| Item | Observed value |
| --- | --- |
| System | Ubuntu 22.04.5 LTS, WSL2, Linux 6.18.58.1-microsoft-standard-WSL2 x86-64 |
| CPU | Intel Core i9-13900F, 16 cores, 32 logical CPUs |
| Build | Rust and Cargo 1.89.0, GCC 11.4.0 (Ubuntu 11.4.0-1ubuntu1~22.04.5), C11, Cargo release with LTO |
| OpenSSL headers and loaded libcrypto | 3.5.10 (1 Dec 2026, lib) and 3.6.5 (29 Sep 2026, lib64) |
| Provider SHA-256, both release builds | `2a76dbd8c31771ffeda643e0a6da8212d500adbd2260f3cb07656203768d92f0` |
| bm-kpqc SHA-256, 3.5.10 | `e498b122b2ef5d2d08f1eff98a9c15c0e29c320355a5c8e8d4391d134ae40909` |
| bm-kpqc SHA-256, 3.6.5 | `56c5c53dc895382a0f0adbcce13535e1ac4d2431f32f6ef1be11fbf3d431f767` |

Each OpenSSL installation had a clean source copy and separate Cargo,
provider and executable directories. The combined validator also built both
versions in the checkout. Module and benchmark digests matched the clean
builds. The first measurements used an earlier GCC package revision. The
tables below use only the rerun with the final binaries identified above.

### Ubuntu 22.04 x86-64 archive

The release archive `autobricks-kpqc-1.0.4-ubuntu-22.04.tar.gz` is
264,546 bytes. Its SHA-256 is
`c44be5ef5302ae42c5a04490db68885a59ae847e116354a6170c2c593edd02fb`.
The archive contains the 3.5.10-header benchmark, the versioned provider,
loader links, an installation guide, the dependency manifest and licenses.
The benchmark built with 3.6.5 headers was used in source validation only.

With each of OpenSSL 3.5.10 and 3.6.5, the extracted layout and a clean
temporary installation passed the version, help, dependency and provider
checks. Each of these four smoke runs produced 48 samples, 48 summaries
and 16 functional passes at three samples per profile. Removing the
staged installation left no files or links. These smoke runs are separate
from the 1,000-sample measurements below. No host-wide installation or
upgrade was performed.

### Acceptance evidence

Paths below are local to `bin/104/` and are excluded from Git. A bare log
name refers to both the `3.5/` and `3.6/` subdirectories. Paths starting
with `./` are shared logs at the evidence root. See
[the procedures](TESTCASE.md) and [the validation commands](README.md#development-validation).

| Case | Result | Observation and evidence |
| --- | --- | --- |
| TC-001 | PASS | All four pinned revisions, archive digests, profile lists and licenses reconciled in `clean.log`. |
| TC-002 | PASS | Three named Rust tests, including entropy failure and malformed lengths, in `clean.log`. |
| TC-003 | PASS | Nine signature, seven KEM and 16 key manager names in `discovery.log`. |
| TC-004 | PASS | 9,000 signature key generations per runtime in `final.log`. |
| TC-005 | PASS | 9,000 signatures and 9,000 verifications per runtime in `final.log`. |
| TC-006 | PASS | Modified signature rejected for all nine profiles in `final.log`. |
| TC-007 | PASS | 7,000 KEM key generations per runtime in `final.log`. |
| TC-008 | PASS | 7,000 encapsulations and decapsulations per runtime, secrets equal in `final.log`. |
| TC-009 | PASS | Seven modified and seven truncated ciphertext checks per runtime in `final.log`. |
| TC-010 | PASS | Missing path, zero samples, unknown argument and absent provider produced the expected statuses and codes in `panic.log`. |
| TC-011 | PASS | All 96 operation distributions independently checked against printed samples in `final.log`. See the tables below. |
| TC-012 | PASS | PG-001 through PG-005, including help sections and controlled failures, in `panic.log`. |
| TC-013 | PASS | VERSION, Cargo metadata, module and banner agree. Touching the AIMer adapter and entropy header separately triggered two rebuilds per installation in `rebuild.log`. |
| TC-014 | PASS | Reapplied patches and matched 47 AIMer, 61 HAETAE, 70 NTRU+ and 63 SMAUG-T files in `clean.log`. |
| TC-015 | PASS | 16 response hashes, 100 sequential indices per file and byte-identical reference regeneration in `clean.log`. |
| TC-016 | PASS | Public export, import and byte-identical re-export for all profiles in `final.log`. |
| TC-017 | PASS | Private and pair exports denied, public-only signing and decapsulation denied in `final.log`. |
| TC-018 | PASS | Invalid import matrix, preserved key and successful retry in `keys-release.log`. Mislabeled equal-size AIMer key rejected in `./routine-final.log` sender checks. |
| TC-019 | PASS | 36 signature rows with separate altered-message, altered-signature and unrelated-key checks in `./routine-final.log`. |
| TC-020 | PASS | Direct KEM checks on every signed row in `./routine-final.log`. NTRU+ failed explicitly, SMAUG-T returned a different secret and truncation failed for both. |
| TC-021 | PASS | 45 entropy faults and 110 dispatcher allocation failures per runtime, zeroed failed randomized outputs and same-thread recovery in `keys-release.log` and `keys-address,undefined.log`. |
| TC-022 | PASS | 2, 4, 8, 16 and 32 independent benchmark processes, 62 workers and 992 profile runs per runtime in `clean.log`. |
| TC-023 | PASS | ASan, leak checks and UBSan completed in `3.5/asan-final.log` and `3.6/asan.log`. Final fixture reruns in `keys-address,undefined.log` and `asan-process.log`. |
| TC-024 | PASS | 16,000 samples, 48 summaries and 16 functional results per runtime in `final.log`. |
| TC-025 | PASS | All routine messages passed transcript, exact plaintext and modified-tag checks in `./routine-final.log`. |
| TC-026 | PASS | RSA-3072 OAEP/SHA-256 round trip and unrelated private key rejection in `clean.log`. |
| TC-027 | PASS | Explicit self-signature verification and matching certificate public key in `clean.log`. |
| TC-028 | PASS | 32 valid pairs and 16 mixed pairs per runtime in `keys-release.log`, plus EVP pairwise checks in `final.log`. |
| TC-029 | PASS | 1,600 adapter vectors and 4,800 operations per runtime in `clean.log`, zero omitted cases or mismatches. |
| TC-030 | PASS | Ten pthread workloads, 62 shared-key and 96 mixed-profile operations per runtime in `clean.log`. |
| TC-031 | PASS | Ten workloads completed under TSan on each runtime in `3.5/tsan-retry.log` and `3.6/tsan.log`. See startup limitation below. |
| TC-032 | PASS | Four ordered pairs confirmed by both children in `./validate.log`. Deliberate library mismatch rejected in `./mismatch.log`. |
| TC-033 | PASS | 56 routine and 252 exhaustive rows in `./routine-final.log` and `./exhaustive-final.log`, respectively. |

## Validation details

### Source reconstruction and known-answer tests

The [manifest](vendor/manifest.json) records the full revision, archive
digest, patches and license paths. [The verifier](scripts/verify-vendor.py)
checked each supplied ZIP before extracting it in a temporary directory,
applied the listed patches with zero fuzz and compared both the relative
file set and each file digest. License copies were compared after converting
CRLF line endings to LF. The revision IDs identify the adopted inputs.
The offline check does not query the current head of any upstream branch.

| Family | Pinned revision prefix | Reconstructed files | Profiles | Reference cases | Adapter cases | Adapter operations |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer | `1453a7c3a76d` | 47 | 6 | 600 | 600 | 1,800 |
| HAETAE | `743c31df4818` | 61 | 3 | 300 | 300 | 900 |
| NTRU+ | `7166f5780789` | 70 | 3 | 300 | 300 | 900 |
| SMAUG-T | `bbc463cd788e` | 63 | 4 | 400 | 400 | 1,200 |
| **Total per installation** | | **241** | **16** | **1,600** | **1,600** | **4,800** |

1. **Inventory.** [The vector index](vendor/vectors.txt) identifies one
   response file per profile. Each file had its recorded SHA-256 and exactly
   the case indices 0 through 99 in order.
2. **Reference generation.** [The upstream runner](scripts/kat.sh) rebuilt
   the reference programs and compared their complete response files byte
   for byte. All 16 matched on each installation.
3. **Adapter replay.** [The C test](src/test/adapter_kat.c) used the native
   objects from the Cargo build. It regenerated and compared both keys.
   Signatures were compared byte for byte, then the pinned signature was
   verified. For KEMs it compared both ciphertext and secret, then
   decapsulated the pinned ciphertext and checked the resulting secret.
4. **Randomness.** Only the test executable replayed the reference generator.
   AIMer stores the message before the signature. HAETAE omits the context
   from its response file, so the runner reproduced the signing randomness,
   context length and context in reference order. The context-aware helpers
   remained internal. The provider's normal signing path used an empty context.

The three separate Rust unit tests covered signing and tamper rejection,
KEM agreement and malformed lengths, and entropy failure propagation.
Both clean logs show three named passes and zero failures. No compiler
warning was present in the two clean validation logs.

### Key validation and transfer

[The dispatcher](src/provider/provider.c) checks that selected key material
exists and has the expected length. For a full pair check, signature
profiles sign and verify a fixed challenge. KEM profiles encapsulate,
decapsulate and compare the two secrets with `CRYPTO_memcmp`. The dispatcher
clears the temporary result and secret buffers before freeing them.

| Family | Public-key encoding rule exercised |
| --- | --- |
| AIMer | Exact length. The fast and small variants at the same level have equal key lengths. |
| HAETAE | Preserve the 32-byte seed. Check the packed 15-bit coefficients against 32256 in modes 2 and 3 and the 16-bit coefficients against 64512 in mode 5. |
| NTRU+ | Reject any packed 12-bit coefficient greater than or equal to 3457. |
| SMAUG-T | Exact length. There are no unused coefficient encodings in the checked fields. |

[The key fixture](src/test/key_validation.c) submitted each malformed input
to the direct import callback and independently to `EVP_PKEY_fromdata`.
The latter can reject parameters before the callback runs. The counts below
describe submissions to each interface and exclude retries.

| Negative input class | Conditions | Profiles | Submissions per interface per runtime |
| --- | ---: | ---: | ---: |
| Missing field, duplicate field, null data, wrong type | 4 | 16 | 64 |
| One byte short or one byte long | 2 | 16 | 32 |
| Private field, private selection, key-pair selection | 3 | 16 | 48 |
| All-one bytes containing out-of-range coefficients | 1 | 6 | 6 |
| **Total** | | | **150** |

After every direct rejection the fixture compared the retained public bytes
with the original. It then checked recovery with the matching private half.
EVP returned no key on rejected imports. A valid import on the same context
passed quick and full public checks and failed the pairwise check because it
contained only the public key. A separate exchange test labeled a 128f key
as 128s and required rejection before import. Raw key length alone cannot
distinguish these two profiles.

The EVP benchmark required a single public field, byte-identical re-export
and failure of both private and key-pair exports. Signing or decapsulation
with a public-only key had to fail. Mixing unrelated halves was confined to
the test fixture.

### Resource failure and recovery

| Family | Profiles | Entropy faults per profile | Failed allocations per profile | Total entropy / allocation faults |
| --- | ---: | ---: | ---: | ---: |
| AIMer | 6 | 3 | 6 | 18 / 36 |
| HAETAE | 3 | 2 | 6 | 6 / 18 |
| NTRU+ | 3 | 3 | 8 | 9 / 24 |
| SMAUG-T | 4 | 3 | 8 | 12 / 32 |
| **Total per runtime** | **16** | | | **45 / 110** |

- The entropy callback failed on the first key generation request and,
  where exercised, on the second after one successful request. It also
  failed the first request for signing or encapsulation. The fixture
  prefilled output buffers, checked that failed calls cleared them and
  required a zero signature length on signing failure.
- Each profile had three key creation allocation failures, one import
  failure and one operation setup failure. Full pair validation added one
  signature allocation or three KEM allocations. These counts cover the
  instrumented dispatcher sites. They exclude internal OpenSSL allocations.
- The worker retried with normal entropy or allocation behavior. A valid
  signature or matching secret demonstrated recovery. The alarm allowed
  20 seconds for the entire profile. All 16 profiles finished on both
  runtimes, including the ASan/UBSan rerun.

### Concurrency and diagnostic builds

The [process runner](scripts/concurrency.sh) launched independent benchmark
processes. Each loaded its own provider and exercised all 16 profiles. The
[thread runner](src/test/thread_kpqc.c) used one provider instance, a start
barrier and separate EVP operation contexts. The shared workload verified
one precomputed signature against a common read-only AIMer-128f public key.
The mixed workload assigned all 16 profiles across workers. A completed
mixed job means one verification or one encapsulation and decapsulation
with secret comparison. The fixture kept the keys alive until all joins
completed.

| Workers | Process profile runs | Shared-key verifications | Mixed jobs | Result on both runtimes |
| ---: | ---: | ---: | ---: | --- |
| 2 | 32 | 2 | 16 | PASS |
| 4 | 64 | 4 | 16 | PASS |
| 8 | 128 | 8 | 16 | PASS |
| 16 | 256 | 16 | 16 | PASS |
| 32 | 512 | 32 | 32 | PASS |
| **Total per runtime** | **992** | **62** | **96** | **PASS** |

The process group had a 180-second limit and the thread runner had a
120-second alarm. The workload counts establish completion and correctness.
They do not measure concurrent throughput, sustained load or idle CPU use.

| Build | Instrumented scope | Observation |
| --- | --- | --- |
| ASan and UBSan | C dispatcher, native adapters, vendor code, C fixtures, benchmark and same-runtime process tests | Leak detection enabled and UBSan configured to stop on errors. Both completed with no reported finding. |
| TSan | Separate instrumented C provider and pthread runner | Ten shared and mixed workloads per runtime completed with no reported race. |
| Release | Dynamically loaded module and EVP benchmark | Used for the reported performance measurements. |

Rust code and prebuilt OpenSSL libraries were outside the sanitizer
instrumentation. Three diagnostics require context when reviewing the logs.

| Evidence | Event | Disposition |
| --- | --- | --- |
| `3.5/tsan.log` | TSan stopped before the workload with an unexpected memory mapping. | A separate run in `3.5/tsan-retry.log` completed all ten workloads. The startup issue may recur. |
| `3.5/asan.log` | The Python runner treated the socket pair tuple as a context manager. | After managing each socket separately, `3.5/asan-final.log` completed. Both final process fixtures also passed in `asan-process.log`. |
| `./mismatch.log` | A sender expected 3.5.10 but loaded 3.6.5. | This was a deliberate negative control. The sender returned 1 and the matrix rejected the row. |

### Panic gate and operator errors

Both [panic-gate](scripts/panic-gate.sh) logs passed the release panic
strategy check, direct production Rust panic-source scan, exact version and
help banners, and the required help sections. The negative cases checked
the process exit status and the numeric code in the diagnostic.

| Case | Invocation condition | Expected and observed exit | Observed error |
| --- | --- | ---: | --- |
| PG-004A | Sample count supplied without a provider path | 2 | `KPQC-BM:9201` |
| PG-004B | Zero samples | 2 | `KPQC-BM:9209` |
| PG-004C | Unknown argument | 2 | `KPQC-BM:9209` |
| PG-004D | Empty provider directory | 1 | `KPQC-BM:9210` |

PG-005 executed all 16 profiles without a panic or signal termination.
The source scan checks the patterns named in the script. It cannot prove
that every possible runtime path is panic-free.

## Exchange matrix

[The matrix runner](scripts/matrix.py) launched two independent executables
per row over a local socket pair. Each child compared the loaded libcrypto
version to the requested version and the compile-time header text. Each
also required the provider version to match the compiled product version.
Both children had to exit successfully and report the requested roles and
versions within their 30-second communication timeouts.

| Sender | Receiver | Signatures | Distinct KEMs | Routine messages | Exhaustive messages |
| --- | --- | ---: | ---: | ---: | ---: |
| 3.5.10 | 3.5.10 | 9 | 7 | 14 | 63 |
| 3.5.10 | 3.6.5 | 9 | 7 | 14 | 63 |
| 3.6.5 | 3.5.10 | 9 | 7 | 14 | 63 |
| 3.6.5 | 3.6.5 | 9 | 7 | 14 | 63 |

The exhaustive set includes the routine subset. The validator checks row
uniqueness and verifies the expected profile set for each direction.

The routine log contains 92 successful rows, comprising 36 signature-only
and 56 signed-message rows. The exhaustive log contains 288 successful
rows, comprising the same 36 signature scenarios and 252 signed-message
combinations. A signature-only row is marked `kem=-`.

| Recipient KEM | Routine AIMer signer | Routine HAETAE signer | Routine rows across four directions | Exhaustive rows across four directions |
| --- | --- | --- | ---: | ---: |
| NTRUplus-768 | AIMer-128f | HAETAE-2 | 8 | 36 |
| NTRUplus-864 | AIMer-192f | HAETAE-3 | 8 | 36 |
| NTRUplus-1152 | AIMer-256f | HAETAE-5 | 8 | 36 |
| SMAUG-T-1 | AIMer-128f | HAETAE-2 | 8 | 36 |
| SMAUG-T-3 | AIMer-192f | HAETAE-3 | 8 | 36 |
| SMAUG-T-5 | AIMer-256f | HAETAE-5 | 8 | 36 |
| SMAUG-T-T | AIMer-128f | HAETAE-2 | 8 | 36 |

### What crossed the process boundary

1. The recipient generated a KEM pair, retained the private key and sent
   the profile name and public bytes. The sender checked the declared
   profile before import.
2. The sender encapsulated a 32-byte secret. The regression fixture derived
   the AES-256 key by hashing the original domain string
   `Autobricks-KpqC-1.0.3` including its terminating zero, the secret and
   the KEM ciphertext, in that order. This preserved the 1.0.3 derivation.
3. The sender encrypted a fixed 31-byte binary payload with AES-256-GCM.
   It signed the SHA-256 digest of the KEM ciphertext, encrypted payload,
   12-byte IV and 16-byte tag. The sender supplied its signing profile,
   public key and signature with the message.
4. The recipient verified the transcript, decapsulated the original
   ciphertext, derived the same key and checked the authenticated plaintext
   length and every byte. Neither the private keys nor the shared secret
   crossed the socket.

[The receiver](src/test/process_kpqc.c) checked each layer separately. A
successful row required every applicable condition below.

| Layer | Independent change | Required and observed outcome |
| --- | --- | --- |
| Signature-only | Change the message, change the signature, or use an unrelated key in separate calls | Original verification returned 1. Each negative verification returned 0 after successful setup. |
| Signed transcript | Flip one signature bit | Valid signature accepted first, modified signature rejected. |
| NTRU+ | Flip one bit in the first KEM ciphertext byte | Direct decapsulation returned 0. |
| SMAUG-T | Apply the same bit change | Direct decapsulation returned 1 with a secret of equal length and different bytes. |
| Every KEM | Remove the last ciphertext byte | Direct decapsulation returned 0. |
| AES-256-GCM | Flip one tag bit, keeping the original derived key | Setup and update succeeded. Final authentication returned 0. |

The direct KEM checks bypassed the outer signature so a signature failure
could not mask incorrect decapsulation. The supplied signing key establishes
which key verified the transcript. There was no independent trust binding
between that key and a sender identity. The harness did not exercise replay
protection, network transport, TLS or a production messaging protocol.

### RSA and X.509 controls

[The identity script](scripts/identity-integration.sh) ran on both OpenSSL
installations using the default provider. It used a private temporary
directory, a restrictive umask and an exit trap to remove test credentials.

| Step | Acceptance criterion | 3.5.10 | 3.6.5 |
| --- | --- | --- | --- |
| Key issuance | Generate an RSA-3072 private key, derive its public key and pass `pkey -pubcheck`. | PASS | PASS |
| Certificate | Create a one-day, self-signed CA certificate and verify its self-signature with `verify -check_ss_sig` using that certificate as the trust anchor. | PASS | PASS |
| Key binding | Extract the certificate public key and compare its PEM bytes with the originally derived public key. | PASS | PASS |
| OAEP positive | Encrypt a fixed message with the public key and RSA-OAEP/SHA-256. The matching private key must recover the exact bytes. | PASS | PASS |
| OAEP negative | A newly generated unrelated RSA-3072 private key must fail to decrypt the same ciphertext. | PASS | PASS |

This control exercised RSA public-key encryption of the test message.
It did not negotiate a session key, validate a CA-issued leaf chain or
issue a KpqC certificate. The RSA certificate was independent of the keys
used by the signed-message harness.

## Version 1.0.4 performance

Each uninstrumented benchmark used 1,000 samples per profile and
`CLOCK_MONOTONIC`. The two processes ran concurrently on separate WSL
logical CPUs (2 and 6 respectively). Scheduling and CPU frequency affect
these observations. The data do not isolate the cost of a runtime change.
Each value is in microseconds. Bold marks the largest mean per profile.
Key-pair validation ran outside the timed operation loops.

```sh
python3 scripts/check-benchmark.py bin/104/3.5/final.log bin/104/3.6/final.log
```

### Timing method

[The benchmark](benchmark/bm_kpqc.c) loaded the release module through
EVP. Each row combines one key-generation sample and two operation samples
at the same index. Key generation ran in a separate loop. A different
fixture key was reused for the operation loop. Adding all three columns
would give a synthetic total. The benchmark did not time a complete message round trip.

| Timer | Included work | Outside the timer |
| --- | --- | --- |
| Key generation | Create the EVP context by profile, initialize, generate the key and free the context. | Free the generated sample key. |
| Sign and verify | Reinitialize the relevant digest context and perform the one-shot operation on a fixed message. Verification uses the re-imported public key. | Allocate contexts and buffers, size the signature and test tampering. |
| Encapsulate | Reinitialize the public-key context and produce the ciphertext and shared secret. | Allocate buffers and query output sizes. |
| Decapsulate | Reinitialize the private-key context, recover the secret, check its length and compare it in constant time. | Altered and truncated ciphertext tests. |

The benchmark excluded module loading, public-key exchange, process
startup, RSA, X.509, AES-GCM and socket I/O from these durations. Across two
runs, 32,000 sample rows contain 96,000 individual timings. For each group
of 1,000 values the median averages sorted entries 500 and 501. The p95 and
p99 use entries 950 and 990 respectively, counting from one. The benchmark
reported min, median, arithmetic mean, p95 and max. The additional p99 values
below were calculated from the printed samples. The [checker](scripts/check-benchmark.py)
recomputed the five reported statistics with a 0.01 µs rounding allowance.

### Key sizes and high-percentile latency

Sizes are bytes. Public and private key lengths come from the pinned
response fields across all 100 cases per profile. Private sizes describe
the reference representation only. The module rejects private-key export.
Output is the signature for the first nine rows and the KEM ciphertext for
the remaining seven. Both benchmark logs agreed on output sizes and the
32-byte secret length for every KEM. These sizes exclude framing and
provider object overhead.

| Profile | Public | Private | Output | Timed operation | 3.5.10 p99 (µs) | 3.6.5 p99 (µs) |
| --- | ---: | ---: | ---: | --- | ---: | ---: |
| AIMer-128f | 32 | 48 | 6944 | Sign | 1569.95 | 1379.39 |
| AIMer-128s | 32 | 48 | 4704 | Sign | 8659.46 | 8342.01 |
| AIMer-192f | 48 | 72 | 15408 | Sign | 3393.94 | 3473.66 |
| AIMer-192s | 48 | 72 | 10320 | Sign | 25529.47 | 25662.87 |
| AIMer-256f | 64 | 96 | 31360 | Sign | 7470.70 | 7574.07 |
| AIMer-256s | 64 | 96 | 20224 | Sign | 54181.67 | 54109.69 |
| HAETAE-2 | 992 | 1408 | 1474 | Sign | 2755.91 | 2705.55 |
| HAETAE-3 | 1472 | 2112 | 2349 | Sign | 3348.98 | 3152.44 |
| HAETAE-5 | 2080 | 2752 | 2948 | Sign | 4735.73 | 5357.56 |
| NTRUplus-768 | 1152 | 2336 | 1152 | Decapsulate | 19.30 | 19.97 |
| NTRUplus-864 | 1296 | 2624 | 1296 | Decapsulate | 30.72 | 27.92 |
| NTRUplus-1152 | 1728 | 3488 | 1728 | Decapsulate | 34.76 | 32.01 |
| SMAUG-T-1 | 672 | 832 | 672 | Decapsulate | 33.46 | 30.82 |
| SMAUG-T-3 | 1088 | 1312 | 992 | Decapsulate | 55.38 | 62.56 |
| SMAUG-T-5 | 1440 | 1728 | 1376 | Decapsulate | 105.84 | 90.17 |
| SMAUG-T-T | 672 | 832 | 608 | Decapsulate | 33.88 | 25.34 |

### Interpreting the measurements

**AIMer.** At each parameter level the small variant reduced the signature
size and took longer to sign and verify. The ratios divide the small
variant's mean by the fast variant's mean. For example, at level 256 the
small variant saved 11,136 bytes per signature and used about 7.5 times
as much signing time.

| Level | Bytes saved | Reduction | 3.5.10 sign / verify | 3.6.5 sign / verify |
| ---: | ---: | ---: | ---: | ---: |
| 128 | 2240 | 32.3% | 7.60× / 8.19× | 7.57× / 8.19× |
| 192 | 5088 | 33.0% | 7.77× / 8.29× | 7.79× / 8.34× |
| 256 | 11136 | 35.5% | 7.50× / 8.07× | 7.50× / 8.08× |

**HAETAE.** Signing had the largest mean of its three operations at every
level. For HAETAE-5 on 3.5.10 the median was 959.01 µs, the p95 was
3,397.43 µs and the p99 was 4,735.73 µs. On 3.6.5 those values were
860.26 µs, 3,380.57 µs and 5,357.56 µs. A lower median coincided with a
higher p99 in this run. The mean alone hides that spread.

**KEMs.** Key generation had the largest mean for every NTRU+ profile.
For NTRUplus-1152 it averaged 48.42 and 48.66 µs, while encapsulation
averaged 20.45 and 21.43 µs. Decapsulation had the largest mean in all
four SMAUG-T profiles. SMAUG-T-3 on 3.5.10 illustrates why the maximum
needs context. Its single highest decapsulation time was 1,134.95 µs
and its p99 was 55.38 µs. These timings locate the cost at the EVP
operation level. They do not identify the internal function responsible.

### Highest mean by family

| Profile | Operation | 3.5.10 mean (µs) | 3.6.5 mean (µs) |
| --- | --- | ---: | ---: |
| AIMer-256s | sign | 50881.83 | 50875.88 |
| HAETAE-5 | sign | 1251.44 | 1224.12 |
| NTRUplus-1152 | keygen | 48.42 | 48.66 |
| SMAUG-T-5 | decapsulate | 66.66 | 65.01 |

### OpenSSL 3.5.10 1 Dec 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 60.18 | 64.07 | 66.25 | 71.83 | 191.38 |
| AIMer-128f | sign | 926.14 | 995.55 | **1013.71** | 1106.27 | 2123.89 |
| AIMer-128f | verify | 789.59 | 841.90 | 857.14 | 935.55 | 2684.55 |
| AIMer-128s | keygen | 60.47 | 66.72 | 69.13 | 83.12 | 260.47 |
| AIMer-128s | sign | 7234.83 | 7686.02 | **7699.18** | 8040.93 | 9766.59 |
| AIMer-128s | verify | 6600.78 | 7004.44 | 7024.26 | 7388.97 | 8625.24 |
| AIMer-192f | keygen | 170.76 | 185.34 | 187.33 | 203.09 | 302.65 |
| AIMer-192f | sign | 2804.77 | 3030.84 | **3037.49** | 3185.32 | 4754.68 |
| AIMer-192f | verify | 2417.49 | 2657.42 | 2658.73 | 2797.30 | 4284.47 |
| AIMer-192s | keygen | 169.34 | 184.27 | 187.78 | 203.08 | 561.75 |
| AIMer-192s | sign | 21987.20 | 23511.25 | **23595.91** | 24801.43 | 32277.31 |
| AIMer-192s | verify | 20446.14 | 21994.18 | 22046.81 | 23159.55 | 26620.48 |
| AIMer-256f | keygen | 480.05 | 540.69 | 545.80 | 596.41 | 907.11 |
| AIMer-256f | sign | 6205.06 | 6769.53 | **6781.64** | 7082.17 | 8303.20 |
| AIMer-256f | verify | 5116.03 | 5583.59 | 5585.26 | 5837.68 | 8466.31 |
| AIMer-256s | keygen | 487.01 | 540.82 | 545.76 | 595.01 | 935.20 |
| AIMer-256s | sign | 48797.74 | 50742.07 | **50881.83** | 52389.36 | 74880.24 |
| AIMer-256s | verify | 43200.52 | 44988.00 | 45082.68 | 46469.74 | 52684.07 |
| HAETAE-2 | keygen | 27.05 | 156.68 | 208.86 | 562.55 | 1247.40 |
| HAETAE-2 | sign | 119.89 | 509.58 | **657.81** | 1852.76 | 4895.05 |
| HAETAE-2 | verify | 29.96 | 32.42 | 33.43 | 37.75 | 183.03 |
| HAETAE-3 | keygen | 48.93 | 234.49 | 332.15 | 983.60 | 2084.87 |
| HAETAE-3 | sign | 185.18 | 570.79 | **815.74** | 2101.01 | 6642.33 |
| HAETAE-3 | verify | 51.20 | 55.46 | 56.62 | 62.92 | 231.05 |
| HAETAE-5 | keygen | 59.96 | 200.15 | 259.32 | 626.72 | 1614.41 |
| HAETAE-5 | sign | 228.35 | 959.01 | **1251.44** | 3397.43 | 9212.63 |
| HAETAE-5 | verify | 61.33 | 67.20 | 68.94 | 76.65 | 201.58 |
| NTRUplus-768 | keygen | 26.07 | 27.24 | **28.48** | 32.55 | 146.34 |
| NTRUplus-768 | encapsulate | 13.18 | 14.03 | 14.23 | 15.30 | 33.70 |
| NTRUplus-768 | decapsulate | 13.81 | 14.53 | 14.87 | 15.83 | 82.12 |
| NTRUplus-864 | keygen | 31.52 | 32.54 | **33.33** | 35.62 | 123.31 |
| NTRUplus-864 | encapsulate | 16.38 | 17.63 | 17.96 | 18.91 | 98.38 |
| NTRUplus-864 | decapsulate | 17.63 | 18.95 | 19.73 | 20.41 | 232.88 |
| NTRUplus-1152 | keygen | 38.25 | 44.90 | **48.42** | 71.53 | 162.78 |
| NTRUplus-1152 | encapsulate | 18.92 | 19.68 | 20.45 | 23.69 | 186.46 |
| NTRUplus-1152 | decapsulate | 20.48 | 21.14 | 21.88 | 24.68 | 70.61 |
| SMAUG-T-1 | keygen | 15.97 | 16.87 | 17.41 | 19.44 | 113.34 |
| SMAUG-T-1 | encapsulate | 15.72 | 16.58 | 17.08 | 17.68 | 179.68 |
| SMAUG-T-1 | decapsulate | 20.43 | 21.38 | **22.34** | 22.83 | 202.95 |
| SMAUG-T-3 | keygen | 30.21 | 33.08 | 34.36 | 39.34 | 283.21 |
| SMAUG-T-3 | encapsulate | 30.23 | 32.24 | 33.03 | 37.59 | 111.10 |
| SMAUG-T-3 | decapsulate | 38.01 | 40.48 | **42.31** | 45.68 | 1134.95 |
| SMAUG-T-5 | keygen | 50.05 | 52.89 | 54.32 | 60.64 | 183.39 |
| SMAUG-T-5 | encapsulate | 49.07 | 52.66 | 54.17 | 62.92 | 317.26 |
| SMAUG-T-5 | decapsulate | 60.61 | 64.95 | **66.66** | 77.00 | 237.76 |
| SMAUG-T-T | keygen | 16.55 | 17.23 | 17.48 | 18.22 | 45.15 |
| SMAUG-T-T | encapsulate | 15.27 | 16.03 | 16.27 | 18.04 | 36.38 |
| SMAUG-T-T | decapsulate | 21.21 | 21.88 | **22.45** | 25.16 | 88.66 |

### OpenSSL 3.6.5 29 Sep 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 60.34 | 63.73 | 65.95 | 75.85 | 179.31 |
| AIMer-128f | sign | 926.59 | 995.83 | **1013.28** | 1105.68 | 2152.84 |
| AIMer-128f | verify | 788.20 | 840.07 | 856.47 | 941.20 | 1973.37 |
| AIMer-128s | keygen | 60.60 | 67.00 | 70.19 | 86.81 | 221.73 |
| AIMer-128s | sign | 7215.56 | 7664.79 | **7673.34** | 8029.27 | 10100.23 |
| AIMer-128s | verify | 6604.07 | 6999.74 | 7018.31 | 7327.31 | 9052.18 |
| AIMer-192f | keygen | 169.16 | 184.79 | 187.19 | 201.10 | 468.93 |
| AIMer-192f | sign | 2785.13 | 3023.16 | **3029.01** | 3172.88 | 4402.20 |
| AIMer-192f | verify | 2405.23 | 2652.33 | 2655.02 | 2788.79 | 4538.56 |
| AIMer-192s | keygen | 169.00 | 186.12 | 187.85 | 203.79 | 282.68 |
| AIMer-192s | sign | 22028.61 | 23506.29 | **23596.88** | 24823.97 | 37920.95 |
| AIMer-192s | verify | 20699.09 | 22049.57 | 22132.79 | 23116.60 | 34758.51 |
| AIMer-256f | keygen | 480.48 | 540.78 | 544.80 | 594.66 | 955.09 |
| AIMer-256f | sign | 6206.54 | 6764.40 | **6780.01** | 7096.99 | 8684.51 |
| AIMer-256f | verify | 5108.59 | 5591.32 | 5593.50 | 5840.15 | 8467.75 |
| AIMer-256s | keygen | 488.67 | 544.41 | 549.93 | 596.01 | 970.86 |
| AIMer-256s | sign | 48729.65 | 50738.05 | **50875.88** | 52368.01 | 72528.12 |
| AIMer-256s | verify | 43415.53 | 45069.43 | 45194.29 | 46662.74 | 57066.08 |
| HAETAE-2 | keygen | 27.48 | 159.05 | 216.75 | 587.19 | 1065.19 |
| HAETAE-2 | sign | 119.19 | 435.68 | **626.11** | 1755.62 | 4891.52 |
| HAETAE-2 | verify | 29.98 | 32.54 | 33.54 | 38.71 | 114.05 |
| HAETAE-3 | keygen | 48.51 | 242.93 | 339.36 | 950.17 | 1728.86 |
| HAETAE-3 | sign | 183.57 | 638.95 | **810.10** | 2069.30 | 5202.37 |
| HAETAE-3 | verify | 50.99 | 55.48 | 57.27 | 65.07 | 239.05 |
| HAETAE-5 | keygen | 61.18 | 212.70 | 274.78 | 688.64 | 2418.02 |
| HAETAE-5 | sign | 227.76 | 860.26 | **1224.12** | 3380.57 | 11126.40 |
| HAETAE-5 | verify | 61.12 | 67.13 | 68.55 | 77.11 | 260.28 |
| NTRUplus-768 | keygen | 26.16 | 27.47 | **28.26** | 32.46 | 116.02 |
| NTRUplus-768 | encapsulate | 12.77 | 14.05 | 14.24 | 15.22 | 28.34 |
| NTRUplus-768 | decapsulate | 13.71 | 14.54 | 14.84 | 15.73 | 71.22 |
| NTRUplus-864 | keygen | 31.05 | 31.91 | **32.86** | 37.49 | 141.55 |
| NTRUplus-864 | encapsulate | 15.85 | 17.00 | 17.69 | 20.20 | 162.55 |
| NTRUplus-864 | decapsulate | 17.30 | 18.21 | 18.73 | 20.57 | 65.86 |
| NTRUplus-1152 | keygen | 38.33 | 45.28 | **48.66** | 71.97 | 293.89 |
| NTRUplus-1152 | encapsulate | 19.57 | 21.08 | 21.43 | 24.22 | 77.26 |
| NTRUplus-1152 | decapsulate | 21.28 | 22.41 | 23.00 | 26.05 | 87.21 |
| SMAUG-T-1 | keygen | 16.43 | 17.23 | 17.77 | 18.24 | 226.34 |
| SMAUG-T-1 | encapsulate | 15.41 | 16.45 | 16.69 | 18.85 | 42.93 |
| SMAUG-T-1 | decapsulate | 20.11 | 21.15 | **21.93** | 24.35 | 182.01 |
| SMAUG-T-3 | keygen | 31.22 | 33.46 | 34.45 | 39.34 | 201.34 |
| SMAUG-T-3 | encapsulate | 30.11 | 31.94 | 32.82 | 37.19 | 127.94 |
| SMAUG-T-3 | decapsulate | 37.77 | 40.41 | **41.57** | 47.08 | 149.65 |
| SMAUG-T-5 | keygen | 52.15 | 56.93 | 57.66 | 63.99 | 233.27 |
| SMAUG-T-5 | encapsulate | 49.08 | 51.81 | 53.15 | 61.59 | 243.92 |
| SMAUG-T-5 | decapsulate | 60.38 | 63.72 | **65.01** | 74.19 | 175.13 |
| SMAUG-T-T | keygen | 16.11 | 16.64 | 17.00 | 17.88 | 74.75 |
| SMAUG-T-T | encapsulate | 14.78 | 15.25 | 15.52 | 16.77 | 68.27 |
| SMAUG-T-T | decapsulate | 19.91 | 20.38 | **20.65** | 22.20 | 42.53 |

## Reproducing the run

Use a fresh checkout containing the tested 1.0.4 sources. The 1.0.3 base
commit alone lacks these checks. The [build instructions](README.md#build-from-source)
list the toolchain. Validation also uses Python 3.10+, CMake, GNU patch,
coreutils and pthreads. The benchmark commands below use Bash and
`taskset`. Run from the repository root.

Set `PREFIX35` and `PREFIX36` to the OpenSSL 3.5.10 and 3.6.5 installation
roots. Set `LIB35` and `LIB36` to the corresponding directories containing
`libcrypto.so`. Set `KPQC_ARCHIVES` to a directory containing the original
`AIMer.zip`, `HAETAE.zip`, `NTRU+.zip` and `SMAUG-T.zip` files from the
pinned revisions. Missing archives leave TC-014 blocked. Keep fresh logs
in a separate directory to preserve the original evidence.

### Build and exercise both runtimes

```bash
set -euo pipefail
export KPQC_ARCHIVES
: "${KPQC_ARCHIVES:?Set the original archive directory}"
run=$(mktemp -d)
printf 'Evidence directory %s\n' "$run"
scripts/validate.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35" \
    --peer-prefix "$PREFIX36" --peer-libdir "$LIB36" \
    2>&1 | tee "$run/validate.log"

build35=bin/3.5.10/release
build36=bin/3.6.5/release
sha256sum "$build35"/{bm-kpqc,providers/autobricks-kpqc.so} \
          "$build36"/{bm-kpqc,providers/autobricks-kpqc.so}
for mode in routine exhaustive
do
    extra=()
    if [[ "$mode" == exhaustive ]]; then extra=(--exhaustive); fi
    python3 scripts/matrix.py "${extra[@]}" \
        "$build35" "$LIB35" 3.5.10 "$build36" "$LIB36" 3.6.5 \
        2>&1 | tee "$run/$mode.log"
done
```

Check for two clean validation results and four ordered runtime pairs.
The routine and exhaustive summaries must show 36 signature-only rows
each and 56 and 252 signed rows respectively. For the incremental build
check, the original run used disposable source copies. In each copy the
tester touched `src/native/aimer.c`, rebuilt with verbose Cargo output,
then repeated with `src/native/entropy_bridge.h`. Each rebuild marked the
crate dirty and reproduced the original module bytes.

### Run the diagnostic builds

```bash
for mode in asan tsan
do
    extra=()
    if [[ "$mode" == tsan ]]; then extra=(--tsan); fi
    scripts/sanitize.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35" \
        "${extra[@]}" 2>&1 | tee "$run/3.5-$mode.log"
    scripts/sanitize.sh --openssl-prefix "$PREFIX36" --openssl-libdir "$LIB36" \
        "${extra[@]}" 2>&1 | tee "$run/3.6-$mode.log"
done
```

A detector startup failure leaves that run incomplete. Preserve the
diagnostic and record any retry separately. A successful TSan run must
reach the TC-031 pass line after all ten workloads.

### Collect and verify the performance logs

In the same shell, set `CPU35` and `CPU36` to distinct available logical
CPUs. The recorded run used 2 and 6. Each command below selects its own
release module and runtime library.

```bash
LD_LIBRARY_PATH="$LIB35" taskset -c "$CPU35" "$build35/bm-kpqc" \
    --provider-path "$build35/providers" --samples 1000 >"$run/3.5.log" &
pid35=$!
LD_LIBRARY_PATH="$LIB36" taskset -c "$CPU36" "$build36/bm-kpqc" \
    --provider-path "$build36/providers" --samples 1000 >"$run/3.6.log" &
pid36=$!
wait "$pid35"
wait "$pid36"
python3 scripts/check-benchmark.py "$run/3.5.log" "$run/3.6.log" \
    >"$run/timings.md"
```

The checker expects 16,000 sequential sample rows, 48 unique operation
summaries, 16 successful functional records and a final `result=PASS` per
runtime. The following digests identify the original local logs used in
this report. New runs generate fresh randomness and timing values, so
compare coverage and outcomes when repeating the test.

| File relative to `bin/104/` | SHA-256 |
| --- | --- |
| `3.5/final.log` | `4a4c5fcc1afaa691ce764e35f1c31680407e2a3d88ba6320d2c31851eca5df71` |
| `3.6/final.log` | `5d7150d401e48f02816aedb7f991bccd829005918da80368108bc1f404965018` |
| `routine-final.log` | `ba262b202d5e57396fa705bf2aef3c9ffd24b11fbd3bbf9bf282156befc63d58` |
| `exhaustive-final.log` | `e257bd5eef41b9a6e4458ae8bfe3e8cf6a56e1b6170d0687dabf34862a101282` |

---

The remaining sections retain the historical results and limitations
recorded for each earlier version. The 1.0.4 assessment appears above.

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

## Version 1.0.1 environment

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

## Version 1.0.1 commands

```sh
OPENSSL_PREFIX=<OpenSSL 3.5.10 installation prefix>

scripts/validate.sh \
    --openssl-prefix "$OPENSSL_PREFIX"

LD_LIBRARY_PATH="$OPENSSL_PREFIX/lib" \
    bin/bm-kpqc \
    --provider-path ./bin/providers \
    --samples 1000
```

## Version 1.0.1 functional results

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

## Version 1.0.1 bottleneck analysis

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

## Version 1.0.1 evidence and limitations

- The final log contained exactly 1,000 sample records for each of the 16
  profiles; count checks found no missing profile.
- `cargo test`, shell syntax validation, JSON parsing and `git diff --check`
  passed.
- HAETAE and SMAUG-T warning causes were corrected as recorded local patches.
  Native C compilation treats warnings as errors, and the final validation log
  contains no compiler warning.
- Results describe this test environment and are not a cross-machine hardware
  comparison.
