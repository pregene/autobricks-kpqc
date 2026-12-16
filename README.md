# Autobricks KpqC

Autobricks KpqC is the Autobricks OpenSSL 3 provider project for the four
algorithms selected by the Korean Post-Quantum Cryptography competition:

| Family | Operation | Published parameter sets |
| --- | --- | --- |
| AIMer | Digital signature | 128f, 128s, 192f, 192s, 256f, 256s |
| HAETAE | Digital signature | 2, 3, 5 |
| NTRU+ | Key encapsulation | 768, 864, 1152 |
| SMAUG-T | Key encapsulation | 1, 3, 5, T |

The project repository and provider identity are `autobricks-kpqc`. The
loadable provider module is named `autobricks-kpqc.so` on Linux.

## Status

The repository contains a Rust `cdylib` provider, pinned portable C reference
implementations, an OpenSSL EVP benchmark and validation cases. The provider
exposes every upstream parameter set: AIMer 128f/128s/192f/192s/256f/256s,
HAETAE 2/3/5, NTRU+ 768/864/1152 and SMAUG-T 1/3/5/T.
Version **1.0.4** passed public-key exchange and key-pair consistency tests
on Linux x86-64 with OpenSSL 3.5.10 and 3.6.5. The [test report](REPORT.md)
records 1,600 direct adapter vectors per build, four ordered runtime pairs,
56 routine signed-message exchanges and a separate exhaustive run of 252.
The two benchmarks contain 32,000 measured samples in total.

The **v1.0.4** release includes `autobricks-kpqc-1.0.4-ubuntu-22.04.tar.gz`
for Ubuntu 22.04 x86-64 development and integration testing. Verify the
archive against the SHA-256 in the release notes. The enclosed README
explains how to run the benchmark without root and install the module.
Supply a shared OpenSSL installation separately. The extracted package
passed all 16 profiles with OpenSSL 3.5.10 and 3.6.5.

The initial implementation target is Linux x86-64 with OpenSSL 3.5 or later
in the OpenSSL 3.x series. Support for another operating system,
architecture, OpenSSL release or parameter set is not implied until that
combination has a recorded functional test result.

## Project boundary

The provider exposes KpqC key management, signature and key encapsulation
operations through public OpenSSL EVP and provider APIs. Algorithm-specific
code remains behind separate adapters so that upstream formats, constants and
return conventions do not leak into the provider dispatch layer.

The first release is limited to ephemeral in-memory keys and raw public-key
exchange. Certificate issuance, PKI integration, TLS negotiation, ASN.1
object identifiers, persistent private-key storage and hardware-backed key
isolation are outside this component's current scope.

Private key material belongs to provider-owned key objects. Public key export
is required for interoperability tests; private-key export is prohibited.
Unknown algorithm names and mismatched key or operation profiles must be
rejected rather than mapped to a default.

## Source provenance

Algorithm source may be adopted only from a pinned upstream revision with a
matching specification and test-vector set. Each adopted revision must record
the repository URL, full commit ID, archive SHA-256, specification revision,
license, vector provenance and local patches in `vendor/manifest.json`.

The adopted upstream reference distributions are:

- [AIMer](https://github.com/samsungsds-opensource/AIMer)
- [HAETAE](https://github.com/CryptoLabInc/HAETAE)
- [NTRU+](https://github.com/ntruplus/reference)
- [SMAUG-T](https://github.com/CryptoLabInc/SMAUG-T)

An upstream URL identifies a review source; it does not by itself authorize a
revision for a release. The revision selected by the manifest is
authoritative.

### Upstream revision records

The following records identify the latest upstream `HEAD` values adopted on
2026-12-15. The complete machine-readable records, including source and vector
paths, are authoritative in `vendor/manifest.json`.

```json
[
  {
    "name": "AIMer",
    "repository": "https://github.com/samsungsds-opensource/AIMer",
    "branch": "main",
    "checked_at": "2026-12-15",
    "checked_timezone": "Asia/Seoul",
    "upstream_head": "1453a7c3a76d763b23f6459a50bf815d8eb32dc0",
    "archive_sha256": "e9a6ad1c16eaaaf7abe6ae9f953b40d9c4addf1adedaca00539077d409682139",
    "enabled_profiles": ["AIMer-128f", "AIMer-128s", "AIMer-192f", "AIMer-192s", "AIMer-256f", "AIMer-256s"],
    "status": "adopted"
  },
  {
    "name": "HAETAE",
    "repository": "https://github.com/CryptoLabInc/HAETAE",
    "branch": "main",
    "checked_at": "2026-12-15",
    "checked_timezone": "Asia/Seoul",
    "upstream_head": "743c31df48183fc8c8a39a4f50a634da1c4af03a",
    "archive_sha256": "9b69afb55ed96a20d9626b3ea729c291f9e4bfd8d880b740fcb30f6955c4ca72",
    "enabled_profiles": ["HAETAE-2", "HAETAE-3", "HAETAE-5"],
    "status": "adopted"
  },
  {
    "name": "NTRU+",
    "repository": "https://github.com/ntruplus/reference",
    "branch": "main",
    "checked_at": "2026-12-15",
    "checked_timezone": "Asia/Seoul",
    "upstream_head": "7166f57807899de407458fa46ce8929ac6491903",
    "archive_sha256": "44fa5b5b6edbb2849322f41e6b0e808874caa9f6efcaa83ba72dce0d47512615",
    "enabled_profiles": ["NTRUplus-768", "NTRUplus-864", "NTRUplus-1152"],
    "status": "adopted"
  },
  {
    "name": "SMAUG-T",
    "repository": "https://github.com/CryptoLabInc/SMAUG-T",
    "branch": "main",
    "checked_at": "2026-12-15",
    "checked_timezone": "Asia/Seoul",
    "upstream_head": "bbc463cd788eae36c6d155cef667ac9dbd9054cd",
    "archive_sha256": "d7213f1618282cbcb4090abe808a164f9689062f2b65b34fd86496b9923200d7",
    "enabled_profiles": ["SMAUG-T-1", "SMAUG-T-3", "SMAUG-T-5", "SMAUG-T-T"],
    "status": "adopted"
  }
]
```

The adoption and update process is controlled as follows:

```mermaid
flowchart TD
    A[Read upstream default-branch HEAD] --> B[Record full commit and check time]
    B --> C[Download the source archive]
    C --> D[Verify SHA-256 and license notices]
    D --> E[Review specification and vector provenance]
    E --> F[Import selected portable source under vendor]
    F --> G[Record local patches and symbol namespaces]
    G --> H[Run matching upstream KATs]
    H --> I[Run OpenSSL EVP integration tests]
    I --> J{All required tests pass?}
    J -- No --> K[Keep revision unadopted]
    J -- Yes --> L[Mark manifest revision adopted]
    L --> M[Build a release from the pinned revision]
    N[Later upstream HEAD] --> O[Create a new review record]
    O --> C
```

An upstream update never changes an adopted build implicitly. A new `HEAD`
is a new review input and must repeat license, provenance, KAT and EVP
verification before it replaces a pinned revision.

## Security requirements

- Entropy must come through a reviewed OpenSSL-compatible bridge, and entropy
  failures must propagate to the caller.
- Input and output lengths must be validated before allocation and before
  calling a fixed-size upstream function.
- Secret buffers and provider-owned private allocations must be cleared on
  every success and failure path.
- Deterministic random generators are permitted only in test executables and
  must not be compiled into the provider module.
- Secrets, seeds, private keys, shared secrets and intermediate values must
  not be written to diagnostics.
- Each concurrent operation must own an independent context. Mutable key or
  operation state must not be process-global.
- Ciphertext rejection behavior must follow the pinned scheme specification
  without exposing a validity oracle through logs or an additional API.

This software boundary does not provide hardware isolation. Functional test
success does not establish side-channel resistance, certification or
production approval.

## Build and use the provider

### Prerequisites

- Linux x86-64;
- Rust 1.85 or later;
- a C11 compiler; and
- an OpenSSL 3.5.x or 3.6.x installation containing headers and shared libraries.

The OpenSSL headers used for compilation and the OpenSSL runtime library must
belong to the same installation. Set `OPENSSL_PREFIX` to that installation
prefix; do not point it at the system OpenSSL 3.0 installation.

### Build from source

```bash
OPENSSL_PREFIX=<openssl-3.5-prefix>

OPENSSL_DIR="$OPENSSL_PREFIX" cargo build --release

mkdir -p bin/providers
cp bin/cargo/release/libautobricks_kpqc.so \
    bin/providers/autobricks-kpqc.so
```

The Rust build artifact is
`bin/cargo/release/libautobricks_kpqc.so`. OpenSSL resolves a provider by its
provider name, so the deployable module must be named
`autobricks-kpqc.so`. `bin/providers/` is the development location; it is not
an installation directory.

### Load and inspect a development build

```bash
LD_LIBRARY_PATH="$OPENSSL_PREFIX/lib" \
    "$OPENSSL_PREFIX/bin/openssl" list -providers \
    -provider-path ./bin/providers \
    -provider default \
    -provider autobricks-kpqc

LD_LIBRARY_PATH="$OPENSSL_PREFIX/lib" \
    "$OPENSSL_PREFIX/bin/openssl" list -key-managers \
    -provider-path ./bin/providers \
    -provider default \
    -provider autobricks-kpqc
```

Both commands must show the `autobricks-kpqc` provider. The key-manager list
must include all 16 enabled profiles. Loading `default` as well as
`autobricks-kpqc` keeps the standard OpenSSL algorithms available in the same
library context.

The benchmark is the supplied executable consumer. It dynamically loads the
built module and exercises key generation plus every signature and KEM
operation through EVP:

```bash
LD_LIBRARY_PATH="$OPENSSL_PREFIX/lib" \
    bin/bm-kpqc \
    --provider-path ./bin/providers \
    --samples 1000
```

Run `scripts/validate.sh --openssl-prefix "$OPENSSL_PREFIX"` first when the
benchmark executable has not yet been built.

The runner prints each test category before execution. Unit tests print their
purpose, individual profile cases and PASS result. The release build treats C
warnings as errors and is followed by `scripts/panic-gate.sh`, which verifies
the panic policy, production panic-source audit, executable banners, controlled
failure statuses and an all-profile runtime smoke test.

### Use from an EVP application

An application creates its own OpenSSL library context, sets the provider
search directory and loads both providers before fetching an algorithm:

```c
OSSL_LIB_CTX *libctx = NULL;
OSSL_PROVIDER *default_provider = NULL;
OSSL_PROVIDER *kpqc_provider = NULL;
EVP_PKEY_CTX *keygen = NULL;
EVP_PKEY *key = NULL;
int ok = 0;

libctx = OSSL_LIB_CTX_new();
if (libctx == NULL ||
    !OSSL_PROVIDER_set_default_search_path(libctx, provider_directory))
    goto cleanup;
default_provider = OSSL_PROVIDER_load(libctx, "default");
kpqc_provider = OSSL_PROVIDER_load(libctx, "autobricks-kpqc");
if (default_provider == NULL || kpqc_provider == NULL)
    goto cleanup;
keygen = EVP_PKEY_CTX_new_from_name(
    libctx, "AIMer-256s", "provider=autobricks-kpqc");
if (keygen == NULL || EVP_PKEY_keygen_init(keygen) <= 0 ||
    EVP_PKEY_generate(keygen, &key) <= 0)
    goto cleanup;

/* Use key with the matching EVP signature operation here. */
ok = 1;

cleanup:
EVP_PKEY_free(key);
EVP_PKEY_CTX_free(keygen);
OSSL_PROVIDER_unload(kpqc_provider);
OSSL_PROVIDER_unload(default_provider);
OSSL_LIB_CTX_free(libctx);
```

Signature applications continue with `EVP_DigestSignInit_ex`,
`EVP_DigestSign`, `EVP_DigestVerifyInit_ex` and `EVP_DigestVerify`. KEM
applications use `EVP_PKEY_encapsulate_init`, `EVP_PKEY_encapsulate`,
`EVP_PKEY_decapsulate_init` and `EVP_PKEY_decapsulate`. Every return value must
be checked and all EVP, key and provider objects must be released. The complete
checked call sequences are implemented in
[`benchmark/bm_kpqc.c`](benchmark/bm_kpqc.c).

Current KpqC keys are ephemeral provider-owned objects. The KpqC algorithms do
not yet provide ASN.1/OID encoding, persistent private-key files, KpqC X.509
certificates or TLS negotiation. The RSA/X.509 case in
`scripts/identity-integration.sh` is explicitly an interoperability test using
OpenSSL's default provider; it does not represent a KpqC certificate.

### Key validation and exchange

Use `EVP_PKEY_public_check_quick` on imported public keys and
`EVP_PKEY_pairwise_check` on generated pairs. Quick validation checks the
presence and exact lengths of selected key material. Import and public checks
also validate the following encoding rules.

| Family | Public encoding check | Full pair check |
| --- | --- | --- |
| AIMer | Fixed length. No unused field encodings. | Sign and verify a challenge. |
| HAETAE | After the 32-byte seed, unpack 15-bit coefficients for modes 2/3 and 16-bit coefficients for mode 5. Reject values above 32256 or 64512 respectively. | Sign and verify a challenge. |
| NTRU+ | Reject packed 12-bit coefficients at or above 3457. | Encapsulate, decapsulate and compare secrets in constant time. |
| SMAUG-T | Fixed length. All packed values fit their fields. | Encapsulate, decapsulate and compare secrets in constant time. |

A full check of a single public key cannot establish ownership. Full pair
checks require fresh entropy and clear temporary buffers. Only the raw
`OSSL_PKEY_PARAM_PUB_KEY` field is transferable. Match the declared profile
to the expected profile before importing bytes. For example, AIMer-128f and
AIMer-128s have equal public key sizes.

### Installed module configuration

The installed loader link `/usr/lib/autobricks-kpqc.so` resolves to
`/usr/lib/autobricks/libautobricks_kpqc_1.0.4.so`. A component that loads it through an
OpenSSL configuration file keeps that configuration under
`/etc/autobricks/kpqc/`. For example:

```ini
openssl_conf = autobricks_init

[autobricks_init]
providers = autobricks_providers

[autobricks_providers]
default = default_provider
autobricks-kpqc = kpqc_provider

[default_provider]
activate = 1

[kpqc_provider]
module = /usr/lib/autobricks-kpqc.so
activate = 1
```

Select that file explicitly for a process and verify the loaded provider:

```bash
OPENSSL_CONF=/etc/autobricks/kpqc/openssl.cnf \
LD_LIBRARY_PATH="$OPENSSL_PREFIX/lib" \
    "$OPENSSL_PREFIX/bin/openssl" list -providers
```

Installing into `/usr/lib/autobricks/` and writing configuration under `/etc`
must be performed by the package or an authorized administrator. A source
build alone does not modify the host installation.

## Verification requirements

Every enabled parameter set must pass its matching upstream known-answer
tests and public EVP integration tests. Verification must cover:

- provider discovery, repeated load and unload, and unavailable-module
  failure;
- key generation and public-key export and import;
- signature generation, public-only verification and tamper rejection;
- encapsulation, decapsulation, shared-secret agreement and malformed input;
- denial of private-key export;
- entropy failure, allocation failure and cleanup paths;
- independent concurrent operation contexts; and
- the exact OpenSSL header and runtime versions selected for the test.

Test specifications are registered under `test/` with stable `TC-NNN`
identifiers. Executable test and validation runners belong under `scripts/`.
Intermediate development binaries belong under `bin/`; only completed
distribution packages belong under `build/`.

[TESTCASE.md](TESTCASE.md) lists the acceptance criteria. [REPORT.md](REPORT.md)
records current evidence and retains the historical 1.0.1 measurements.

Compilation or provider discovery alone is not functional proof. A supported
combination requires direct signing and verification or encapsulation and
decapsulation through EVP, as applicable.

### Development validation

From the repository root, set `OPENSSL_PREFIX` to the selected OpenSSL 3.5.x
or 3.6.x installation. The runner detects `lib64` or `lib` and accepts
`--openssl-libdir` to override the library directory.

```bash
scripts/validate.sh --openssl-prefix "$OPENSSL_PREFIX"
```

The runner builds intermediate artifacts under `bin/`, writes the provider to
`bin/providers/autobricks-kpqc.so`, writes the EVP benchmark to
`bin/bm-kpqc`, verifies provider discovery and exercises all four enabled
algorithm families across all 16 enabled profiles. Run a longer benchmark with
the matching OpenSSL runtime library:

```bash
LD_LIBRARY_PATH=<openssl-libdir> \
    bin/bm-kpqc --provider-path ./bin/providers --samples 1000
```

Validation also requires Python 3.10+, GNU patch, coreutils, CMake and a
POSIX threads implementation. Set `KPQC_ARCHIVES` to a directory containing
the four original ZIP files named in [the manifest](vendor/manifest.json).
Obtain each file from the repository root at its recorded `upstream_head`.
The verifier checks archive digests before extraction, replays the patches
in a temporary directory, and compares the files and license copies.
Without the directory, TC-014 reports BLOCKED even if the local KATs pass.
[The vector inventory](vendor/vectors.txt) lists every expected response
file, hash and case count.

For the full runtime matrix set `PREFIX35` and `PREFIX36` to the installation
prefixes and `LIB35` and `LIB36` to their actual library directories. Run
from the project root. Use `--exhaustive` on the validator to expand the
signed-message matrix from 56 to 252 rows.

```sh
export KPQC_ARCHIVES
scripts/validate.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35" \
    --peer-prefix "$PREFIX36" --peer-libdir "$LIB36"
scripts/sanitize.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35"
scripts/sanitize.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35" --tsan
scripts/sanitize.sh --openssl-prefix "$PREFIX36" --openssl-libdir "$LIB36"
scripts/sanitize.sh --openssl-prefix "$PREFIX36" --openssl-libdir "$LIB36" --tsan
```

Builds use `bin/<OpenSSL-version>/release/` with separate modules, child
executables and Cargo targets. Each child checks its headers, loaded
libcrypto and provider version. The validator leaves the primary build in
`bin/providers/` and `bin/bm-kpqc`. The deterministic KAT generator and fault
injection controls are confined to test programs.

### Version 1.0.4 results

| Test | OpenSSL 3.5.10 | OpenSSL 3.6.5 |
| --- | --- | --- |
| Reference regeneration and adapter replay | 1,600 + 1,600 cases | 1,600 + 1,600 cases |
| Valid and mismatched key pairs, invalid imports and fault recovery | 16/16 | 16/16 |
| Shared and mixed thread workloads at 2, 4, 8, 16 and 32 threads | 10/10 | 10/10 |
| Default-provider RSA-OAEP and X.509 self-signature and key match | PASS | PASS |
| Uninstrumented EVP benchmark | 16,000 samples | 16,000 samples |

For each of the four sender/receiver runtime pairs, nine signature profiles
passed verification and rejected an altered message, an altered signature
and an unrelated key. All seven KEMs passed the direct ciphertext checks.
NTRU+ returned failure for the modified ciphertext. SMAUG-T returned a
different secret. Both rejected truncation. All 14 routine signed messages
per pair passed transcript verification, exact decryption and independent
tag rejection. The exhaustive run covers 63 combinations per pair and
includes the routine subset.

## Version 1.0.3 integration results

On 2026-12-16, both Linux x86-64 validation runs ended with `result=PASS`.
Each run used the same OpenSSL version for both processes.

| Case | Observed result | OpenSSL 3.5.10 | OpenSSL 3.6.5 |
| --- | --- | --- | --- |
| TC-027 · X.509 | The self-signed certificate verified against the test trust anchor. Its public key matched the generated RSA public key. | PASS | PASS |
| TC-026 · RSA-3072 OAEP/SHA-256 | The matching private key recovered the exact message. An unrelated private key failed to decrypt it. | PASS | PASS |
| TC-025 · Signed AES-256-GCM messages | All seven KEM profiles passed signature verification, plaintext comparison and rejection of a modified tag. | PASS 7/7 | PASS 7/7 |

Both runs also passed 16 known-answer profiles with zero mismatches, three
Rust unit tests, the panic gate, nine separate signature profiles and
concurrency tests with up to 32 workers. The [test report](REPORT.md#version-103-secure-communication-evidence)
tracks these integration results separately from release readiness.

## Certificate creation and RSA key exchange coverage

[The identity test](scripts/identity-integration.sh) uses OpenSSL's default
provider. Run it independently with the same installation prefix as above.

```bash
scripts/identity-integration.sh --openssl-prefix "$OPENSSL_PREFIX"
```

1. Generate an RSA-3072 private key, derive its public key and check the
   public key. The script removes the temporary key files on exit.
2. Create a one-day self-signed X.509 CA certificate using SHA-256. Supply
   that certificate as the trust anchor to `openssl verify -check_ss_sig`, then
   compare its extracted public key with the derived public key.
3. Encrypt a fixed test message with the public key using RSA-OAEP with
   SHA-256. Decrypt it with the matching private key, compare the bytes and
   repeat with an unrelated private key to check rejection.

TC-026 exercises the RSA encryption and decryption operations directly.
It does not transport a session key or negotiate TLS. TC-027 covers a single
explicitly trusted RSA certificate. It does not exercise a CA-issued leaf
chain or KpqC certificate encoding.

## Encrypted message exchange between processes

The [process test](src/test/process_kpqc.c) runs as part of
[`scripts/validate.sh`](scripts/validate.sh). Each process loads its own
provider and retains its private key. The two processes communicate over
a local socket pair. Each key is preceded by its profile name.

```mermaid
sequenceDiagram
    participant S as Sender
    participant R as Recipient
    R->>R: Generate an NTRU+ or SMAUG-T key pair
    R->>S: KEM public key
    S->>S: Encapsulate a shared secret and derive the AES key
    S->>S: Encrypt the message with AES-256-GCM
    S->>S: Generate an AIMer or HAETAE key pair and sign the transcript digest
    S->>R: KEM ciphertext, encrypted message, IV, tag, signing public key and signature
    R->>R: Verify the signature and decapsulate the secret
    R->>R: Derive the AES key, authenticate and decrypt
    R->>R: Compare plaintext and retry with a modified tag
```

The sender signs the SHA-256 digest of the KEM ciphertext, encrypted
message, 12-byte IV and 16-byte tag, in that order. The recipient checks
the signature using the public key supplied with the message. This verifies
the signature under that key. The test has no independent binding between
the key and a trusted sender identity.

| Recipient KEM profiles | Routine sender signature profiles |
| --- | --- |
| NTRUplus-768, SMAUG-T-1, SMAUG-T-T | AIMer-128f and HAETAE-2 |
| NTRUplus-864, SMAUG-T-3 | AIMer-192f and HAETAE-3 |
| NTRUplus-1152, SMAUG-T-5 | AIMer-256f and HAETAE-5 |

## Runtime and packaging conventions

Autobricks KpqC follows the Autobricks filesystem and package conventions.
Configuration, when introduced, is loaded from `/etc/autobricks/kpqc/`.
Provider libraries are installed under `/usr/lib/autobricks/`. Deployment
values must not be hardcoded in source or scripts.

Project versions use `major.minor.build`, with a positive monotonically
increasing build number. Operator-visible failures use numeric codes allocated
to this project by the Autobricks Family error registry and documented in the
repository-root `ERROR.md` before use.

## Licenses

Verified third-party license texts and source-identification hashes are kept
in [license/README.md](license/README.md). Distribution packaging must carry
the notices required by the exact source and OpenSSL revisions included in
that build.
