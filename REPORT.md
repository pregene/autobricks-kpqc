# Autobricks KpqC Test Report

## Version 1.0.14 — Provider startup and package verification

2026-12-28 · Unsigned integration candidates from the local development tree.
The source base was fc04aed with the provider startup changes applied.
The results below apply to the exact [candidate hashes](package/manifest.json).
They do not certify the module or constitute approval to publish.

### Build and verification history

Docker Desktop was stopped on the initial attempt. The previous temporary
runtime directories were absent. The first metadata check also rejected the
1.0.13 package manifest with the 1.0.14 source. After Docker Engine 29.9.3
started, seven OpenSSL source archives were checked against their SHA-256
files and missing runtimes were built. Builds used Rust 1.89.0, locked
dependencies and OpenSSL 3.5.10 headers. The compiler containers ran without
network access. The host wrote the image reference after linking because
the compiler images lacked Python.

The initial candidate build established new binary and archive hashes.
The subsequent build used package/build-docker.sh and package/build-archive.py.
All five archives matched the first candidates byte for byte. The version
check passed. Substituting either the 1.0.13 manifest or its dependency
document in a disposable tree produced the expected rejection. TC-046
verified the primary archive's 19 members and rejected ten invalid variants.

### Extracted packages

[TC-058](test/TC-058-binary-matrix.md) used one fixed module and benchmark
per platform. Each cell below represents one successful provider load,
16 distinct functional passes and 48 samples. All 35 combinations passed
(560 profile executions and 1,680 samples per matrix run). Each run reported
the expected OpenSSL runtime and 1.0.14 benchmark banner. The 3.5.10 runs
also checked version and help. Ubuntu ran in Docker with read-only mounts
and networking disabled. Both ARM64 rows used emulation. Windows ran
natively via WSL interop.

| Target | 3.0.2 | 3.1.8 | 3.2.6 | 3.3.7 | 3.4.8 | 3.5.10 | 3.6.5 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Ubuntu 22.04 amd64 | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| Ubuntu 22.04 arm64 | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| Ubuntu 24.04 amd64 | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| Ubuntu 24.04 arm64 | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| Windows x86_64 | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

[TC-060](test/TC-060-package-boundary.md) ran 30 probes on OpenSSL 3.5.10.
Counts are experimental TLS signature schemes observed in default, explicit
API and configuration-file loading order. Each probe checked provider
identity, version and standard algorithm availability.

| Target | Production | Separate test module | Archive SHA-256 |
| --- | --- | --- | --- |
| ubuntu-22.04-amd64 | 0 / 0 / 0 | 0 / 9 / 9 | `32acfff556d642151f7d759a3547a767538848c9935352f07d5ee0135b626815` |
| ubuntu-22.04-arm64 | 0 / 0 / 0 | 0 / 9 / 9 | `35d95dac32a044b24045aeb717f722e49cfcc621134f6e8099ca69f30565d6cf` |
| ubuntu-24.04-amd64 | 0 / 0 / 0 | 0 / 9 / 9 | `d6499564a65f964a9d12649710567acc8f461c93bbc400b3a54f171dc58746ad` |
| ubuntu-24.04-arm64 | 0 / 0 / 0 | 0 / 9 / 9 | `087c072f0d83bea16e99a09758589bce7d8c619f5b4306314faaee0c231761c4` |
| windows-x86_64 | 0 / 0 / 0 | 0 / 9 / 9 | `01e66a7c25d8b3903e91c934369f845a481712d70c64ff3d5eb066f1bb5d7d62` |

### Startup and functional tests

[TC-061](test/TC-061-provider-post.md) exercised a normal module and four
failure conditions on private copies. The known-answer fault used a matching
file digest to distinguish POST failure from an integrity mismatch.
The initial parallel log joined two successful results on a single line.
The evidence check rejected that log. Output was serialized for the rerun.

The repeated TC-058 run again passed all 35 combinations. For TC-061,
all 35 normal controls returned exit code 0. The 140 negative cases
(35 each for missing reference, incorrect reference, appended data and
incorrect known answer) returned exit code 1 with an OpenSSL initialization
failure and no benchmark output. All 175 individual rows were checked
against the expected platform, runtime, case and exit code.

The private evidence index (`SHA256SUMS`) has SHA-256
`ef2351bd7c351db121181e7397f716350307681dd7b4724128e452bfebdecdfd`.
It covers both TC-058 runs, command logs, libcrypto digests, build records
and separate TC-060 and TC-061 results. Reproduce the package tests with
`scripts/binary-matrix.py`, `scripts/package-boundary.py` and
`scripts/package-post.py` using the private configuration described in
[TC-058](test/TC-058-binary-matrix.md).

The Linux amd64 source candidate built against OpenSSL 3.6.5 passed the
15 OpenSSL, public Rust and internal callback cases. These included attempts
before initialization and repeated calls after failure. The panic gate
completed all 16 profiles. The 1.0.14 native suite also passed TC-029
(100 upstream cases for each of 16 profiles), TC-030 (ten shared and mixed
workloads through 32 threads), TC-055 (437,824 heap bytes after warmup and
after 100 rounds), and TC-059 (nine streaming signature profiles).

The integrity boundary assumes administrator protection of the installed
image and its directory. The check cannot authenticate a replacement of
both verifier and reference.

### Release verification

A Docker rebuild from the public source tree reproduced all five pinned
archives. The extracted packages passed TC-058, TC-060 and TC-061 again.
For the Ubuntu 22.04 amd64 archive, scripts/test-release.sh verified staged
installation and removal. OpenSSL 3.5.10 and 3.6.5 each passed all 16
profiles from both the extracted and installed layouts. Each runtime
verified nine roots, nine intermediates and 16 leaf certificates, rejected
80 invalid chains and denied seven attempts to use KEM keys for signing.

Production TLS 1.3 tests used OpenSSL's ML-DSA profiles across four ordered
runtime pairs. All 12 mutual TLS sessions passed with 24,000 messages
and 72 negative cases rejected. These certificate and TLS results apply
only to the primary Linux package.

## Version 1.0.13 — Streaming regression and package isolation

2026-12-23 · Unsigned integration candidates. This build adds a C regression
fixture and test runners. The production callbacks in `src/provider/stream.h`
are unchanged from 1.0.12.

### Linux x86-64 source tests

| Check | OpenSSL 3.5.10 | OpenSSL 3.6.5 |
| --- | --- | --- |
| Reference and provider known-answer tests | 1,600 each | 1,600 each |
| [TC-059](test/TC-059-stream.md) release-linked fixture | 9/9 | 9/9 |
| TC-059 with C ASan, UBSan and leak detection | 9/9 | 9/9 |
| Rust ASan with leak detection | 4/4 | 4/4 |
| TC-030 TSan shared and mixed workloads under GDB | 10/10 | 10/10 |
| TC-055 heap bytes after warmup and after 100 rounds | 435,600 → 435,600 | 431,296 → 431,296 |

TC-059 exercised fragmented 65,537-byte input, empty and invalid input,
length overflow, failed buffer growth and duplication, recovery, deep copies,
short output, tampering and 100 reset/copy/free cycles per profile. No
sanitizer diagnostics were reported in completed runs. Direct TSan launches
failed at startup with unexpected memory mappings. The same executables
completed under GDB with address randomization enabled, after retries.
These observations cover the exercised paths only.

The initial TC-014 run lacked the original ZIPs. A separate rerun verified
the four pinned downloads and reproduced all four patched source trees.
TC-015 counted 1,600 cases. The exhaustive TC-032/033 exchange passed 252
messages across four ordered runtime pairs, nine signatures and seven KEMs.

Initial X.509 runs encountered a missing default configuration and
not-yet-valid certificates. The CSR check now uses an explicit empty
configuration. TC-040 checks valid chains one hour inside the test window,
requires error 9 before issuance and error 10 after expiry, and retains
the missing intermediate, wrong root and tampering checks.

Each runtime completed 12 local mTLS sessions with production and test
providers and rejected 72 negative cases. The nine private schemes used
the separate test build. The concurrency check reached 32 workers.

### Extracted binaries

[TC-058](test/TC-058-binary-matrix.md) ran the same provider and benchmark
on OpenSSL 3.0.2, 3.1.8, 3.2.6, 3.3.7, 3.4.8, 3.5.10 and 3.6.5. Each run
passed 16 functional profiles and collected 48 samples. The 35 runs cover
560 profile executions and 1,680 samples.

[TC-060](test/TC-060-package-boundary.md) used OpenSSL 3.5.10. The last
two columns report the number of private TLS signatures for default,
explicit API and configuration-file loading, in that order.

| Platform | TC-058 runtimes | Production | Separate test control |
| --- | --- | --- | --- |
| Ubuntu 22.04 amd64 | 7/7 | 0 / 0 / 0 | 0 / 9 / 9 |
| Ubuntu 22.04 arm64 (emulated) | 7/7 | 0 / 0 / 0 | 0 / 9 / 9 |
| Ubuntu 24.04 amd64 | 7/7 | 0 / 0 / 0 | 0 / 9 / 9 |
| Ubuntu 24.04 arm64 (emulated) | 7/7 | 0 / 0 / 0 | 0 / 9 / 9 |
| Windows x86_64 (native via WSL) | 7/7 | 0 / 0 / 0 | 0 / 9 / 9 |

All 30 probes passed. No production module exposed a capability callback
or accepted any of the nine private TLS names. ML-DSA-44 and X25519MLKEM768
remained selectable. The four test markers and ASan/TSan initialization
symbols were absent from the extracted modules and benchmarks.

TC-046 additionally exercised staged installation and removal on Ubuntu
22.04 amd64 using the extracted package. Both runtimes passed nine root
and intermediate pairs, 16 leaves, 80 invalid chain checks and seven denied
KEM signing attempts each. Production ML-DSA mTLS over X25519MLKEM768
passed 12 sessions, 24,000 messages and 72 rejection checks across the four
ordered runtime pairs. This scope applies only to the amd64 22.04 archive.

### Rebuild evidence

Two separate Docker builds produced identical bytes for all ten binary
inputs and five archives. The builder verified [the manifest](package/manifest.json).

| Archive | SHA-256 |
| --- | --- |
| `autobricks-kpqc-1.0.13-ubuntu-22.04-amd64.tar.gz` | `bf4016922bd42d50fd108bf003b515d6bb66956f1a7b317e1dde391dd40e551c` |
| `autobricks-kpqc-1.0.13-ubuntu-22.04-arm64.tar.gz` | `46db06dd1f776011c767a6190c239dcf331992102d14e6a21e77c88846b98773` |
| `autobricks-kpqc-1.0.13-ubuntu-24.04-amd64.tar.gz` | `b1e838a5823afe92c53328406bf17a1f1c316a7b485c50cc19a3eccd910ec451` |
| `autobricks-kpqc-1.0.13-ubuntu-24.04-arm64.tar.gz` | `aa00d6e2a3aaeb0211edeada48e6ece49ab5147f01c5acf73e2c484352d77a43` |
| `autobricks-kpqc-1.0.13-windows-x86_64.zip` | `e824b9d186ad345567ff6ef15eac20718875c45034c08ece39ad00dbff5f4e65` |

### Retrospective checks on 1.0.12

The TC-059 fixture also passed against 1.0.12 on both runtimes, with nine
profiles each in release and ASan/UBSan builds. TC-060 repeated all 30
probes on the five original 1.0.12 archives listed below, using matching
1.0.12 controls. Each platform had the same 0/0/0 and 0/9/9 results.
The initial 1.0.12 validation stopped during X.509 tests. The completed
regression above applies to 1.0.13. No 1.0.12 archive was replaced.

## Version 1.0.12 — Binary compatibility and reproducibility

2026-12-23 · [TC-058](test/TC-058-binary-matrix.md) · Unsigned local
integration candidates. These results do not qualify the published 1.0.11
archives. TC-057 below reports a separate Linux source build per runtime.

### Fixed binaries across OpenSSL runtimes

Each cell records the number of functional profiles that passed out of 16.
Each row reused one extracted provider and benchmark, built with OpenSSL
3.5.10 headers. The runner checked both SHA-256 digests before and after
each execution and matched the loaded runtime version to the requested one.

| Candidate | 3.0.2 | 3.1.8 | 3.2.6 | 3.3.7 | 3.4.8 | 3.5.10 | 3.6.5 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Ubuntu 22.04 amd64 | 16 | 16 | 16 | 16 | 16 | 16 | 16 |
| Ubuntu 22.04 arm64 (emulated) | 16 | 16 | 16 | 16 | 16 | 16 | 16 |
| Ubuntu 24.04 amd64 | 16 | 16 | 16 | 16 | 16 | 16 | 16 |
| Ubuntu 24.04 arm64 (emulated) | 16 | 16 | 16 | 16 | 16 | 16 | 16 |
| Windows x86_64 (native) | 16 | 16 | 16 | 16 | 16 | 16 | 16 |

**35/35 combinations passed.** The three samples per profile produced
1,680 samples across 560 profile runs. The benchmark exercises key generation,
signature verification, KEM operations, public key exchange and rejection cases.
The matrix does not cover TLS or X.509. The seven columns represent specific
patch versions only. The 3.0.2 libraries were built from the upstream tag.
The Ubuntu system OpenSSL package was not substituted for that build.

### Build and archive evidence

Rust 1.89.0, Python 3.12.8 and Docker on x86-64. Ubuntu 22.04 and 24.04
build images used GCC for amd64 and the GNU AArch64 cross compiler for arm64.
The Windows build used MinGW-w64 on Ubuntu 22.04. Linux tests ran in
matching Ubuntu containers. Windows tests ran on Windows via WSL interop.
The [manifest](package/manifest.json) records separate provider, benchmark
and archive digests. The final two independent builds in this environment
produced identical bytes for all five archives.

| Archive | SHA-256 |
| --- | --- |
| `autobricks-kpqc-1.0.12-ubuntu-22.04-amd64.tar.gz` | `529b617eb80c44f8caf2f8e13ed298b2711c8a1247cd30f1fb6705e11b9bbbd7` |
| `autobricks-kpqc-1.0.12-ubuntu-22.04-arm64.tar.gz` | `bb51eb13803e7e03ecb783e2260174fea721827519f11516b083571175ed0738` |
| `autobricks-kpqc-1.0.12-ubuntu-24.04-amd64.tar.gz` | `10bcb3b77d2a57be0b0d997508e1ee5db9d2cdd07307406f8a3e97daf851c429` |
| `autobricks-kpqc-1.0.12-ubuntu-24.04-arm64.tar.gz` | `a9cb57e4002464a4b54f554d171344c4dfe99eaaf67ca70bf6473ea81b9e4a73` |
| `autobricks-kpqc-1.0.12-windows-x86_64.zip` | `b2ef8415bdbc4a48b4ec9e567f47f501e6448603c7f4e7774220176a08f96b69` |

Run the [Docker build procedure](README.md#rebuild-a-platform-candidate)
and `python3 scripts/binary-matrix.py "$CONFIG"` to repeat the checks.
The recorded hashes depend on the toolchain and packaging environment.

### Failures and retests

- The 1.0.11 tag retained 1.0.10 dependency and package metadata. Its
  archive builder stopped with `Inconsistent KpqC dependency`. The 1.0.12
  version check rejected each older file substituted individually from
  that tag (manifest, dependency list, Cargo manifest, lockfile and package
  README). It passed with the current files.
- The initial Windows rebuild differed in PE timestamps and checksums.
  Disabling linker timestamps for both binaries restored matching hashes.
  The complete matrix passed again with the final ZIP.
- Two earlier TC-046 runs stopped during certificate verification with
  OpenSSL error 9 (certificate not yet valid). The full rerun passed
  without disabling time validation. The cause remains unconfirmed.

### Additional coverage for Ubuntu 22.04 amd64 only

TC-046 verified 19 members and rejected ten altered archives. It passed
staged installation and removal, provider separation, and DER and PEM
persistence on OpenSSL 3.5.10 and 3.6.5. Each runtime verified nine roots,
nine intermediates and 16 leaves, rejected 64 invalid chains and denied
seven KEM signers. The production-only ML-DSA mTLS test across both
runtimes passed 12 sessions with 24,000 messages and 72 expected rejections.
These checks do not cover the other four packages. The original vendor
ZIP files remain unavailable for TC-014.

## Version 1.0.12 — License packaging

2026-12-23 · Ubuntu 22.04.5 amd64. The local archive check (TC-046)
verified all 19 members, including LICENSE and the third-party notices.
The extracted benchmark passed all 16 profiles with one sample each on
OpenSSL 3.5.10 and 3.6.5. TC-015 checked the inventory of 1,600 cases.
TC-014 could not repeat source archive comparisons because the four
upstream ZIP files were unavailable. No release assets were replaced.

## Version 1.0.11 development — TC-057

Linux x86-64, 2026-12-23. Each build used its matching OpenSSL installation.
The compatibility runner checked production identity, DER and PEM round trips,
independent process exchange, certificate operations and a one-sample benchmark.

| OpenSSL | Production profiles | Verified CSRs | TLS 1.3 mTLS |
| --- | --- | --- | --- |
| 3.0.2 | 16 PASS | 9 PASS | Excluded |
| 3.1.8 | 16 PASS | 9 PASS | Excluded |
| 3.2.6 | 16 PASS | 9 PASS | PASS with Autobricks PQC |
| 3.3.7 | 16 PASS | 9 PASS | PASS with Autobricks PQC |
| 3.4.8 | 16 PASS | 9 PASS | PASS with Autobricks PQC |
| 3.5.10 | 16 PASS | 9 PASS | PASS with native OpenSSL |
| 3.6.5 | 16 PASS | 9 PASS | PASS with native OpenSSL |

Each X.509 run verified nine roots, nine intermediates and 16 leaves,
rejected 64 invalid chains and denied all seven KEM signers. The CSR checks
used AES-256-CBC encrypted private keys. Both directions passed certificate
and process exchange for 3.0.2 with 3.6.5 and 3.2.6 with 3.5.10.
Four Rust unit tests and the native key validation, recovery and erasure
probe passed on 3.0.2.

| mTLS endpoints | Successful sessions | Expected rejections |
| --- | ---: | ---: |
| 3.2.6 and 3.5.10 | 48 | 288 |
| 3.3.7 and 3.5.10 | 48 | 288 |
| 3.4.8 and 3.5.10 | 48 | 288 |
| 3.5.10 and 3.6.5 | 48 | 288 |

Each matrix includes both same-version controls and both cross-version
directions over local sockets. All negotiated X25519MLKEM768. Each matrix
included 12 ML-DSA sessions with the production KPQC module present and
36 AIMer or HAETAE sessions using the explicitly enabled test module.
Autobricks PQC 1.0.4 supplied the older endpoints with ML-DSA and the hybrid
group (module SHA-256 `4d85cfb5de2ca418d3b8e5ee01a48330dd8be289dcc5a0bdfc35bf004be21b16`).
NTRU+ and SMAUG-T were exercised as EVP KEMs only.

Initial failures included a 3.0 certificate key mismatch, missing streaming
signature callbacks, CLI encapsulation options and newer header definitions.
The reruns used public component comparison for certificate keys, buffered
signature updates, EVP encapsulation on older readers and compatible API
definitions. This run did not repeat the full release KAT, sanitizer,
memory usage or packaging suites.

## Version 1.0.10

Ubuntu 22.04 amd64, 2026-12-23. Both runtimes passed 1,600 adapter
known-answer cases each. TC-054 observed zeroed private key buffers in
64 C paths per runtime and in the Rust key release test. The observation
point was immediately before deallocation.

TC-055 ran both processes concurrently for ten warm-up rounds followed by
100 measured rounds across 16 profiles. Each process recorded 11 samples.

| OpenSSL | RSS start → end (KiB) | PSS start → end (KiB) | glibc heap used (bytes) |
| --- | ---: | ---: | ---: |
| 3.5.10 | 14,092 → 14,284 | 12,287 → 12,291 | 435,920 |
| 3.6.5 | 14,124 → 14,316 | 12,319 → 12,613 | 431,008 |

Heap usage stayed constant. RSS stabilized after the first interval.
PSS varies as shared pages are apportioned between processes. Samples
exclude transient peaks and do not establish long-term memory behavior.

TC-056 confirmed Rust AddressSanitizer instrumentation in the LLVM IR
for signature keys, KEM keys and the entropy callback. All four tests
passed per runtime with leak detection enabled. The precompiled standard
library and external OpenSSL libraries were outside the instrumentation scope.

The unsigned integration archive passed TC-046 staged installation,
runtime checks and removal. TC-052 used a disposable test key.
Archive SHA-256 was
`95126bbae0b0b3faaae27c321664b108158e65c7de7023d74eb86773770ae603`.

## TC-055 and TC-056 follow-up on 2026-12-23

### TC-055 process memory

Each Linux process loaded one production provider, warmed up for ten
rounds and completed 100 measured rounds across 16 profiles. The table
shows the sequential runs. RSS and PSS are in KiB, with baseline, observed
range and final value. The three glibc columns are bytes and stayed
constant across all 11 samples per process.

| OpenSSL | RSS | PSS | Heap used | Arena | Mapped |
| --- | ---: | ---: | ---: | ---: | ---: |
| 3.5.10 | 14,088 / 14,088–14,280 / 14,280 | 12,575 / 12,575–12,577 / 12,577 | 435,888 | 7,749,632 | 0 |
| 3.6.5 | 14,148 / 14,148–14,340 / 14,340 | 12,635 / 12,635–12,637 / 12,637 | 430,944 | 7,741,440 | 0 |

Both RSS readings rose by 192 KiB in the first interval and then held
steady. PSS ended 2 KiB above baseline in each sequential run. In a
separate concurrent run PSS rose by 591 and 623 KiB respectively, with
unchanged heap usage. PSS accounts for shared pages proportionally.
The samples represent the whole test process after cleanup and exclude
transient operation peaks. They do not establish 24-hour stability.

### TC-056 Rust instrumentation

Both runtimes passed four library tests with rustc 1.103.0-nightly
(bd0fb336e) on x86_64-unknown-linux-gnu. The test executable's LLVM IR
contained AddressSanitizer report calls in Rust signature key pair, KEM
key pair and entropy callback code. Leak detection completed outside
the ptrace-restricted sandbox. No sanitizer finding was reported.
This separate build leaves the production toolchain unchanged.

## TC-054 follow-up on 2026-12-23

The [private key erasure test](TESTCASE.md#tc-054--private-key-erasure)
ran after the 1.0.9 release. For each of OpenSSL 3.5.10 and 3.6.5, the
optimized C dispatcher fixture observed 64 cleared private key buffers
across 16 profiles and four paths. ASan with leak detection and UBSan
repeated those checks successfully outside the ptrace-restricted sandbox.
Both debug and release Rust tests observed four cleared key vectors per run.
A one-byte test marker triggered the C rejection check in a temporary build.
The Rust negative control detected uncleared synthetic data.

The adapter tests cleared their private key buffers and passed 1,600
known-answer cases per runtime. Both rebuilt production modules matched
the released 1.0.9 module byte for byte. These observations apply to the
selected allocations immediately before deallocation.

## Version 1.0.9 candidate

Tested on 2026-12-23 on Ubuntu 22.04.5 amd64 with GCC 11.4.0, Rust 1.89.0
and OpenSSL 3.5.10 and 3.6.5. The independent candidate build and both
runtime builds produced byte-identical production modules. The package uses
the benchmark compiled against 3.5.10.

### Source and credential changes

TC-014 reconstructed the pinned archives and local patches for AIMer V3.0
(47 files), HAETAE 1.2.1 (68), NTRU+ at `0c648674f33c` (67) and SMAUG-T
1.2.1 (72). The NTRU+ responses stayed identical. The HAETAE and SMAUG-T
response files changed for every profile in those families. The independent
upstream generators and native adapters each reproduced all 1,600 cases
on both runtimes. TC-050 rejected four mismatched archive digests and an
omitted patch.

The initial compatibility check failed for all six HAETAE directions.
Version 1.0.9 now uses [separate signature OIDs](README.md#key-formats-and-object-identifiers).
**Reissue HAETAE-signed certificates before cutover.** Each runtime passed
32 version-pair rows with the following expected outcomes.

| Test | Result |
| --- | --- |
| TC-047 | NTRU+ 768, 864 and 1152 accepted the upper canonical boundary and rejected noncanonical input. Failed outputs were zeroed. |
| TC-048 | HAETAE-2, 3 and 5 accepted same-version signatures and certificates and rejected cross-version ones. Each 1.0.8 encrypted test key issued a verifiable 1.0.9 certificate with unchanged key OID and new signature OIDs. |
| TC-049 | All four SMAUG-T profiles propagated entropy failure, recovered and agreed on secrets in both directions. |
| TC-053 | Both versions restored all 16 encrypted key types with identical public encodings. AIMer signatures and all seven KEMs worked in both directions. |

### Functional and packaging evidence

| Test | Result |
| --- | --- |
| TC-002 through TC-010, TC-012 through TC-022, TC-025 through TC-030 | Unit, EVP, panic gate, incremental rebuild, provenance, exchange, identity, recovery and concurrency checks passed. Concurrency reached 32 workers. |
| TC-023, TC-031, TC-051 | ASan with leak detection and UBSan completed on both runtimes. Per runtime, 256 single-bit changes and 1,024 truncated SPKI or encrypted PKCS#8 inputs passed their rejection or secret mismatch checks. The X.509 runner also rejected three DER truncations per leaf. These are bounded mutation tests. |
| TC-032, TC-033 | Four runtime pairs passed 36 standalone signature exchanges and 252 signed messages. |
| TC-034 through TC-040 | Each runtime restored 16 profiles in PEM and DER. All four issuer/reader combinations verified nine roots, nine intermediates and 16 leaves each, rejected 64 invalid chains and denied seven KEM signers. |
| TC-041 through TC-045 | Production and isolated providers passed 48 TLS 1.3 sessions and 288 negative scenarios across four combinations. ML-DSA exchanged 24,000 messages. Production exposed no test schemes. |
| TC-046, TC-052 | The 18-member archive passed inventory checks, staged installation, removal, both runtimes and 12 production TLS sessions with 72 rejection cases. A disposable signer verified the delivery inventory. Modified bytes, missing signature and another key were rejected. No official release signature was produced. |

The sandbox prevented the initial leak check. The complete reruns used an
environment that supports LeakSanitizer. GCC ThreadSanitizer startup was
intermittent, including an early segmentation fault on 3.5.10 and an
unexpected memory mapping on 3.6.5. Each runtime subsequently completed
all ten thread workloads without a TSan diagnostic. The startup issue
remains unresolved.

| Candidate artifact | SHA-256 |
| --- | --- |
| Ubuntu 22.04 amd64 archive | `fc9692cd5097b83ce371adb221c83960a7a60db83ae184590efa37b1e94a24ac` |
| libautobricks_kpqc_1.0.9.so | `c67f45b6627722a94b67a132c4ab651ff18bf7450c0fa8abc1e2525b74fae5ed` |
| bm-kpqc | `bd162db4884045b950ab7efbc10563c2beef01a7a0807f17c0b21bbbe8a49aa0` |

### 1.0.9 performance results

TC-011 and TC-024 used 1,000 samples per profile and runtime. The validator
independently recomputed all 48 summaries per runtime from the 16,000 sample
rows. Units are microseconds. Bold means identify the highest mean operation
within each profile. Both runtime runs overlapped other regression workloads.
These results describe the observed runs and are unsuitable for ranking
runtime versions.

| OpenSSL | Family | Highest mean operation | Mean (µs) |
| --- | --- | --- | ---: |
| 3.5.10 | AIMer | AIMer-256s sign | 54343.52 |
| 3.5.10 | HAETAE | HAETAE-5 sign | 2383.69 |
| 3.5.10 | NTRUplus | NTRUplus-1152 keygen | 45.63 |
| 3.5.10 | SMAUG-T | SMAUG-T-5 decapsulate | 65.36 |
| 3.6.5 | AIMer | AIMer-256s sign | 54307.64 |
| 3.6.5 | HAETAE | HAETAE-5 sign | 2193.44 |
| 3.6.5 | NTRUplus | NTRUplus-1152 keygen | 46.96 |
| 3.6.5 | SMAUG-T | SMAUG-T-5 decapsulate | 66.95 |

### OpenSSL 3.5.10 1 Dec 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 62.06 | 65.69 | 67.24 | 73.87 | 170.55 |
| AIMer-128f | sign | 958.99 | 1029.83 | **1044.92** | 1116.70 | 2279.59 |
| AIMer-128f | verify | 811.07 | 875.27 | 886.74 | 957.47 | 1958.00 |
| AIMer-128s | keygen | 64.38 | 68.45 | 69.77 | 75.90 | 246.50 |
| AIMer-128s | sign | 7705.78 | 8193.06 | **8265.21** | 8817.01 | 13203.50 |
| AIMer-128s | verify | 6974.25 | 7409.56 | 7493.02 | 7975.01 | 15419.04 |
| AIMer-192f | keygen | 177.82 | 191.63 | 194.47 | 216.71 | 307.13 |
| AIMer-192f | sign | 2955.09 | 3154.32 | **3170.67** | 3340.18 | 4607.15 |
| AIMer-192f | verify | 2520.30 | 2744.31 | 2758.85 | 2914.61 | 4472.09 |
| AIMer-192s | keygen | 181.67 | 194.06 | 197.91 | 217.65 | 446.62 |
| AIMer-192s | sign | 23671.58 | 26282.76 | **26452.90** | 28464.67 | 47026.12 |
| AIMer-192s | verify | 21816.99 | 24394.00 | 24605.12 | 26739.36 | 39463.92 |
| AIMer-256f | keygen | 554.68 | 610.41 | 634.27 | 816.61 | 1215.09 |
| AIMer-256f | sign | 7325.02 | 7745.35 | **7909.06** | 8810.25 | 12732.57 |
| AIMer-256f | verify | 5973.33 | 6381.15 | 6543.77 | 7413.79 | 11829.48 |
| AIMer-256s | keygen | 560.55 | 625.83 | 666.36 | 1033.35 | 1269.17 |
| AIMer-256s | sign | 49529.63 | 53056.82 | **54343.52** | 59310.91 | 140019.33 |
| AIMer-256s | verify | 43959.11 | 47110.98 | 48342.18 | 53035.49 | 130456.87 |
| HAETAE-2 | keygen | 28.42 | 142.64 | 195.65 | 531.54 | 1118.32 |
| HAETAE-2 | sign | 210.32 | 875.71 | **1245.80** | 3593.31 | 7407.39 |
| HAETAE-2 | verify | 30.59 | 33.14 | 34.40 | 38.87 | 91.28 |
| HAETAE-3 | keygen | 48.28 | 231.10 | 320.38 | 863.48 | 1806.80 |
| HAETAE-3 | sign | 328.43 | 1246.39 | **1612.41** | 4339.51 | 9895.70 |
| HAETAE-3 | verify | 51.82 | 55.42 | 57.24 | 64.16 | 145.26 |
| HAETAE-5 | keygen | 59.83 | 182.15 | 245.85 | 616.21 | 1504.03 |
| HAETAE-5 | sign | 395.24 | 1634.35 | **2383.69** | 6612.74 | 19929.13 |
| HAETAE-5 | verify | 61.10 | 66.52 | 68.88 | 77.10 | 189.65 |
| NTRUplus-768 | keygen | 26.15 | 26.63 | **27.44** | 28.91 | 157.89 |
| NTRUplus-768 | encapsulate | 13.17 | 13.90 | 14.32 | 15.10 | 94.24 |
| NTRUplus-768 | decapsulate | 14.72 | 15.96 | 16.19 | 17.34 | 86.32 |
| NTRUplus-864 | keygen | 37.08 | 37.56 | **38.52** | 42.03 | 124.79 |
| NTRUplus-864 | encapsulate | 16.88 | 17.36 | 18.06 | 18.92 | 110.04 |
| NTRUplus-864 | decapsulate | 19.64 | 20.20 | 21.28 | 22.70 | 141.15 |
| NTRUplus-1152 | keygen | 36.68 | 41.55 | **45.63** | 67.98 | 136.93 |
| NTRUplus-1152 | encapsulate | 19.07 | 19.67 | 20.21 | 20.99 | 100.39 |
| NTRUplus-1152 | decapsulate | 21.79 | 22.42 | 23.51 | 25.16 | 199.54 |
| SMAUG-T-1 | keygen | 16.64 | 17.75 | 18.30 | 20.09 | 94.48 |
| SMAUG-T-1 | encapsulate | 15.63 | 16.42 | 16.98 | 18.37 | 123.33 |
| SMAUG-T-1 | decapsulate | 20.12 | 21.25 | **21.69** | 24.11 | 95.02 |
| SMAUG-T-3 | keygen | 32.66 | 34.63 | 36.22 | 39.95 | 159.38 |
| SMAUG-T-3 | encapsulate | 32.01 | 33.76 | 34.77 | 38.58 | 117.97 |
| SMAUG-T-3 | decapsulate | 37.39 | 39.68 | **40.50** | 45.22 | 136.91 |
| SMAUG-T-5 | keygen | 50.53 | 53.26 | 54.83 | 61.67 | 137.10 |
| SMAUG-T-5 | encapsulate | 51.01 | 53.72 | 55.38 | 61.96 | 203.87 |
| SMAUG-T-5 | decapsulate | 59.94 | 63.14 | **65.36** | 72.92 | 203.95 |
| SMAUG-T-T | keygen | 16.55 | 17.17 | 18.38 | 20.43 | 182.57 |
| SMAUG-T-T | encapsulate | 15.48 | 16.29 | 17.13 | 19.22 | 144.88 |
| SMAUG-T-T | decapsulate | 21.19 | 22.21 | **23.01** | 26.19 | 105.70 |

### OpenSSL 3.6.5 29 Sep 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 62.02 | 66.00 | 67.34 | 73.57 | 151.69 |
| AIMer-128f | sign | 960.49 | 1029.72 | **1041.24** | 1112.14 | 2160.42 |
| AIMer-128f | verify | 806.99 | 877.85 | 886.95 | 956.66 | 2082.68 |
| AIMer-128s | keygen | 62.70 | 68.43 | 69.91 | 76.66 | 271.13 |
| AIMer-128s | sign | 7690.06 | 8198.44 | **8290.50** | 8794.86 | 16448.71 |
| AIMer-128s | verify | 6976.83 | 7414.67 | 7501.69 | 8025.97 | 14379.88 |
| AIMer-192f | keygen | 176.93 | 193.19 | 197.32 | 222.49 | 435.09 |
| AIMer-192f | sign | 2925.43 | 3158.37 | **3180.12** | 3382.28 | 4102.61 |
| AIMer-192f | verify | 2541.77 | 2745.40 | 2761.87 | 2925.92 | 3766.64 |
| AIMer-192s | keygen | 181.65 | 193.76 | 197.19 | 216.08 | 325.33 |
| AIMer-192s | sign | 23604.98 | 26314.48 | **26471.60** | 28511.75 | 34706.22 |
| AIMer-192s | verify | 21797.19 | 24427.29 | 24607.64 | 26354.34 | 36192.88 |
| AIMer-256f | keygen | 553.97 | 612.48 | 635.26 | 773.52 | 1250.38 |
| AIMer-256f | sign | 7232.54 | 7771.25 | **7922.51** | 8796.37 | 13043.54 |
| AIMer-256f | verify | 6032.43 | 6393.95 | 6577.37 | 7377.93 | 13640.70 |
| AIMer-256s | keygen | 560.92 | 627.95 | 681.98 | 1106.03 | 1280.96 |
| AIMer-256s | sign | 49438.47 | 53189.55 | **54307.64** | 59050.12 | 130497.77 |
| AIMer-256s | verify | 43886.16 | 47200.73 | 48395.57 | 52901.90 | 128874.57 |
| HAETAE-2 | keygen | 28.30 | 140.46 | 198.06 | 559.37 | 1378.30 |
| HAETAE-2 | sign | 213.87 | 1019.35 | **1341.51** | 3742.66 | 8359.08 |
| HAETAE-2 | verify | 30.54 | 33.04 | 34.04 | 38.36 | 103.52 |
| HAETAE-3 | keygen | 48.16 | 259.81 | 337.22 | 912.29 | 1664.24 |
| HAETAE-3 | sign | 325.16 | 1234.87 | **1622.69** | 4417.25 | 10711.08 |
| HAETAE-3 | verify | 51.74 | 55.28 | 57.32 | 63.90 | 198.49 |
| HAETAE-5 | keygen | 59.71 | 183.44 | 246.30 | 617.25 | 1542.86 |
| HAETAE-5 | sign | 392.66 | 1608.89 | **2193.44** | 6108.97 | 13566.51 |
| HAETAE-5 | verify | 61.10 | 66.41 | 68.32 | 77.42 | 196.45 |
| NTRUplus-768 | keygen | 25.08 | 26.51 | **27.19** | 29.20 | 76.89 |
| NTRUplus-768 | encapsulate | 13.17 | 13.71 | 13.93 | 14.31 | 106.51 |
| NTRUplus-768 | decapsulate | 14.49 | 15.77 | 16.03 | 16.39 | 137.28 |
| NTRUplus-864 | keygen | 37.12 | 37.48 | **39.06** | 43.25 | 122.77 |
| NTRUplus-864 | encapsulate | 16.93 | 17.40 | 17.97 | 18.85 | 99.21 |
| NTRUplus-864 | decapsulate | 19.71 | 20.23 | 21.13 | 21.50 | 171.84 |
| NTRUplus-1152 | keygen | 36.80 | 42.99 | **46.96** | 68.75 | 114.86 |
| NTRUplus-1152 | encapsulate | 19.23 | 20.39 | 20.67 | 21.89 | 37.57 |
| NTRUplus-1152 | decapsulate | 22.02 | 23.28 | 23.75 | 24.92 | 165.88 |
| SMAUG-T-1 | keygen | 16.10 | 16.81 | 17.67 | 19.83 | 121.05 |
| SMAUG-T-1 | encapsulate | 15.66 | 16.62 | 17.20 | 19.20 | 96.16 |
| SMAUG-T-1 | decapsulate | 22.40 | 23.56 | **24.00** | 26.13 | 65.23 |
| SMAUG-T-3 | keygen | 31.30 | 33.00 | 34.19 | 38.40 | 156.75 |
| SMAUG-T-3 | encapsulate | 29.92 | 31.63 | 32.45 | 36.47 | 115.00 |
| SMAUG-T-3 | decapsulate | 38.73 | 40.80 | **41.88** | 46.62 | 148.23 |
| SMAUG-T-5 | keygen | 51.75 | 54.48 | 56.37 | 64.71 | 156.95 |
| SMAUG-T-5 | encapsulate | 48.73 | 51.32 | 52.69 | 59.70 | 164.18 |
| SMAUG-T-5 | decapsulate | 61.63 | 64.63 | **66.95** | 75.58 | 327.09 |
| SMAUG-T-T | keygen | 16.04 | 16.65 | 17.59 | 19.34 | 136.71 |
| SMAUG-T-T | encapsulate | 16.16 | 16.59 | 17.63 | 19.60 | 150.91 |
| SMAUG-T-T | decapsulate | 21.47 | 22.05 | **22.82** | 25.94 | 166.90 |

## Version 1.0.8 result

On 2026-12-17 the Ubuntu 22.04 amd64 candidate passed TC-001 through
TC-046 across the runs below. The production module exposes all 16 EVP
profiles and zero private-use TLS signature schemes, even under explicit
activation. A separate test module exposes the nine schemes only after
opt-in. The archive contains one production module and one benchmark.

### Environment and coverage for 1.0.8

| Item | Measured configuration |
| --- | --- |
| Host | Ubuntu 22.04.5 LTS, WSL2, x86-64, Linux 6.18.58.1-microsoft-standard-WSL2 |
| CPU | Intel Core i9-13900F, 32 logical CPUs |
| Tools | Rust 1.89.0, GCC 11.4.0, Cargo locked dependencies, C11 |
| OpenSSL | 3.5.10 and 3.6.5, each with matching development headers and shared libraries |
| Build | Local 1.0.8 source candidate, optimized Rust cdylib, panic abort, stripped symbols |
| Network scope | Independent local processes with connected socket pairs. No external TLS service was used. |

On 2026-12-17 all four upstream main branches matched the
[adopted commit IDs and archive hashes](README.md#upstream-revision-records).
No vendor source changed. The routine run covered 56 signed-message rows. Its initial TC-014
was blocked by missing original ZIPs. We fetched the four archives at
the revisions in [the vendor manifest](vendor/manifest.json), verified
their SHA-256 values and repeated the complete validator with the archives
and `--exhaustive` in a fresh source copy. It exited zero with no blocked
items, compiler warnings or mismatched vectors. The counts below describe
each suite separately, without adding repeated runs.

| Cases | Observed result |
| --- | --- |
| TC-001, 014, 015, 029 | Reconstructed AIMer (47 files), HAETAE (61), NTRU+ (70) and SMAUG-T (63), including local patches and license checks. Per runtime, 1,600 upstream vectors and 1,600 adapter cases passed. |
| TC-002 | All three Rust tests passed per runtime. Signature tampering, malformed KEM lengths and entropy failure were exercised. |
| TC-003–010, 016–018, 028 | All 16 key managers loaded. Nine signature and seven KEM profiles passed public-key exchange, pair checks, malformed input and failure tests. Two valid pairs per profile passed and mixed halves failed. |
| TC-011, 024 | 16,000 measured rows, 48 checked summaries and 16 functional results per runtime. Detailed statistics follow below. |
| TC-012 | PG-001 through PG-005 passed twice, once per runtime. Invalid input and missing providers produced controlled exits. |
| TC-013, 045 | Both variants rebuilt on shared header and adapter changes. Only the test variant rebuilt on the TLS test header change. Both runtimes passed all three activation modes for each variant. |
| TC-019, 020, 025, 032, 033 | Four ordered runtime pairs, 36 signature rows, 56 routine signed messages and 252 exhaustive signed messages covering 9 signatures × 7 KEMs × 4 pairs. |
| TC-021, 022, 030 | Entropy and allocation failure recovery on all profiles. Independent processes and shared-provider threads at 2, 4, 8, 16 and 32 workers. |
| TC-023, 031 | ASan/UBSan and TSan completed on each runtime. See startup diagnostics below. |
| TC-026, 027 | RSA-3072 key issuance, derived public key, self-signature and certificate key match passed. RSA-OAEP recovered the input and rejected an unrelated private key. |
| TC-034–036 | 32 PEM/DER round trips per runtime across 16 profiles, including protected private-key recovery and rejection tests. |
| TC-037–040 | Each of four writer/reader combinations passed 9 root, 9 issuer and 16 leaf cases. Each rejected 64 invalid chains and 7 KEM signing attempts. |
| TC-041–044 | 48 authenticated TLS sessions and 288 expected handshake failures. ML-DSA delivered 24,000 binary messages. |
| TC-046 | Verified all 18 members, rejected 10 mutated archives, ran the extracted module on both runtimes and removed an alternate-root installation. |

**Sanitizer diagnostics.** The instrumented C tests completed without a
reported memory error, undefined behavior or data race. The Rust runtime
and prebuilt OpenSSL libraries were outside the C instrumentation.
GCC ThreadSanitizer intermittently failed to reserve memory on WSL2.
One repeat for 3.6.5 exited with signal 11 before the first workload.
A debugger reproduced a fault in `__sanitizer::internal_mmap` during
`__tsan::InitializeAllocator` before `main`. Startup failures were excluded
from pass counts. Separate successful invocations returned zero and ran
all ten workloads per runtime. TSan startup remains host-dependent.

### Production boundary for 1.0.8

The production builder recorded an empty Cargo feature set, the compiler
definition `KPQC_TEST_MTLS=0` and 17 native archives (one provider and 16
adapters). The provider archive held only the compatibility and dispatcher
objects. The only exported definition was `OSSL_provider_init`. The module
links to libcrypto without a libssl dependency. Clean repeat builds gave
byte-identical modules and benchmarks for each respective runtime.

| TC-045 load mode | Production schemes | Test schemes | Private scheme selection |
| --- | ---: | ---: | --- |
| Ordinary | 0 | 0 | Rejected in both |
| Explicit provider parameters | 0 | 9 | Accepted in test only |
| OpenSSL configuration | 0 | 9 | Accepted in test only |

Each row ran in fresh processes on both runtimes. The production dispatch
table lacked the capabilities slot. The positive control checked each code
point, name, security strength and TLS/DTLS bound. The ML-DSA-44 and
hybrid group controls remained available. In isolated builds, setting
`CARGO_FEATURE_TEST_MTLS=0` while omitting the test header still produced
the production module. Enabling the test feature without the header failed
as required. The test-only module SHA-256 on both builds was
`ea1e09ea1381b6a361927d6fe2d6f7414c91c0744351a3ecd6a4692f0a60b7b5`.

### 1.0.8 mutual TLS

TLS 1.3 negotiated `X25519MLKEM768` and `TLS_AES_256_GCM_SHA384`.
Each profile had its own root, intermediate, server and client credentials.
All identities were issued using the production provider and OpenSSL
default provider. Each verified session completed ping/pong and TLS
shutdown. Negative runs omitted a client certificate, changed either
trust anchor, changed the server name, offered only classical X25519 or
used an incorrect chain OID. Each of the six errors was required to produce
the corresponding rejection.

| Profile | Security bits | Public key bytes | Signature bytes | Runtime pairs | Messages | Verified payload bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ML-DSA-44 | 128 | 1,312 | 2,420 | 4 | 8,000 | 34,843,200 |
| ML-DSA-65 | 192 | 1,952 | 3,309 | 4 | 8,000 | 34,843,200 |
| ML-DSA-87 | 256 | 2,592 | 4,627 | 4 | 8,000 | 34,843,200 |

For each ML-DSA session both directions sent 1,000 messages, cycling through
16, 256, 1,024, 4,096 and 16,385 bytes. The 12 sessions verified 104,529,600
bytes. The 36 experimental sessions used only ping/pong. The packaged
ML-DSA run repeated the 12-session workload independently.

**Session elapsed time in milliseconds.** Each row averages four ordered
server/client pairs. Timings include process launch, handshake, traffic and
shutdown. Certificate issuance is measured separately. The workloads differ
between ML-DSA and the other profiles.

| Module and profile | 3.5/3.5 | 3.5/3.6 | 3.6/3.5 | 3.6/3.6 | Mean |
| --- | ---: | ---: | ---: | ---: | ---: |
| Production ML-DSA-44 | 42.267 | 44.382 | 42.216 | 42.778 | 42.911 |
| Production ML-DSA-65 | 42.807 | 43.927 | 42.888 | 41.662 | 42.821 |
| Production ML-DSA-87 | 44.093 | 43.967 | 42.406 | 44.289 | 43.689 |
| Test AIMer-128f | 67.173 | 66.416 | 65.409 | 65.830 | 66.207 |
| Test AIMer-128s | 128.856 | 129.765 | 127.733 | 130.026 | 129.095 |
| Test AIMer-192f | 83.866 | 84.121 | 86.756 | 85.110 | 84.963 |
| Test AIMer-192s | 277.655 | 279.544 | 276.142 | 274.073 | 276.853 |
| Test AIMer-256f | 110.575 | 114.197 | 112.424 | 112.808 | 112.501 |
| Test AIMer-256s | 521.078 | 544.794 | 501.758 | 509.922 | 519.388 |
| Test HAETAE-2 | 61.483 | 58.077 | 59.719 | 60.689 | 59.992 |
| Test HAETAE-3 | 57.706 | 59.962 | 61.635 | 61.784 | 60.272 |
| Test HAETAE-5 | 59.921 | 60.092 | 64.264 | 60.861 | 61.284 |
| Packaged ML-DSA-44 | 61.945 | 48.242 | 45.501 | 44.943 | 50.158 |
| Packaged ML-DSA-65 | 50.633 | 77.094 | 54.376 | 54.798 | 59.225 |
| Packaged ML-DSA-87 | 51.267 | 50.132 | 46.910 | 49.466 | 49.444 |

### Certificate operation timings for 1.0.8

Each value is the mean elapsed time in milliseconds for the indicated
OpenSSL CLI operation, including process startup. Columns identify writer
and reader installations. Counts apply to one combination.

| Operation | Count | 3.5/3.5 | 3.5/3.6 | 3.6/3.5 | 3.6/3.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| genpkey | 34 | 56.953 | 57.342 | 55.835 | 59.578 |
| pkey | 34 | 73.424 | 73.449 | 72.033 | 77.066 |
| req | 9 | 87.367 | 89.194 | 87.166 | 92.769 |
| verify_ca | 18 | 16.383 | 16.787 | 16.434 | 17.297 |
| issue | 25 | 91.441 | 90.970 | 90.116 | 95.662 |
| verify_chain | 32 | 34.057 | 33.529 | 34.212 | 35.756 |
| convert | 48 | 2.433 | 2.231 | 2.422 | 2.492 |
| extract | 16 | 2.970 | 2.648 | 2.887 | 2.975 |
| sign | 9 | 88.478 | 87.616 | 88.497 | 92.450 |
| verify | 9 | 11.954 | 11.490 | 12.016 | 12.951 |
| encap | 7 | 2.392 | 2.047 | 2.372 | 2.506 |
| decap | 7 | 56.701 | 55.174 | 55.144 | 60.070 |

### 1.0.8 package verification

| Artifact | Value |
| --- | --- |
| Candidate | `autobricks-kpqc-1.0.8-ubuntu-22.04-amd64.tar.gz` (272,666 bytes) |
| Archive SHA-256 | `3e11839a418c98550cee007918846fd31d518a25d148541edaea004ab60d6fcf` |
| `libautobricks_kpqc_1.0.8.so` SHA-256 | `460c64727f467b34cbcce609839ca0320730e006494fd269a418a611254def1f` |
| `bm-kpqc` SHA-256 | `94b612119f5721f91907fb473fe9aaf2502ae7a929373a18e279fc7b0f35b0dc` |

The benchmark used 3.5.10 headers. The 3.5.10 and 3.6.5 provider builds
had the same digest. Rebuilding the archive produced identical bytes.
The verified inventory contained five directories, eleven regular files
and two relative links to the versioned library. The rejection suite
caught missing execute permission, writable provider, incorrect owner,
stale link, duplicate, extra and missing entries, hard link, altered hash
and test activation text even with an updated fixture digest.

Both runtimes passed banner and help checks and three-sample runs of
all 16 profiles from the extracted archive and an alternate installation
root. Extracted-module tests repeated all production activation checks,
32 storage cases and one X.509 matrix per runtime. The package-only mTLS
suite passed 12 sessions, 72 expected rejections and 24,000 messages.
No experimental TLS session was enabled. Removal left the alternate root
empty. The host installation was unchanged.

### EVP measurements for 1.0.8

Each run used its matching headers and shared libraries. The runs overlapped
with other local tests. These are elapsed-time observations on a shared host.
`scripts/check-benchmark.py` verified 1,000 samples per profile, 48 summaries
and 16 functional results per runtime. Units are microseconds. Bold marks
the slowest mean for each profile. AIMer-256s signing had the highest mean
on both runtimes (55.819 and 56.036 ms), followed by verification (49.774
and 49.960 ms).

#### 1.0.8 with OpenSSL 3.5.10 1 Dec 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 60.92 | 66.82 | 73.67 | 114.73 | 224.14 |
| AIMer-128f | sign | 939.25 | 1011.27 | **1067.35** | 1510.37 | 2117.64 |
| AIMer-128f | verify | 793.77 | 856.88 | 907.41 | 1299.56 | 1864.32 |
| AIMer-128s | keygen | 62.08 | 67.45 | 72.43 | 111.57 | 172.48 |
| AIMer-128s | sign | 7446.17 | 7970.96 | **8306.22** | 10142.57 | 16056.86 |
| AIMer-128s | verify | 6722.87 | 7271.96 | 7601.21 | 9394.08 | 15412.01 |
| AIMer-192f | keygen | 175.97 | 189.34 | 193.39 | 214.21 | 510.75 |
| AIMer-192f | sign | 2857.41 | 3047.60 | **3075.51** | 3259.75 | 4777.20 |
| AIMer-192f | verify | 2463.85 | 2657.85 | 2680.26 | 2857.16 | 3841.18 |
| AIMer-192s | keygen | 174.98 | 188.52 | 191.84 | 213.66 | 550.63 |
| AIMer-192s | sign | 22502.08 | 23854.30 | **24061.42** | 25423.37 | 34990.36 |
| AIMer-192s | verify | 21022.36 | 22200.46 | 22379.37 | 23777.08 | 31358.31 |
| AIMer-256f | keygen | 513.62 | 563.32 | 574.92 | 623.21 | 1655.84 |
| AIMer-256f | sign | 6635.06 | 7163.74 | **7836.21** | 12969.22 | 27642.91 |
| AIMer-256f | verify | 5425.05 | 5903.58 | 6454.94 | 10849.48 | 20987.40 |
| AIMer-256s | keygen | 545.16 | 590.83 | 615.56 | 779.63 | 1232.48 |
| AIMer-256s | sign | 51879.68 | 55348.29 | **55818.75** | 60403.39 | 85535.27 |
| AIMer-256s | verify | 46255.60 | 49368.83 | 49774.38 | 53959.44 | 82882.97 |
| HAETAE-2 | keygen | 31.72 | 158.88 | 233.90 | 660.71 | 1665.37 |
| HAETAE-2 | sign | 136.46 | 580.87 | **770.91** | 2191.09 | 4404.66 |
| HAETAE-2 | verify | 34.12 | 36.35 | 37.90 | 43.48 | 102.28 |
| HAETAE-3 | keygen | 56.40 | 265.58 | 380.37 | 1076.01 | 2354.70 |
| HAETAE-3 | sign | 216.25 | 727.31 | **943.51** | 2619.21 | 6541.79 |
| HAETAE-3 | verify | 58.96 | 62.49 | 65.79 | 90.57 | 151.19 |
| HAETAE-5 | keygen | 69.54 | 237.29 | 314.19 | 838.54 | 1907.28 |
| HAETAE-5 | sign | 262.92 | 924.46 | **1354.03** | 3649.39 | 9356.85 |
| HAETAE-5 | verify | 71.24 | 75.28 | 79.08 | 94.93 | 192.23 |
| NTRUplus-768 | keygen | 30.97 | 32.20 | **38.93** | 55.47 | 177.78 |
| NTRUplus-768 | encapsulate | 15.04 | 16.11 | 19.76 | 26.90 | 75.49 |
| NTRUplus-768 | decapsulate | 16.00 | 17.33 | 21.47 | 29.23 | 152.18 |
| NTRUplus-864 | keygen | 36.72 | 37.97 | **41.44** | 69.29 | 347.19 |
| NTRUplus-864 | encapsulate | 18.27 | 19.41 | 20.87 | 31.95 | 113.79 |
| NTRUplus-864 | decapsulate | 20.04 | 21.23 | 22.96 | 35.89 | 92.40 |
| NTRUplus-1152 | keygen | 44.09 | 51.87 | **56.98** | 86.25 | 342.05 |
| NTRUplus-1152 | encapsulate | 21.56 | 22.63 | 24.07 | 28.69 | 319.19 |
| NTRUplus-1152 | decapsulate | 23.56 | 24.69 | 26.14 | 32.57 | 299.23 |
| SMAUG-T-1 | keygen | 18.82 | 19.44 | 20.65 | 30.90 | 98.22 |
| SMAUG-T-1 | encapsulate | 17.43 | 18.03 | 18.59 | 21.69 | 58.44 |
| SMAUG-T-1 | decapsulate | 23.96 | 24.68 | **25.44** | 29.19 | 92.85 |
| SMAUG-T-3 | keygen | 37.00 | 38.03 | 40.21 | 57.88 | 152.15 |
| SMAUG-T-3 | encapsulate | 34.20 | 35.45 | 37.69 | 51.46 | 314.13 |
| SMAUG-T-3 | decapsulate | 43.74 | 45.56 | **47.94** | 67.47 | 139.61 |
| SMAUG-T-5 | keygen | 58.31 | 60.05 | 62.64 | 71.05 | 372.32 |
| SMAUG-T-5 | encapsulate | 54.90 | 57.29 | 60.91 | 88.13 | 365.77 |
| SMAUG-T-5 | decapsulate | 68.62 | 71.48 | **76.00** | 108.50 | 356.39 |
| SMAUG-T-T | keygen | 18.32 | 19.10 | 19.37 | 20.95 | 33.42 |
| SMAUG-T-T | encapsulate | 17.35 | 18.00 | 19.24 | 24.76 | 144.43 |
| SMAUG-T-T | decapsulate | 22.49 | 23.39 | **25.14** | 35.62 | 150.71 |

#### 1.0.8 with OpenSSL 3.6.5 29 Sep 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 60.93 | 67.65 | 81.71 | 127.45 | 252.00 |
| AIMer-128f | sign | 938.98 | 1012.67 | **1074.30** | 1526.25 | 2147.58 |
| AIMer-128f | verify | 797.33 | 855.88 | 911.70 | 1316.71 | 1908.34 |
| AIMer-128s | keygen | 62.36 | 68.05 | 73.17 | 114.31 | 385.63 |
| AIMer-128s | sign | 7348.84 | 7976.26 | **8351.52** | 10394.92 | 17689.68 |
| AIMer-128s | verify | 6747.13 | 7297.30 | 7637.40 | 9479.82 | 15592.65 |
| AIMer-192f | keygen | 174.83 | 190.19 | 193.93 | 222.73 | 388.16 |
| AIMer-192f | sign | 2846.17 | 3049.29 | **3072.76** | 3261.83 | 5276.25 |
| AIMer-192f | verify | 2471.47 | 2650.58 | 2665.47 | 2825.98 | 3524.10 |
| AIMer-192s | keygen | 174.40 | 189.51 | 193.94 | 215.97 | 581.23 |
| AIMer-192s | sign | 22596.85 | 23851.65 | **24037.34** | 25418.94 | 34122.25 |
| AIMer-192s | verify | 21057.06 | 22211.74 | 22400.71 | 23694.26 | 30521.14 |
| AIMer-256f | keygen | 513.89 | 560.15 | 568.63 | 609.07 | 1025.26 |
| AIMer-256f | sign | 6554.66 | 7171.46 | **7829.26** | 12886.84 | 24833.55 |
| AIMer-256f | verify | 5400.41 | 5919.27 | 6498.44 | 10747.22 | 21731.25 |
| AIMer-256s | keygen | 542.63 | 589.19 | 608.66 | 747.21 | 1108.31 |
| AIMer-256s | sign | 51807.88 | 55521.38 | **56035.61** | 60598.33 | 88961.15 |
| AIMer-256s | verify | 46375.46 | 49539.49 | 49959.81 | 54486.71 | 74008.71 |
| HAETAE-2 | keygen | 31.54 | 175.66 | 234.80 | 648.25 | 1423.19 |
| HAETAE-2 | sign | 137.59 | 583.65 | **734.82** | 2041.34 | 3751.84 |
| HAETAE-2 | verify | 34.54 | 36.46 | 39.48 | 59.33 | 331.07 |
| HAETAE-3 | keygen | 55.44 | 280.02 | 369.92 | 972.97 | 2881.51 |
| HAETAE-3 | sign | 215.23 | 742.61 | **998.65** | 2622.00 | 6723.51 |
| HAETAE-3 | verify | 59.26 | 62.91 | 67.08 | 102.12 | 367.23 |
| HAETAE-5 | keygen | 70.97 | 213.08 | 298.82 | 785.30 | 1976.80 |
| HAETAE-5 | sign | 260.39 | 1103.00 | **1422.86** | 4053.43 | 7768.72 |
| HAETAE-5 | verify | 70.36 | 75.34 | 80.55 | 123.31 | 377.23 |
| NTRUplus-768 | keygen | 30.91 | 31.41 | **33.25** | 41.78 | 181.42 |
| NTRUplus-768 | encapsulate | 14.95 | 15.65 | 17.05 | 25.35 | 110.65 |
| NTRUplus-768 | decapsulate | 15.95 | 16.69 | 18.20 | 27.88 | 101.81 |
| NTRUplus-864 | keygen | 35.92 | 37.02 | **37.79** | 42.11 | 115.81 |
| NTRUplus-864 | encapsulate | 17.94 | 18.95 | 20.22 | 24.31 | 305.08 |
| NTRUplus-864 | decapsulate | 19.70 | 20.66 | 21.62 | 25.49 | 122.29 |
| NTRUplus-1152 | keygen | 43.31 | 51.19 | **55.78** | 85.41 | 221.14 |
| NTRUplus-1152 | encapsulate | 21.50 | 22.41 | 23.63 | 26.87 | 126.88 |
| NTRUplus-1152 | decapsulate | 23.32 | 24.37 | 25.59 | 30.39 | 320.86 |
| SMAUG-T-1 | keygen | 18.09 | 19.09 | 19.89 | 22.73 | 115.37 |
| SMAUG-T-1 | encapsulate | 16.92 | 17.79 | 18.76 | 23.97 | 92.19 |
| SMAUG-T-1 | decapsulate | 23.30 | 24.44 | **25.73** | 29.64 | 330.57 |
| SMAUG-T-3 | keygen | 36.19 | 38.47 | 40.13 | 46.30 | 151.65 |
| SMAUG-T-3 | encapsulate | 33.71 | 35.57 | 36.94 | 41.87 | 349.10 |
| SMAUG-T-3 | decapsulate | 41.19 | 43.76 | **45.26** | 50.38 | 138.68 |
| SMAUG-T-5 | keygen | 59.61 | 62.19 | 64.57 | 74.69 | 184.34 |
| SMAUG-T-5 | encapsulate | 54.33 | 57.47 | 60.93 | 86.68 | 193.20 |
| SMAUG-T-5 | decapsulate | 65.87 | 69.23 | **72.77** | 96.86 | 398.44 |
| SMAUG-T-T | keygen | 18.38 | 18.97 | 20.99 | 30.85 | 149.62 |
| SMAUG-T-T | encapsulate | 17.74 | 18.73 | 20.41 | 29.19 | 331.94 |
| SMAUG-T-T | decapsulate | 23.10 | 24.22 | **25.84** | 36.66 | 139.27 |

### Reproducing 1.0.8

Follow the [validation instructions](README.md#development-validation)
with the original vendor archives. Run the complete validator both with
and without `--exhaustive`. Retain the output from both rebuild checks
and sanitizer modes. For per-runtime measurements use the matching
benchmark and module before checking the two logs together.

```sh
for runtime in 3.5.10 3.6.5
do
    case "$runtime" in
        3.5.10) lib="$LIB35" ;;
        3.6.5) lib="$LIB36" ;;
    esac
    out="$PWD/bin/$runtime/release"
    LD_LIBRARY_PATH="$lib" "$out/bm-kpqc" --provider-path "$out/providers" \
        --samples 1000 > "$runtime.log"
done
python3 scripts/check-benchmark.py 3.5.10.log 3.6.5.log
```

Follow the [package checks](README.md#production-package-verification)
for the deployment subset. The measurements above refer to the local
candidate, before a release commit or public distribution.

## Version 1.0.7 result

**PASS for TC-001 through TC-044** on 2026-12-16 (Asia/Seoul).
The focused [mutual TLS run](README.md#version-107-mutual-tls-sessions)
completed 48 fresh authenticated sessions and rejected all 288 negative
cases. The [release archive](#ubuntu-2204-amd64-package-verification)
passed separate package checks. The run excludes external PKI,
application authorization, deployment and session resumption.

### ML-DSA certificate and message results

**All three ML-DSA profiles passed.** OpenSSL 3.5.10 issued a separate
root CA, intermediate CA, server certificate and client certificate per
profile, for 12 certificates and 12 distinct key pairs. Each set was used
in all four OpenSSL server/client combinations. Both peers authenticated
the chain and checked the leaf key's security bits, public key length and
certificate signature length. These sessions used ordinary provider loading
with the default provider supplying ML-DSA.

| Certificate profile | NIST category | OpenSSL security bits | Public key bytes | Signature bytes | Key and signature OID |
| --- | ---: | ---: | ---: | ---: | --- |
| ML-DSA-44 | 2 | 128 | 1,312 | 2,420 | `2.16.840.1.101.3.4.3.17` |
| ML-DSA-65 | 3 | 192 | 1,952 | 3,309 | `2.16.840.1.101.3.4.3.18` |
| ML-DSA-87 | 5 | 256 | 2,592 | 4,627 | `2.16.840.1.101.3.4.3.19` |

The suffixes identify parameter sets. The security-bit column records
`EVP_PKEY_get_security_bits` for the peer signing key. The categories
and expected byte lengths follow [FIPS 204, Table 2](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.204.pdf#page=25).
Lengths exclude ASN.1 and PEM framing.

| Profile | Negotiated key exchange | Sessions | Client → server | Server → client | Negative tests |
| --- | --- | ---: | ---: | ---: | ---: |
| ML-DSA-44 | `X25519MLKEM768` | 4/4 | 4,000/4,000 | 4,000/4,000 | 24/24 rejected |
| ML-DSA-65 | `X25519MLKEM768` | 4/4 | 4,000/4,000 | 4,000/4,000 | 24/24 rejected |
| ML-DSA-87 | `X25519MLKEM768` | 4/4 | 4,000/4,000 | 4,000/4,000 | 24/24 rejected |

TC-044 verified **24,000 binary messages and 104,529,600 payload bytes**
with zero mismatches. After the initial ping and pong, each session carried
1,000 requests and 1,000 replies. Each direction sent 200 messages of each
size (16, 256, 1,024, 4,096 and 16,385 bytes). Receivers independently
constructed the expected bytes using direction and sequence number,
reassembled short reads and checked every byte. Totals exclude ping and
pong, TLS framing, handshakes and the separate negative cases.

### TLS 1.3 key exchange

Both endpoints reported **`X25519MLKEM768` in all 48 authenticated sessions**.
This [OpenSSL hybrid group](https://docs.openssl.org/3.5/man3/SSL_CTX_set1_curves/)
combines X25519 (ECDH) with ML-KEM-768 (post-quantum key encapsulation).
The [session test](src/test/mtls.c) checked the negotiated group with
`SSL_get0_group_name()` on both peers after each successful handshake.

| OpenSSL server | OpenSSL client | Negotiated key exchange | Sessions |
| --- | --- | --- | ---: |
| 3.5.10 | 3.5.10 | `X25519MLKEM768` | 12/12 |
| 3.5.10 | 3.6.5 | `X25519MLKEM768` | 12/12 |
| 3.6.5 | 3.5.10 | `X25519MLKEM768` | 12/12 |
| 3.6.5 | 3.6.5 | `X25519MLKEM768` | 12/12 |

Each pairing used three ML-DSA, six AIMer and three HAETAE profiles for
certificate and handshake signatures. The key exchange group stayed the
same across all profiles. TC-043 rejected all 48 attempts offering only
X25519. These sessions did not negotiate NTRU+ or SMAUG-T.

### Environment and checks

- Ubuntu 22.04.5 LTS under WSL2, x86-64, Core i9-13900F, GCC 11.4.0
  and Rust 1.89.0. The runner built separate binaries for OpenSSL
  3.5.10 and 3.6.5. Both endpoints checked their headers, runtime and
  provider version. Both release modules had SHA-256
  `1fd0860c2ca786282230e38e7179ba1915ca051bd496702b343e4632897004ed`.
- The primary OpenSSL CLI created a fresh root, issuing CA and distinct
  server and client keys per profile. Each process loaded its own leaf
  and encrypted key, sent its leaf and intermediate, and trusted only
  the configured root. The harness used a local socket pair with no
  public listener.
- Each process required TLS 1.3, a three-certificate verified path,
  the peer's DNS SAN and the selected public-key and signature OIDs at
  every depth. Both checked the peer's CertificateVerify scheme.
  All 48 sessions used the cipher suite `TLS_AES_256_GCM_SHA384`,
  transferred the exact ping and pong records, and completed TLS shutdown.
- OpenSSL supplied ML-DSA and the hybrid group. KpqC supplied AIMer and
  HAETAE through explicitly enabled private-use signature schemes.
  Ordinary provider loading on both runtimes left those schemes absent
  from the TLS signature list.

| Case | Scope | Result |
| --- | --- | ---: |
| TC-041 | ML-DSA-44, ML-DSA-65 and ML-DSA-87 across four ordered runtime pairs | 12/12 |
| TC-042 | Six AIMer profiles and three HAETAE profiles across the same pairs | 36/36 |
| TC-043 | Client certificate absent | 48/48 rejected |
| TC-043 | Server distrusts client root | 48/48 rejected |
| TC-043 | Client distrusts server root | 48/48 rejected |
| TC-043 | Client expects a different server DNS name | 48/48 rejected |
| TC-043 | Client offers X25519 alone | 48/48 rejected |
| TC-043 | Server requires a different certificate algorithm OID | 48/48 rejected |
| TC-044 | ML-DSA request and reply payloads across the 12 sessions | 24,000/24,000 |

A negative case required the expected TLS or X.509 error at the rejecting
endpoint. A child crash, an unavailable algorithm or an arbitrary failed
connection could not satisfy that check. The OID check ran during chain
verification and preserved all standard verification failures.

### Elapsed time per successful session

Values are milliseconds. Column headings identify **server / client**.
Each cell measures one fresh process pair from launch through key loading,
handshake, data exchange, shutdown and process exit. Issuance is excluded.
The mean uses the four runtime pairings. These are functional run timings
with a single observation per cell. They cannot isolate signing cost or
predict network latency.

| Signature profile | 3.5 / 3.5 | 3.5 / 3.6 | 3.6 / 3.5 | 3.6 / 3.6 | Mean |
| --- | ---: | ---: | ---: | ---: | ---: |
| ML-DSA-44 | 43.876 | 42.386 | 42.302 | 45.029 | 43.398 |
| ML-DSA-65 | 44.366 | 41.571 | 44.673 | 45.241 | 43.963 |
| ML-DSA-87 | 45.087 | 47.355 | 42.842 | 43.044 | 44.582 |
| AIMer-128f | 63.005 | 63.465 | 62.405 | 62.304 | 62.795 |
| AIMer-128s | 127.181 | 124.674 | 126.907 | 126.442 | 126.301 |
| AIMer-192f | 80.947 | 80.668 | 81.036 | 81.189 | 80.960 |
| AIMer-192s | 264.831 | 261.530 | 263.869 | 262.135 | 263.091 |
| AIMer-256f | 112.647 | 119.799 | 109.260 | 112.977 | 113.671 |
| AIMer-256s | 481.218 | 484.052 | 483.478 | 489.434 | 484.546 |
| HAETAE-2 | 56.524 | 55.831 | 58.197 | 56.971 | 56.881 |
| HAETAE-3 | 58.059 | 59.695 | 59.312 | 55.917 | 58.246 |
| HAETAE-5 | 56.957 | 60.958 | 59.822 | 57.279 | 58.754 |

The ML-DSA measurements include 1,000 binary request/reply pairs per
session. AIMer and HAETAE measurements cover the initial ping and pong
only. The different workloads preclude a direct performance comparison.

### Reproduction and regression scope

```sh
scripts/validate.sh --mtls-only --openssl-prefix "$PREFIX35" \
    --peer-prefix "$PREFIX36"
```

The final runner summaries were

```text
[TC-044][RESULT] PASS profiles=3 sessions=12 messages=24000
[MTLS][RESULT] PASS profiles=12 pairs=4 sessions=48 rejected=288
```

### Ubuntu 22.04 amd64 package verification

| Item | Verified value |
| --- | --- |
| Archive | `autobricks-kpqc-1.0.7-ubuntu-22.04.tar.gz` |
| Size | 274,525 bytes |
| SHA-256 | `bcc53c5ccf97c66a37960d2d90ff424aa4d46e5c2cd9b32f2283290384b0f5cb` |
| Benchmark SHA-256 | `8896c554f55efbe54dd8734a25c39910b2e3e94a4a327cd51c0a94b8ec3bc7c8` |
| Module | `usr/lib/autobricks/libautobricks_kpqc_1.0.7.so` |
| Loader links | `autobricks-kpqc.so` and `usr/lib/libautobricks_kpqc.so` |

The archive contains one real provider library, the benchmark, installation
instructions, the dependency manifest, licenses and notices. The two links
resolve to the same versioned library. The tested 3.5.10 build matches
the manifest. OpenSSL is supplied separately by the host.

On each runtime the extracted files and an isolated installation passed
the exact banner and help checks, provider discovery and a three-sample
benchmark across all 16 profiles. The encrypted key example recovered a
public key on both runtimes. Removing the isolated installation left no
files or links. No host installation was modified.

The source test endpoints loaded the extracted module and repeated
TC-041 through TC-044. The result matched the source run, with 48 valid
sessions, 288 rejections and 24,000 binary messages. Repeated runs are
excluded from the counts above.

### Release regression

Both clean builds passed the panic gate and three Rust unit tests without
compiler warnings. Each reproduced the release module after separate
incremental rebuilds for the AIMer adapter, entropy header and TLS
capability header. The release validation also recorded the following.

| Scope | Evidence |
| --- | --- |
| Source and adapter vectors | Four archives reconstructed, 1,600 reference and 1,600 adapter cases per runtime |
| Key validation and fault recovery | 16 mismatched pairs rejected, 45 entropy and 110 allocation failures recovered per runtime |
| Independent processes | Four ordered runtime pairs, 36 signature rows, 56 routine and 252 exhaustive signed messages including the routine set |
| Key persistence and X.509 | 32 key round trips per runtime, 16 verified leaves and 64 rejected paths in each of four writer/reader pairs |
| RSA and certificate controls | RSA-OAEP, wrong key, self-signature and public-key comparison passed on both runtimes |
| Concurrency | Five process counts and ten thread workloads per runtime, up to 32 workers |

The sandbox prevented LeakSanitizer from running under ptrace. The
ASan/UBSan suite with leak detection passed outside that sandbox on
both runtimes. ThreadSanitizer initially failed at startup with
`unexpected memory mapping`. The unchanged thread binaries completed
all ten workloads without a race report on retry 6 for 3.5.10 and
retry 10 for 3.6.5. This covers the thread harness only.

### Release EVP measurements

The uninstrumented benchmark recorded 1,000 samples per profile on each
runtime. The checker verified 32,000 sample rows and 96 summaries. The
runs shared the WSL host with other validation jobs on separate benchmark
CPUs. These measurements use the [EVP timing method](#timing-method)
and exclude TLS, certificate handling and network I/O. All times are
microseconds. Bold marks each profile's highest mean.

| Highest mean in each family | Operation | 3.5.10 | 3.6.5 |
| --- | --- | ---: | ---: |
| AIMer-256s | sign | 56290.68 | 56233.48 |
| HAETAE-5 | sign | 1406.19 | 1396.41 |
| NTRUplus-1152 | keygen | 57.47 | 58.74 |
| SMAUG-T-5 | decapsulate | 73.90 | 80.07 |

#### 1.0.7 with OpenSSL 3.5.10 1 Dec 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 61.24 | 64.52 | 66.85 | 74.75 | 186.82 |
| AIMer-128f | sign | 923.11 | 979.54 | **1006.60** | 1131.31 | 2194.39 |
| AIMer-128f | verify | 790.33 | 829.38 | 853.51 | 967.07 | 1711.78 |
| AIMer-128s | keygen | 60.69 | 64.70 | 67.60 | 82.10 | 190.34 |
| AIMer-128s | sign | 7191.39 | 7537.50 | **7663.40** | 8244.37 | 15339.44 |
| AIMer-128s | verify | 6610.84 | 6923.40 | 7035.40 | 7482.19 | 15246.24 |
| AIMer-192f | keygen | 169.67 | 181.51 | 184.54 | 198.50 | 363.80 |
| AIMer-192f | sign | 2793.98 | 3000.41 | **3072.48** | 3500.54 | 6334.91 |
| AIMer-192f | verify | 2445.86 | 2620.80 | 2683.27 | 3058.84 | 5817.37 |
| AIMer-192s | keygen | 173.77 | 191.11 | 198.16 | 243.00 | 362.25 |
| AIMer-192s | sign | 22347.84 | 24002.98 | **24588.33** | 27589.65 | 49060.33 |
| AIMer-192s | verify | 20697.86 | 22421.06 | 22954.48 | 25539.92 | 46445.88 |
| AIMer-256f | keygen | 524.91 | 568.65 | 579.58 | 633.63 | 3292.29 |
| AIMer-256f | sign | 6794.24 | 7259.10 | **7372.79** | 8082.35 | 12032.23 |
| AIMer-256f | verify | 5598.51 | 5967.12 | 6075.64 | 6804.35 | 12383.78 |
| AIMer-256s | keygen | 535.04 | 582.23 | 603.23 | 720.75 | 1139.63 |
| AIMer-256s | sign | 51801.37 | 54785.43 | **56290.68** | 59482.66 | 275883.81 |
| AIMer-256s | verify | 45929.51 | 48426.70 | 50052.86 | 53222.22 | 252426.85 |
| HAETAE-2 | keygen | 32.11 | 160.58 | 237.86 | 691.82 | 1701.97 |
| HAETAE-2 | sign | 138.31 | 597.08 | **824.23** | 2234.70 | 8764.73 |
| HAETAE-2 | verify | 34.64 | 36.90 | 39.43 | 51.51 | 195.44 |
| HAETAE-3 | keygen | 56.07 | 276.33 | 384.29 | 1029.44 | 2571.83 |
| HAETAE-3 | sign | 215.17 | 724.53 | **926.85** | 2486.52 | 5746.87 |
| HAETAE-3 | verify | 58.80 | 62.42 | 65.15 | 73.52 | 212.03 |
| HAETAE-5 | keygen | 70.16 | 231.31 | 305.02 | 761.88 | 2421.68 |
| HAETAE-5 | sign | 261.47 | 933.76 | **1406.19** | 4120.05 | 11539.65 |
| HAETAE-5 | verify | 71.36 | 76.27 | 82.31 | 126.84 | 594.43 |
| NTRUplus-768 | keygen | 30.88 | 31.78 | **35.44** | 57.81 | 211.15 |
| NTRUplus-768 | encapsulate | 14.96 | 15.93 | 16.69 | 25.37 | 52.53 |
| NTRUplus-768 | decapsulate | 15.93 | 16.92 | 17.90 | 25.77 | 139.12 |
| NTRUplus-864 | keygen | 35.98 | 37.46 | **39.21** | 44.77 | 149.42 |
| NTRUplus-864 | encapsulate | 17.94 | 19.19 | 21.82 | 32.26 | 104.37 |
| NTRUplus-864 | decapsulate | 19.58 | 20.89 | 23.78 | 36.05 | 115.92 |
| NTRUplus-1152 | keygen | 45.12 | 53.08 | **57.47** | 89.40 | 232.20 |
| NTRUplus-1152 | encapsulate | 21.96 | 23.02 | 24.87 | 38.15 | 142.06 |
| NTRUplus-1152 | decapsulate | 23.82 | 25.05 | 27.06 | 42.06 | 97.98 |
| SMAUG-T-1 | keygen | 18.63 | 19.17 | 19.49 | 20.18 | 61.01 |
| SMAUG-T-1 | encapsulate | 18.03 | 18.98 | 21.75 | 29.79 | 180.79 |
| SMAUG-T-1 | decapsulate | 23.11 | 24.37 | **27.39** | 37.12 | 118.23 |
| SMAUG-T-3 | keygen | 36.67 | 38.38 | 43.38 | 62.55 | 169.82 |
| SMAUG-T-3 | encapsulate | 34.87 | 37.36 | 41.78 | 59.05 | 159.21 |
| SMAUG-T-3 | decapsulate | 42.49 | 45.55 | **50.41** | 70.58 | 126.95 |
| SMAUG-T-5 | keygen | 63.46 | 66.83 | 70.71 | 111.43 | 203.94 |
| SMAUG-T-5 | encapsulate | 56.06 | 59.45 | 63.46 | 88.93 | 210.32 |
| SMAUG-T-5 | decapsulate | 65.89 | 70.03 | **73.90** | 103.36 | 264.19 |
| SMAUG-T-T | keygen | 17.86 | 18.56 | 19.01 | 19.55 | 67.51 |
| SMAUG-T-T | encapsulate | 17.29 | 18.00 | 18.70 | 21.67 | 75.81 |
| SMAUG-T-T | decapsulate | 23.17 | 24.18 | **25.09** | 28.65 | 97.13 |

#### 1.0.7 with OpenSSL 3.6.5 29 Sep 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 60.13 | 63.89 | 66.09 | 72.42 | 186.42 |
| AIMer-128f | sign | 921.59 | 973.94 | **997.28** | 1120.47 | 2074.65 |
| AIMer-128f | verify | 788.70 | 826.47 | 849.56 | 931.17 | 1931.21 |
| AIMer-128s | keygen | 59.27 | 64.48 | 66.26 | 73.60 | 149.97 |
| AIMer-128s | sign | 7157.47 | 7560.11 | **7670.10** | 8342.11 | 16191.82 |
| AIMer-128s | verify | 6607.53 | 6899.64 | 7018.90 | 7562.33 | 14580.85 |
| AIMer-192f | keygen | 169.44 | 181.48 | 183.93 | 195.96 | 308.61 |
| AIMer-192f | sign | 2791.76 | 2994.30 | **3074.83** | 3498.66 | 6215.02 |
| AIMer-192f | verify | 2439.28 | 2614.82 | 2681.20 | 3030.28 | 5653.31 |
| AIMer-192s | keygen | 173.83 | 190.67 | 196.26 | 238.08 | 410.16 |
| AIMer-192s | sign | 22284.40 | 24150.64 | **24587.72** | 27754.39 | 48175.51 |
| AIMer-192s | verify | 20670.12 | 22534.94 | 22971.50 | 25888.93 | 49719.38 |
| AIMer-256f | keygen | 527.75 | 567.71 | 583.86 | 626.61 | 1398.82 |
| AIMer-256f | sign | 6789.04 | 7241.95 | **7367.23** | 8073.17 | 16123.25 |
| AIMer-256f | verify | 5626.45 | 5973.21 | 6082.14 | 6804.26 | 12432.19 |
| AIMer-256s | keygen | 533.49 | 581.94 | 597.17 | 666.00 | 1171.20 |
| AIMer-256s | sign | 51503.57 | 54567.19 | **56233.48** | 59254.97 | 251587.78 |
| AIMer-256s | verify | 45991.85 | 48479.72 | 49955.69 | 52718.47 | 228238.61 |
| HAETAE-2 | keygen | 32.28 | 168.88 | 237.07 | 670.26 | 1534.07 |
| HAETAE-2 | sign | 136.58 | 593.40 | **775.41** | 2068.58 | 4641.49 |
| HAETAE-2 | verify | 34.30 | 36.74 | 38.28 | 44.71 | 110.73 |
| HAETAE-3 | keygen | 56.51 | 252.59 | 356.44 | 994.52 | 2669.03 |
| HAETAE-3 | sign | 213.49 | 730.79 | **968.54** | 2651.16 | 6483.61 |
| HAETAE-3 | verify | 58.80 | 62.39 | 64.64 | 72.25 | 136.85 |
| HAETAE-5 | keygen | 69.14 | 211.49 | 282.08 | 717.83 | 2310.33 |
| HAETAE-5 | sign | 262.12 | 1093.30 | **1396.41** | 3851.05 | 9413.09 |
| HAETAE-5 | verify | 71.00 | 75.66 | 79.56 | 97.80 | 195.50 |
| NTRUplus-768 | keygen | 30.90 | 32.02 | **37.31** | 56.68 | 185.92 |
| NTRUplus-768 | encapsulate | 14.98 | 15.77 | 16.85 | 25.33 | 71.68 |
| NTRUplus-768 | decapsulate | 15.95 | 16.68 | 17.86 | 27.68 | 132.72 |
| NTRUplus-864 | keygen | 35.94 | 36.95 | **38.68** | 43.81 | 215.10 |
| NTRUplus-864 | encapsulate | 18.24 | 19.45 | 21.07 | 32.75 | 113.95 |
| NTRUplus-864 | decapsulate | 19.99 | 21.17 | 23.08 | 36.51 | 127.77 |
| NTRUplus-1152 | keygen | 45.19 | 54.17 | **58.74** | 90.40 | 170.08 |
| NTRUplus-1152 | encapsulate | 21.89 | 22.76 | 24.27 | 37.06 | 113.49 |
| NTRUplus-1152 | decapsulate | 23.84 | 24.73 | 26.38 | 40.95 | 102.22 |
| SMAUG-T-1 | keygen | 19.15 | 19.98 | 21.58 | 32.07 | 84.01 |
| SMAUG-T-1 | encapsulate | 17.22 | 18.28 | 19.80 | 28.45 | 158.31 |
| SMAUG-T-1 | decapsulate | 22.76 | 23.85 | **25.64** | 36.41 | 114.61 |
| SMAUG-T-3 | keygen | 35.09 | 37.22 | 40.55 | 60.42 | 171.93 |
| SMAUG-T-3 | encapsulate | 34.98 | 36.82 | 39.29 | 55.42 | 286.78 |
| SMAUG-T-3 | decapsulate | 43.40 | 45.46 | **48.68** | 68.48 | 187.86 |
| SMAUG-T-5 | keygen | 58.97 | 61.55 | 65.65 | 96.14 | 160.28 |
| SMAUG-T-5 | encapsulate | 59.39 | 62.37 | 70.67 | 101.30 | 240.81 |
| SMAUG-T-5 | decapsulate | 68.09 | 71.32 | **80.07** | 112.89 | 237.35 |
| SMAUG-T-T | keygen | 19.11 | 19.55 | 20.07 | 20.59 | 99.60 |
| SMAUG-T-T | encapsulate | 16.85 | 17.74 | 18.35 | 22.31 | 73.23 |
| SMAUG-T-T | decapsulate | 23.00 | 24.41 | **25.26** | 29.37 | 90.72 |

## Version 1.0.6 result

**PASS for TC-001 through TC-040** on 2026-12-16 (Asia/Seoul).
The tested source combines key persistence and KpqC X.509 in one build.
Both OpenSSL versions restored all 16 key types, verified all 16 leaf
certificates and used each certified key in a new process. Trust was
limited to explicitly selected test roots. The tests used local OpenSSL
processes and did not exercise Autobricks PKI, TLS or a deployed service.

[Key and certificate evidence](#key-and-certificate-evidence) ·
[Performance](#version-106-performance) · [Previous report](#version-104-result)

### Source and runtime

| Item | Observed value |
| --- | --- |
| Platform | Ubuntu 22.04.5 LTS x86-64, WSL2, Linux 6.18.58.1-microsoft-standard-WSL2 |
| CPU | Intel Core i9-13900F, 16 cores and 32 logical CPUs |
| Toolchain | Rust 1.89.0, GCC 11.4.0, C11, Cargo release with LTO |
| OpenSSL headers and loaded libraries | 3.5.10 with lib and 3.6.5 with lib64 |
| Provider SHA-256, both builds | `718ad1f1a87b6b6761d7c9c103c820a4f6c15e722fa942418a2acb7d56da3aa9` |
| bm-kpqc SHA-256, 3.5.10 | `9d57654a374462d0dded19aaaac7dc12cd908a1ac04eec6db814c5964f84c8fe` |
| bm-kpqc SHA-256, 3.6.5 | `63eedf6333079a09ec9eb169a62e93c942a1ecf67c1f23dc209471988cd6a94d` |

These digests identify the development binaries built from the 1.0.6
working tree on the 1.0.4 baseline. No 1.0.6 package or installation was
tested. The module exported only `OSSL_provider_init`. A clean build per
runtime and four incremental builds per runtime reproduced the tested
module byte for byte. Changing the timestamps of `aimer.c`,
`entropy_bridge.h`, `profiles.h` and `codec.h` separately triggered four
Cargo rebuilds in each temporary copy.

### Key and certificate evidence

Each native run covered 16 profiles in two formats. The test generated
keys by OID, checked SPKI identity and byte-for-byte re-encoding, restored
encrypted PKCS#8, compared the public component and ran a full pair check.
The following sizes are file lengths in bytes, including the PEM armor
where applicable. Issuers refer to the signing profiles of the intermediate
CAs. Each CA used a separate key from its root.

| Subject | SPKI DER | SPKI PEM | Encrypted DER | Encrypted PEM | Issuer | Certified operation |
| --- | ---: | ---: | ---: | ---: | --- | --- |
| AIMer-128f | 61 | 138 | 265 | 436 | AIMer-128f | Sign and verify |
| AIMer-128s | 61 | 138 | 265 | 436 | AIMer-128s | Sign and verify |
| AIMer-192f | 77 | 158 | 297 | 477 | AIMer-192f | Sign and verify |
| AIMer-192s | 77 | 158 | 297 | 477 | AIMer-192s | Sign and verify |
| AIMer-256f | 93 | 178 | 345 | 542 | AIMer-256f | Sign and verify |
| AIMer-256s | 92 | 178 | 345 | 542 | AIMer-256s | Sign and verify |
| HAETAE-2 | 1025 | 1442 | 2586 | 3576 | HAETAE-2 | Sign and verify |
| HAETAE-3 | 1505 | 2092 | 3770 | 5181 | HAETAE-3 | Sign and verify |
| HAETAE-5 | 2113 | 2917 | 5018 | 6871 | HAETAE-5 | Sign and verify |
| NTRUplus-768 | 1185 | 1657 | 3674 | 5051 | AIMer-128f | KEM agreement |
| NTRUplus-864 | 1328 | 1852 | 4106 | 5636 | AIMer-128s | KEM agreement |
| NTRUplus-1152 | 1761 | 2437 | 5402 | 7391 | AIMer-192f | KEM agreement |
| SMAUG-T-1 | 705 | 1007 | 1690 | 2366 | AIMer-192s | KEM agreement |
| SMAUG-T-3 | 1121 | 1572 | 2586 | 3576 | AIMer-256f | KEM agreement |
| SMAUG-T-5 | 1473 | 2047 | 3354 | 4616 | AIMer-256s | KEM agreement |
| SMAUG-T-T | 705 | 1007 | 1690 | 2366 | HAETAE-2 | KEM agreement |

TC-036 rejected incorrect passwords, raw keypair export and private output
without a cipher in both formats. Additional DER tests rejected truncated
SPKI, unknown OIDs and damaged ciphertext. This is corruption testing.
The internal checksum is unkeyed and a decoder can receive plaintext
PrivateKeyInfo. Accept only trusted backups. The OIDs and key payload
layout are project-specific. See [key formats](README.md#key-formats-and-object-identifiers).

| Writer → reader | Roots | Intermediates | Verified leaves | Invalid paths rejected | KEM signers denied |
| --- | ---: | ---: | ---: | ---: | ---: |
| 3.5.10 → 3.5.10 | 9 | 9 | 16 | 64 | 7 |
| 3.5.10 → 3.6.5 | 9 | 9 | 16 | 64 | 7 |
| 3.6.5 → 3.5.10 | 9 | 9 | 16 | 64 | 7 |
| 3.6.5 → 3.6.5 | 9 | 9 | 16 | 64 | 7 |

The writer generated and saved encrypted PEM keys, issued the roots,
intermediates and leaves, and attempted KEM self-signing. The reader
verified the root self-signature and the full path in strict mode. It
repeated leaf verification after a DER round trip and compared the
extracted SPKI with the original. It restored each leaf private key for
nine signatures with altered-message controls and seven decapsulations
with exact 32-byte agreement. Each path was tested independently with a
missing intermediate, an unrelated root, an expired leaf and a changed
signature. Each negative verification required an OpenSSL verification
failure with exit status 2. The suite rotated issuers across the 16
subjects. It did not enumerate all 144 possible issuer/subject pairings.

### Regression and diagnostic evidence

The following counts apply to **each runtime** unless a row specifies
the combined matrix. The complete procedures are in [TESTCASE.md](TESTCASE.md).

| Cases | Observed result | Evidence in runner output |
| --- | --- | --- |
| TC-001, TC-014, TC-015 | Four archives and license sets reconstructed. All 1,600 reference vectors matched. | TC-014, KAT |
| TC-002 | Signature, KEM and entropy-failure tests passed individually. | UNIT, 3/3 |
| TC-003, TC-010, TC-012, TC-013 | Both modules loaded, all 16 profiles found, version and help verified, invalid arguments rejected, all five panic gates passed. | Provider listing, PG-001–005, verbose Cargo logs |
| TC-004–009, TC-016–018, TC-028 | All profile operations and raw public-key round trips passed. 32 valid pairs accepted, 16 mixed pairs rejected. | Functional rows, TC-018/028 |
| TC-019, TC-020, TC-025, TC-032, TC-033 | Four ordered runtime pairs. Each covered nine signature profiles and seven KEMs. The routine set passed 56 signed messages. The exhaustive run passed 252 including that subset. | TC-032/033, PROCESS |
| TC-021 | Recovery succeeded after 45 entropy and 110 allocation faults in the existing fault harness. | TC-021 per-profile fault counts |
| TC-022, TC-030 | Five worker counts through 32 processes. Ten shared-key and mixed-profile pthread workloads passed. | CONCURRENCY, TC-030 |
| TC-023, TC-031 | ASan with leak detection and UBSan completed the native suite including persistence. TSan completed ten thread workloads after startup retries. | Sanitizer logs and TC-030 completion counts |
| TC-026, TC-027 | RSA-3072 OAEP recovered the intended bytes, rejected a wrong key and passed the self-signed certificate checks. | IDENTITY |
| TC-029 | 1,600 direct adapter vectors passed with three operations per vector. | TC-029, 100 cases per profile |
| TC-034–036 | 32 successful format/profile rows and required negative checks. | PERSIST |
| TC-037–040 | All four writer/reader combinations passed as detailed above. | X509 runtime, per-profile rows and totals |
| TC-011, TC-024 | 16,000 release samples and 48 checked summaries per runtime. | TC-024 and the tables below |

ThreadSanitizer initially stopped before running a workload with
`unexpected memory mapping` on WSL2. There were five startup failures
for 3.5.10 and two for 3.6.5 including the original attempts. The unchanged
instrumented executables subsequently completed all ten workloads on
each runtime without a race report. The race check covers the thread
harness. The external OpenSSL CLI and system libraries were outside the
instrumented build. The validator and ASan/UBSan build logs contained no
compiler warnings.

### Reproduce the 1.0.6 checks

Use the [development validation instructions](README.md#development-validation)
with both prefixes and the original archives. Run once with the routine
matrix and repeat with `--exhaustive`. The peer option also selects both
cross-runtime certificate directions. For a focused rerun after the builds,
substitute the matching module directories and library paths.

```sh
LD_LIBRARY_PATH="$LIB35" python3 scripts/x509.py \
    "$PREFIX35/bin/openssl" bin/3.5.10/release/providers \
    --reader "$PREFIX36/bin/openssl" bin/3.6.5/release/providers "$LIB36"

LD_LIBRARY_PATH="$LIB35" bin/3.5.10/release/bm-kpqc \
    --provider-path bin/3.5.10/release/providers --samples 1000 > run35.log
LD_LIBRARY_PATH="$LIB36" bin/3.6.5/release/bm-kpqc \
    --provider-path bin/3.6.5/release/providers --samples 1000 > run36.log
python3 scripts/check-benchmark.py run35.log run36.log
```

## Version 1.0.6 performance

### Certificate workflow timings

The test runner measured elapsed milliseconds for each successful OpenSSL
CLI invocation, including process startup, provider loading, file access
and any required password processing. The count is per ordered pair and
combines different profiles. Negative tests were excluded. The columns
identify the writer and reader by OpenSSL series.

| Operation | Count | 3.5 → 3.5 | 3.6 → 3.6 | 3.5 → 3.6 | 3.6 → 3.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Generate and encrypt key | 34 | 54.140 | 53.980 | 54.720 | 54.693 |
| Restore and export SPKI | 34 | 69.730 | 69.323 | 70.391 | 70.422 |
| Self-sign root | 9 | 84.718 | 84.192 | 85.692 | 85.228 |
| Verify root or intermediate | 18 | 15.928 | 16.016 | 16.126 | 16.263 |
| Issue intermediate or leaf | 25 | 86.566 | 86.514 | 88.147 | 87.467 |
| Verify three-certificate path | 32 | 32.209 | 32.307 | 32.750 | 32.805 |
| Convert certificate PEM or DER | 48 | 2.287 | 2.328 | 2.316 | 2.314 |
| Extract leaf SPKI | 16 | 2.713 | 2.808 | 2.799 | 2.768 |
| Restore and sign message | 9 | 83.723 | 84.480 | 83.789 | 83.833 |
| Verify message | 9 | 11.296 | 11.369 | 11.487 | 11.470 |
| Encapsulate | 7 | 2.192 | 2.271 | 2.217 | 2.235 |
| Restore and decapsulate | 7 | 53.778 | 53.402 | 54.123 | 54.419 |

Issuing an intermediate or leaf had the highest same-runtime mean at
about 86.5 ms. Verifying a three-certificate path took about 32.3 ms.
Private-key operations include decryption and a full pairwise check.
These measurements cannot separate the individual costs of those steps.

### EVP measurements

The release benchmark recorded 32,000 rows and 96,000 individual
operation timings. Each profile used 1,000 samples. The two runs shared
the WSL host on logical CPUs 2 and 6 respectively while other validation
work was running. The timings include scheduling noise. They do not isolate
the effect of OpenSSL version. The benchmark used the [same operation
boundaries](#timing-method) as the preceding build. It excludes file I/O,
password derivation and certificate processing.

**AIMer-256s signing** had the highest mean on both runtimes at 52.68 ms
and 52.78 ms. HAETAE-5 signing showed a wider spread relative to its
mean, with p95 above 3.4 ms on both runtimes. The highest KEM means
were below 70 µs. The following table picks the largest single operation
mean within each family.

| Profile | Operation | 3.5.10 mean (µs) | 3.6.5 mean (µs) |
| --- | --- | ---: | ---: |
| AIMer-256s | sign | 52681.58 | 52779.09 |
| HAETAE-5 | sign | 1321.22 | 1267.09 |
| NTRUplus-1152 | keygen | 52.13 | 52.18 |
| SMAUG-T-5 | decapsulate | 67.66 | 69.68 |

All values below are in microseconds. Bold indicates the highest mean in
each profile. The independent checker recalculated all five statistics
from the individual sample rows within the 0.01 µs rounding allowance.

### 1.0.6 with OpenSSL 3.5.10 1 Dec 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 66.47 | 75.53 | 87.75 | 131.42 | 374.86 |
| AIMer-128f | sign | 1024.47 | 1105.47 | **1124.97** | 1229.21 | 1988.35 |
| AIMer-128f | verify | 865.85 | 936.56 | 954.93 | 1062.73 | 1944.12 |
| AIMer-128s | keygen | 69.52 | 75.43 | 77.13 | 85.70 | 197.02 |
| AIMer-128s | sign | 8030.69 | 8589.32 | **8680.38** | 9454.25 | 13829.89 |
| AIMer-128s | verify | 7397.00 | 7874.36 | 7968.99 | 8683.91 | 11767.26 |
| AIMer-192f | keygen | 192.60 | 207.78 | 209.88 | 225.29 | 347.13 |
| AIMer-192f | sign | 3100.31 | 3349.32 | **3395.19** | 3824.76 | 5218.58 |
| AIMer-192f | verify | 2692.78 | 2910.13 | 2949.32 | 3295.78 | 5239.41 |
| AIMer-192s | keygen | 195.02 | 211.83 | 223.08 | 326.39 | 482.46 |
| AIMer-192s | sign | 23286.69 | 24746.63 | **25169.07** | 27384.69 | 42020.82 |
| AIMer-192s | verify | 21921.63 | 23271.05 | 23694.38 | 25804.68 | 45211.60 |
| AIMer-256f | keygen | 507.17 | 558.55 | 567.92 | 620.77 | 1133.66 |
| AIMer-256f | sign | 6515.60 | 7060.11 | **7684.51** | 13177.89 | 26568.38 |
| AIMer-256f | verify | 5177.10 | 5808.07 | 6337.39 | 10921.32 | 29176.40 |
| AIMer-256s | keygen | 495.22 | 557.49 | 563.29 | 623.13 | 822.18 |
| AIMer-256s | sign | 49884.55 | 52381.83 | **52681.58** | 55058.30 | 77800.78 |
| AIMer-256s | verify | 44050.83 | 46514.04 | 46738.51 | 48972.34 | 56489.70 |
| HAETAE-2 | keygen | 30.81 | 153.23 | 228.83 | 653.62 | 1746.69 |
| HAETAE-2 | sign | 129.43 | 483.30 | **691.53** | 1864.78 | 4084.43 |
| HAETAE-2 | verify | 32.54 | 35.46 | 37.06 | 42.89 | 149.96 |
| HAETAE-3 | keygen | 53.47 | 263.77 | 366.29 | 1074.96 | 2891.33 |
| HAETAE-3 | sign | 197.77 | 566.66 | **873.95** | 2351.07 | 5284.29 |
| HAETAE-3 | verify | 54.53 | 60.03 | 61.99 | 69.56 | 197.24 |
| HAETAE-5 | keygen | 64.23 | 203.95 | 267.66 | 694.66 | 1505.83 |
| HAETAE-5 | sign | 239.10 | 1030.63 | **1321.22** | 3502.94 | 10191.00 |
| HAETAE-5 | verify | 65.48 | 71.96 | 74.83 | 87.66 | 343.81 |
| NTRUplus-768 | keygen | 27.88 | 28.82 | **29.70** | 31.83 | 109.94 |
| NTRUplus-768 | encapsulate | 13.77 | 14.70 | 15.19 | 15.90 | 108.42 |
| NTRUplus-768 | decapsulate | 14.48 | 15.29 | 15.51 | 16.44 | 29.85 |
| NTRUplus-864 | keygen | 33.62 | 35.27 | **36.29** | 40.38 | 129.72 |
| NTRUplus-864 | encapsulate | 16.99 | 18.63 | 19.51 | 21.81 | 191.57 |
| NTRUplus-864 | decapsulate | 18.61 | 19.95 | 20.98 | 23.98 | 236.81 |
| NTRUplus-1152 | keygen | 40.97 | 47.97 | **52.13** | 76.88 | 131.67 |
| NTRUplus-1152 | encapsulate | 20.73 | 21.81 | 23.57 | 35.14 | 114.35 |
| NTRUplus-1152 | decapsulate | 22.32 | 23.41 | 25.15 | 36.52 | 82.89 |
| SMAUG-T-1 | keygen | 17.58 | 18.13 | 18.57 | 19.83 | 68.20 |
| SMAUG-T-1 | encapsulate | 16.32 | 17.20 | 17.75 | 20.19 | 118.75 |
| SMAUG-T-1 | decapsulate | 21.79 | 22.86 | **23.59** | 26.65 | 118.57 |
| SMAUG-T-3 | keygen | 34.04 | 36.06 | 37.18 | 42.89 | 112.08 |
| SMAUG-T-3 | encapsulate | 32.08 | 33.89 | 34.98 | 40.08 | 122.82 |
| SMAUG-T-3 | decapsulate | 41.13 | 43.34 | **44.27** | 49.34 | 147.88 |
| SMAUG-T-5 | keygen | 53.77 | 57.06 | 58.52 | 66.68 | 160.90 |
| SMAUG-T-5 | encapsulate | 51.07 | 53.13 | 55.24 | 64.58 | 176.50 |
| SMAUG-T-5 | decapsulate | 62.67 | 65.67 | **67.66** | 78.81 | 136.95 |
| SMAUG-T-T | keygen | 16.88 | 17.66 | 18.15 | 19.47 | 68.27 |
| SMAUG-T-T | encapsulate | 16.20 | 17.21 | 17.78 | 20.31 | 45.92 |
| SMAUG-T-T | decapsulate | 20.83 | 21.81 | **22.54** | 25.24 | 101.14 |

### 1.0.6 with OpenSSL 3.6.5 29 Sep 2026

| Profile | Operation | Min | Median | Mean | p95 | Max |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| AIMer-128f | keygen | 65.57 | 73.97 | 80.97 | 125.71 | 235.38 |
| AIMer-128f | sign | 1024.59 | 1102.85 | **1127.33** | 1224.62 | 2240.65 |
| AIMer-128f | verify | 873.90 | 937.28 | 958.05 | 1035.50 | 2053.74 |
| AIMer-128s | keygen | 70.25 | 75.86 | 78.62 | 91.15 | 216.72 |
| AIMer-128s | sign | 7940.42 | 8598.20 | **8683.08** | 9388.21 | 12681.07 |
| AIMer-128s | verify | 7380.77 | 7859.94 | 7953.42 | 8650.92 | 14924.47 |
| AIMer-192f | keygen | 193.10 | 207.87 | 210.46 | 225.88 | 424.96 |
| AIMer-192f | sign | 3100.42 | 3340.38 | **3391.15** | 3841.44 | 6169.08 |
| AIMer-192f | verify | 2676.77 | 2900.76 | 2940.96 | 3195.92 | 4758.45 |
| AIMer-192s | keygen | 198.31 | 212.14 | 217.79 | 251.30 | 374.53 |
| AIMer-192s | sign | 23450.58 | 24706.57 | **25103.27** | 27263.58 | 40894.15 |
| AIMer-192s | verify | 21559.51 | 22933.44 | 23339.81 | 25253.94 | 43928.01 |
| AIMer-256f | keygen | 509.50 | 563.34 | 577.02 | 624.69 | 1240.34 |
| AIMer-256f | sign | 6535.39 | 7055.15 | **7619.78** | 12828.33 | 25551.26 |
| AIMer-256f | verify | 5339.85 | 5812.97 | 6278.06 | 10738.49 | 23347.37 |
| AIMer-256s | keygen | 502.30 | 553.13 | 561.26 | 616.58 | 1001.51 |
| AIMer-256s | sign | 49798.09 | 52571.10 | **52779.09** | 55184.76 | 73292.52 |
| AIMer-256s | verify | 43734.48 | 46657.78 | 46895.86 | 49311.26 | 59129.50 |
| HAETAE-2 | keygen | 30.26 | 163.41 | 223.28 | 604.29 | 2148.13 |
| HAETAE-2 | sign | 130.16 | 482.07 | **689.03** | 1808.51 | 5570.08 |
| HAETAE-2 | verify | 32.43 | 35.79 | 37.28 | 44.33 | 103.39 |
| HAETAE-3 | keygen | 52.54 | 272.74 | 384.11 | 1121.25 | 2745.83 |
| HAETAE-3 | sign | 200.40 | 702.96 | **935.01** | 2495.35 | 6264.64 |
| HAETAE-3 | verify | 55.06 | 60.61 | 62.20 | 70.58 | 166.07 |
| HAETAE-5 | keygen | 65.38 | 214.69 | 272.04 | 648.05 | 1602.80 |
| HAETAE-5 | sign | 239.39 | 885.02 | **1267.09** | 3414.78 | 10481.51 |
| HAETAE-5 | verify | 65.31 | 71.60 | 73.90 | 84.91 | 188.55 |
| NTRUplus-768 | keygen | 27.98 | 29.15 | **30.49** | 34.40 | 150.08 |
| NTRUplus-768 | encapsulate | 14.14 | 15.26 | 15.74 | 16.67 | 50.64 |
| NTRUplus-768 | decapsulate | 15.16 | 16.00 | 16.58 | 17.45 | 82.56 |
| NTRUplus-864 | keygen | 34.40 | 36.58 | **38.32** | 46.33 | 191.53 |
| NTRUplus-864 | encapsulate | 17.63 | 18.95 | 19.52 | 20.77 | 96.07 |
| NTRUplus-864 | decapsulate | 19.19 | 20.26 | 20.96 | 22.39 | 104.56 |
| NTRUplus-1152 | keygen | 40.58 | 47.84 | **52.18** | 76.86 | 241.82 |
| NTRUplus-1152 | encapsulate | 20.62 | 21.68 | 22.41 | 24.62 | 107.59 |
| NTRUplus-1152 | decapsulate | 22.25 | 23.24 | 23.86 | 25.58 | 101.49 |
| SMAUG-T-1 | keygen | 17.14 | 17.99 | 18.77 | 21.11 | 134.52 |
| SMAUG-T-1 | encapsulate | 16.11 | 16.98 | 17.91 | 20.07 | 184.60 |
| SMAUG-T-1 | decapsulate | 20.93 | 21.72 | **22.70** | 26.10 | 173.89 |
| SMAUG-T-3 | keygen | 32.15 | 34.45 | 35.93 | 43.04 | 274.83 |
| SMAUG-T-3 | encapsulate | 34.29 | 36.60 | 37.92 | 43.10 | 208.26 |
| SMAUG-T-3 | decapsulate | 39.20 | 42.06 | **43.20** | 48.53 | 144.86 |
| SMAUG-T-5 | keygen | 54.31 | 57.36 | 60.64 | 90.60 | 138.23 |
| SMAUG-T-5 | encapsulate | 53.87 | 56.03 | 58.14 | 68.17 | 267.17 |
| SMAUG-T-5 | decapsulate | 64.38 | 66.82 | **69.68** | 80.06 | 252.73 |
| SMAUG-T-T | keygen | 17.18 | 17.84 | 18.58 | 20.07 | 128.62 |
| SMAUG-T-T | encapsulate | 17.20 | 18.19 | 18.71 | 21.47 | 100.25 |
| SMAUG-T-T | decapsulate | 23.52 | 24.49 | **25.10** | 27.54 | 93.81 |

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
