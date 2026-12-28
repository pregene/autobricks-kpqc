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

## OpenSSL provider architecture

```text
OpenSSL
├── Default Provider
│   ├── RSA / ECDSA / AES
│   ├── ML-DSA          (3.5+)
│   ├── ML-KEM          (3.5+)
│   └── X25519MLKEM768  (3.5+)
│
├── autobricks-pqc.so
│   ├── ML-DSA          (3.0–3.4)
│   ├── ML-KEM          (3.0–3.4)
│   └── X25519MLKEM768  (3.2–3.4)
│
└── autobricks-kpqc.so
    ├── AIMer
    ├── HAETAE
    ├── NTRU+
    └── SMAUG-T
```

| OpenSSL | Default Provider | Autobricks PQC | Autobricks KPQC |
| --- | --- | --- | --- |
| 3.0–3.1 | Required | Standard PQC algorithms | KPQC algorithms |
| 3.2–3.4 | Required | Standard PQC algorithms and hybrid key exchange | KPQC algorithms |
| 3.5–3.6 | Required | Not required | KPQC algorithms |

Keep the default provider active. On OpenSSL 3.0–3.4, load
`autobricks-pqc.so` for standard PQC algorithms. On OpenSSL 3.5 and later,
the default provider supplies them and `autobricks-pqc.so` registers no
algorithms. Load `autobricks-kpqc.so` independently for Korean PQC algorithms.

## Status

The repository contains a Rust `cdylib` provider, pinned portable C reference
implementations, an OpenSSL EVP benchmark and validation cases. The provider
exposes every upstream parameter set: AIMer 128f/128s/192f/192s/256f/256s,
HAETAE 2/3/5, NTRU+ 768/864/1152 and SMAUG-T 1/3/5/T.

## OpenSSL compatibility in development version 1.0.14

The [binary matrix](test/TC-058-binary-matrix.md) tests five unsigned 1.0.14
candidate packages built with OpenSSL 3.5.10 headers. Each package uses one
fixed provider and benchmark across seven runtimes. See [REPORT.md](REPORT.md)
for exact versions, artifact hashes and coverage.

### Linux source compatibility

The following table summarizes the 1.0.11 source tests. Each source build
used the headers and shared libraries of the selected runtime.
The production module provides nine signature profiles and seven EVP KEM
profiles. It does not load another PQC provider. Streaming signature calls
buffer the full message until finalization, so callers should bound input size.

| OpenSSL | Keys, signatures, KEM and X.509 | TLS 1.3 mTLS test |
| --- | --- | --- |
| 3.0–3.1 | All 16 profiles | Excluded |
| 3.2–3.4 | All 16 profiles | Autobricks PQC supplies ML-DSA and X25519MLKEM768 |
| 3.5–3.6 | All 16 profiles | OpenSSL default supplies ML-DSA and X25519MLKEM768 |

Only the separate test module built with `test-mtls` on 3.2 or later
advertises private AIMer and HAETAE TLS identifiers with explicit opt-in.
NTRU+ and SMAUG-T are available through EVP only. The compatibility tests
do not require oqsprovider. See [TC-057](test/TC-057-openssl-compatibility.md)
for setup, scope and evidence.

## Released builds

Version 1.0.11 extended Linux source compatibility. Its published packages
were tested on OpenSSL 3.5.10 at release time. The tag retained 1.0.10
packaging metadata. The 1.0.14 candidate results apply only to the hashes in
the [current package manifest](package/manifest.json).

The **1.0.10 release** retains the production and experimental TLS split
introduced in 1.0.8. Production supports encrypted key storage and X.509.
The nine private-use TLS schemes require the isolated test build.

Version 1.0.10 adds three memory checks on OpenSSL 3.5.10 and 3.6.5.

| Test | Verified behavior |
| --- | --- |
| TC-054 · Private key erasure | Selected C and Rust private key buffers contained only zeros immediately before deallocation. The C test covers four paths across all 16 profiles. |
| TC-055 · Process memory | RSS and PSS were sampled alongside glibc heap usage over 100 rounds. Heap usage stayed constant and RSS stabilized after the first interval. |
| TC-056 · Rust AddressSanitizer | LLVM IR confirmed instrumentation in Rust key and entropy handling. Four library tests per runtime passed with leak detection enabled. |

The checks cover selected allocations and bounded workloads. The archive
contains the production provider without sanitizer instrumentation and is
provided unsigned for integration testing.

**HAETAE migration:** When upgrading from 1.0.8, reissue certificates signed
with HAETAE before switching providers. Version 1.0.9 retains the key identifiers but changes the signature
identifiers. See [key formats](#key-formats-and-object-identifiers) for the
verified compatibility boundary.

[Session tests](#version-108-mutual-tls-sessions) exercise ML-DSA-44,
ML-DSA-65 and ML-DSA-87 with the OpenSSL default provider and require
`X25519MLKEM768` in every TLS 1.3 session. The [test report](REPORT.md)
records the four client/server combinations of OpenSSL 3.5.10 and 3.6.5.

The 1.0.10 Ubuntu 22.04 amd64 test archive was `autobricks-kpqc-1.0.10-ubuntu-22.04-amd64.tar.gz`.
See the [installation and usage guide](package/README.md) and
[package verification results](REPORT.md#version-1010).
The host supplies OpenSSL separately.

The development target is Linux x86-64 with OpenSSL 3.0 through 3.6. Support for another operating system,
architecture, OpenSSL release or parameter set is not implied until that
combination has a recorded functional test result.

## Project boundary

The provider exposes KpqC key management, signature and key encapsulation
operations through public OpenSSL EVP and provider APIs. Algorithm-specific
code remains behind separate adapters so that upstream formats, constants and
return conventions do not leak into the provider dispatch layer.

AIMer and HAETAE can sign certificates. All 16 profiles can appear as
subject public keys. The tests exercise OpenSSL locally. Autobricks PKI
integration and hardware key isolation are outside the
verified scope.

The provider permits raw public-key exchange and encrypted private-key
backups. It rejects raw private-key transfer through EVP parameters and
plaintext private-key output. Unknown names and mismatched profiles fail.

## Source provenance

Algorithm source may be adopted only from a pinned upstream revision with a
matching specification and test-vector set. Each adopted revision must record
the source URL, full commit ID or publisher distribution version, archive
SHA-256, specification revision, license, vector provenance and local patches
in the [vendor manifest](vendor/manifest.json). The [vector inventory](vendor/vectors.txt)
records the matching responses and their digests.

The adopted upstream reference distributions for 1.0.14 are listed below.

- [AIMer](https://github.com/samsungsds-opensource/AIMer) retains V3.0 rowpar.
- [HAETAE](https://www.kpqc.cryptolab.co.kr/haetae) moves from 1.1.2 to 1.2.1
  with updated sampling and secret cleanup.
- [NTRU+](https://www.ntruplus.org/specification) uses the November 5
  [portable implementation](https://github.com/ntruplus/ntruplus/tree/0c648674f33c962bd067db0715cf2111f37916ea/Reference_Implementation)
  with canonical encoding checks and output clearing on failure.
- [SMAUG-T](https://www.kpqc.cryptolab.co.kr/smaug-t) moves from 1.1.1 to 1.2.1
  with updated randomness failure handling and secret cleanup.

An upstream URL identifies a review source. The manifest determines which
revision is used for a build.

### Upstream revision records

The following records identify the sources checked on 2026-12-23.
AIMer and NTRU+ use full Git revisions. HAETAE and SMAUG-T use the
publisher's versioned archives. The complete machine-readable records,
including source and vector paths, are in `vendor/manifest.json`.

```json
[
  {
    "name": "AIMer",
    "repository": "https://github.com/samsungsds-opensource/AIMer",
    "branch": "main",
    "checked_at": "2026-12-23",
    "checked_timezone": "Asia/Seoul",
    "upstream_head": "1453a7c3a76d763b23f6459a50bf815d8eb32dc0",
    "distribution_label": "V3.0 rowpar",
    "specification": "KS as identified by upstream README",
    "archive_url": "https://github.com/samsungsds-opensource/AIMer/raw/1453a7c3a76d763b23f6459a50bf815d8eb32dc0/AIMer.zip",
    "archive_sha256": "e9a6ad1c16eaaaf7abe6ae9f953b40d9c4addf1adedaca00539077d409682139",
    "enabled_profiles": ["AIMer-128f", "AIMer-128s", "AIMer-192f", "AIMer-192s", "AIMer-256f", "AIMer-256s"],
    "status": "adopted"
  },
  {
    "name": "HAETAE",
    "source_page": "https://www.kpqc.cryptolab.co.kr/haetae",
    "checked_at": "2026-12-23",
    "checked_timezone": "Asia/Seoul",
    "distribution_version": "1.2.1",
    "specification": "261204",
    "archive_url": "https://drive.google.com/uc?export=download&id=1BtAKLJGRyk49aux6gXAV9mQXkIkQE8Ra",
    "archive_sha256": "337dc78247124081efa27f23ae4fda2379c77367560430a7235f2beaffb83d29",
    "enabled_profiles": ["HAETAE-2", "HAETAE-3", "HAETAE-5"],
    "status": "adopted"
  },
  {
    "name": "NTRU+",
    "repository": "https://github.com/ntruplus/ntruplus",
    "branch": "main",
    "source_page": "https://www.ntruplus.org/specification",
    "checked_at": "2026-12-23",
    "checked_timezone": "Asia/Seoul",
    "upstream_head": "0c648674f33c962bd067db0715cf2111f37916ea",
    "specification": "2026-07-10",
    "archive_url": "https://codeload.github.com/ntruplus/ntruplus/zip/0c648674f33c962bd067db0715cf2111f37916ea",
    "archive_sha256": "0668a385c1900613874b8401d5b6640af3357d221a8dfb91c65e9b1ddfa12294",
    "enabled_profiles": ["NTRUplus-768", "NTRUplus-864", "NTRUplus-1152"],
    "status": "adopted"
  },
  {
    "name": "SMAUG-T",
    "source_page": "https://www.kpqc.cryptolab.co.kr/smaug-t",
    "checked_at": "2026-12-23",
    "checked_timezone": "Asia/Seoul",
    "distribution_version": "1.2.1",
    "specification": "261204",
    "archive_url": "https://drive.google.com/uc?export=download&id=18luzoxVdVBA_RlfPC21BdKTYJz3zJn7N",
    "archive_sha256": "3fc6b6bbf85d9f0bd9b96567bab339f781acd63642f93f2b2090caaced5b0fc9",
    "enabled_profiles": ["SMAUG-T-1", "SMAUG-T-3", "SMAUG-T-5", "SMAUG-T-T"],
    "status": "adopted"
  }
]
```

The NTRU+ import copies shared files from the 768 source tree into the
864 and 1152 trees where the upstream archive uses relative links.

The following diagram shows how upstream revisions are reviewed and adopted.

```mermaid
flowchart TD
    A[Check specification and upstream distribution] --> B[Record commit or distribution version and check time]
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
    N[New upstream revision] --> O[Create a new review record]
    O --> C
```

An upstream update never changes an adopted build implicitly. A new revision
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
- an OpenSSL 3.0 through 3.6 installation containing headers and shared libraries.

The OpenSSL headers used for compilation and the OpenSSL runtime library must
belong to the same installation. Set `OPENSSL_PREFIX` to that installation
prefix and set `OPENSSL_LIBDIR` for a multiarch library directory.

### Build from source

```bash
OPENSSL_PREFIX="<absolute-openssl-prefix>"
OPENSSL_LIBDIR="$OPENSSL_PREFIX/lib"
if [ -f "$OPENSSL_PREFIX/lib64/libcrypto.so" ]; then
    OPENSSL_LIBDIR="$OPENSSL_PREFIX/lib64"
fi
OPENSSL_DIR="$OPENSSL_PREFIX" OPENSSL_LIBDIR="$OPENSSL_LIBDIR" cargo build --release --locked --no-default-features

mkdir -p bin/production/providers bin/providers
cp bin/cargo/release/libautobricks_kpqc.so \
    bin/production/providers/autobricks-kpqc.so
scripts/provider-boundary.sh "$OPENSSL_PREFIX" "$OPENSSL_LIBDIR" \
    bin/production/providers &&
    cp bin/production/providers/autobricks-kpqc.so bin/providers/
```

The boundary check requires Python 3, GNU coreutils and the matching
libssl development files. It checks the module before copying it to
the shared development path. Keep Cargo features disabled for production.
`--all-features` includes the experimental module behavior.

### Startup checks for source builds

Build from the repository root so Cargo uses the Python 3 workspace wrapper
in `.cargo/config.toml`. The wrapper writes a SHA-256 reference into the
final linked image. The digest covers the entire file with the 32-byte
reference field zeroed. Do not strip, re-link or otherwise modify it afterward.
For a separate application statically linking the Rust library, run
`python3 package/seal-module.py <final-executable>` once on the freshly
linked application in the trusted build environment. Never generate a new
reference from an installed or untrusted file.

The build system, loader, OS and OpenSSL default provider are trusted.
The installer must protect the image, its parent directories and loader links
against replacement by the runtime account and other unauthorized users.
Use administrator ownership and read-only access for consumers, including
equivalent ACLs on Windows. Linux also requires readable `/proc/self/maps`
and rejects group- or world-writable images. The embedded digest detects
file changes relative to the protected reference. It cannot authenticate a
replacement of both code and reference or prevent execution by a compromised
loader. This check covers the backing file at startup, not live memory.

Before registration, the provider verifies the image and tests all 16 profiles
once per loaded image. The public Rust API triggers the same checks on first
use in its host image. Concurrent callers wait for completion. Only the running
state permits operations. A failed test leaves that image in the error state.
The internal adapters used for testing are not provider exports.

The startup answers in `src/provider/post_answers.inc` were fixed from the
1.0.13 adapters using a byte counter starting at zero for each profile.
They cover the public and private key bytes followed by the signature over
`Autobricks KpqC POST` or the ciphertext and both shared secrets. Startup also
checks signature verification or shared-secret agreement. TC-029 independently
compares the adapters with upstream vectors. See [TC-061](test/TC-061-provider-post.md)
for the startup regression procedure.

The Rust build artifact is
`bin/cargo/release/libautobricks_kpqc.so`. OpenSSL resolves a provider by its
provider name, so the deployable module must be named
`autobricks-kpqc.so`. `bin/providers/` is the development location; it is not
an installation directory.

### Load and inspect a development build

```bash
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" \
    "$OPENSSL_PREFIX/bin/openssl" list -providers \
    -provider-path ./bin/providers \
    -provider default \
    -provider autobricks-kpqc

LD_LIBRARY_PATH="$OPENSSL_LIBDIR" \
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
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" \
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

### Save a key and issue a KpqC certificate

After the source build, set `OPENSSL_PREFIX` and `OPENSSL_LIBDIR` to the
absolute paths of the selected installation and its `lib` or `lib64` directory.
Set `KPQC_PASSFILE` to an absolute path to a protected, nonempty test
passphrase file outside the checkout. Run this example from the repository
root. It prints the path to a private temporary directory and leaves the
test files there for inspection. Remove the directory after use.
Use separate protected credentials for real identities.

```bash
(
    set -eu
    umask 077
    module_dir="$PWD/bin/providers"
    export LD_LIBRARY_PATH="$OPENSSL_LIBDIR"
    kpqc_openssl() {
        operation=$1
        shift
        "$OPENSSL_PREFIX/bin/openssl" "$operation" -provider-path "$module_dir" \
            -provider default -provider autobricks-kpqc "$@"
    }
    demo_dir=$(mktemp -d)
    printf 'Test files in %s\n' "$demo_dir"
    cd "$demo_dir"
    kpqc_openssl genpkey -algorithm AIMer-128f -aes-256-cbc \
        -pass "file:$KPQC_PASSFILE" -out issuer.key
    kpqc_openssl req -new -x509 -config /dev/null -key issuer.key \
        -passin "file:$KPQC_PASSFILE" -subj /CN=TestRoot -days 2 \
        -addext 'basicConstraints=critical,CA:TRUE,pathlen:0' \
        -addext 'keyUsage=critical,keyCertSign,cRLSign' \
        -addext 'subjectKeyIdentifier=hash' -out root.pem

    kpqc_openssl genpkey -algorithm NTRUplus-768 -aes-256-cbc \
        -pass "file:$KPQC_PASSFILE" -out recipient.key
    kpqc_openssl pkey -in recipient.key -passin "file:$KPQC_PASSFILE" \
        -pubout -out recipient.pub
    kpqc_openssl pkey -pubin -in recipient.pub -pubout -outform DER -out recipient.der
    printf '%s\n' 'basicConstraints=critical,CA:FALSE' \
        'keyUsage=critical,keyEncipherment' 'subjectKeyIdentifier=hash' \
        'authorityKeyIdentifier=keyid:always' > leaf.ext
    kpqc_openssl x509 -new -force_pubkey recipient.pub -subj /CN=Recipient \
        -CA root.pem -CAkey issuer.key -passin "file:$KPQC_PASSFILE" \
        -days 1 -set_serial 2 -extfile leaf.ext -out leaf.pem
    kpqc_openssl verify -x509_strict -check_ss_sig -no-CApath -no-CAstore \
        -CAfile root.pem leaf.pem
    kpqc_openssl x509 -in leaf.pem -pubkey -noout -out verified.pub
    cmp recipient.pub verified.pub
)
```

Expect `leaf.pem: OK` and a successful public-key comparison. The CA signs
the recipient's public key. A KEM key can receive an encapsulated secret
but cannot sign a certificate. To exercise a full chain with an intermediate
and use the certified keys in new processes, run the following command.

```bash
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" python3 scripts/x509.py \
    "$OPENSSL_PREFIX/bin/openssl" "$PWD/bin/providers"
```

The runner verifies each chain with an explicit root, an untrusted
intermediate, `-x509_strict` and `-check_ss_sig`. It compares the extracted
key with the issued key and tests signing or KEM agreement. See
[OpenSSL chain verification](https://docs.openssl.org/3.5/man3/X509_verify_cert/)
and [the test cases](TESTCASE.md#key-persistence-and-x509-in-106).
The RSA controls in `scripts/identity-integration.sh` run separately.

### Key formats and object identifiers

Load both `default` and `autobricks-kpqc`. The provider registers fixed
UUID-derived **project OIDs** with [OpenSSL core](https://docs.openssl.org/3.5/man7/provider-base/).
These identifiers and private-key octets are specific to this project.
Other implementations may use different values. AIMer uses its key OID for signatures.
HAETAE uses separate signature OIDs starting in 1.0.9. AlgorithmIdentifier
parameters are absent.

| Profile | Signature OID since 1.0.9 |
| --- | --- |
| HAETAE-2 | `2.25.191440947212988059027686655460510626644` |
| HAETAE-3 | `2.25.44882635411403860671563085635722534582` |
| HAETAE-5 | `2.25.28109981372640903982869554533014861415` |

The two versions read each other's SPKI and encrypted private keys. HAETAE
signatures and certificates fail verification across the version boundary
in both directions. Reissue all affected signatures, including those on
certificates with non-HAETAE subject keys. Verify new chains with the new
trust anchors before cutover. Keep historical verification separate.

| Profile | Key OID |
| --- | --- |
| AIMer-128f | `2.25.249012949498151718687406030027143536885` |
| AIMer-128s | `2.25.117300617404156190652381654241624795335` |
| AIMer-192f | `2.25.180318010784698441080183884982849806641` |
| AIMer-192s | `2.25.107477238221580033970125932360291402414` |
| AIMer-256f | `2.25.234091591475286152263114844270776011538` |
| AIMer-256s | `2.25.76632487146644348112929223157938010037` |
| HAETAE-2 | `2.25.297022248909685201063049016484238940695` |
| HAETAE-3 | `2.25.249922638497299724414229362041546502109` |
| HAETAE-5 | `2.25.132653362242715719204231207966011488710` |
| NTRUplus-768 | `2.25.287431415315875081757409558873496330677` |
| NTRUplus-864 | `2.25.29504217766179498897147952629189904675` |
| NTRUplus-1152 | `2.25.178363551425685877422191235452051999851` |
| SMAUG-T-1 | `2.25.112694040681015554558287602105911079134` |
| SMAUG-T-3 | `2.25.187058448146713573675380596049258285583` |
| SMAUG-T-5 | `2.25.117884933180477720839423940030350599339` |
| SMAUG-T-T | `2.25.106232595772579245367066492180577726968` |

- Public keys use SubjectPublicKeyInfo (SPKI) with the raw public key in a
  byte-aligned BIT STRING. Both DER and PEM (`PUBLIC KEY`) are available.
- For private output, select `EncryptedPrivateKeyInfo`, AES-256-CBC and a
  nonempty passphrase. The encoder writes encrypted PKCS#8 in DER or PEM
  (`ENCRYPTED PRIVATE KEY`). The tested PBES2 envelope uses PBKDF2 with
  HMAC-SHA256, 600,000 iterations and a fresh 16-byte salt.
- The inner PrivateKeyInfo OCTET STRING holds the fixed-length public key,
  private key and a 32-byte SHA-256 checksum over the decimal dotted OID
  in ASCII without a terminator followed by both keys in that order.
  The checksum detects corruption. It cannot authenticate a backup.
- Restore only trusted, access-controlled backups. OpenSSL unwraps the PEM
  and encryption layers before passing the inner DER to the KpqC decoder.
  Direct input of that plaintext inner structure is possible. Applications
  requiring encryption on input must enforce the outer format themselves.
  Restoration checks the profile, encoding, checksum and key pair. A full
  pair check needs entropy.

See [the C round-trip example](src/test/persistence.c) for passphrase
handling and encrypted DER output with the OpenSSL
[encoder](https://docs.openssl.org/3.5/man7/provider-encoder/) and
[decoder](https://docs.openssl.org/3.5/man7/provider-decoder/) APIs.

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

For a versioned installation, the loader link `/usr/lib/autobricks-kpqc.so` resolves to
`/usr/lib/autobricks/libautobricks_kpqc_1.0.14.so`. A component that loads it through an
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
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" \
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
- denial of raw and unencrypted private-key export;
- encrypted PEM and DER recovery, OID checks and KpqC certificate paths;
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

From the repository root, set `OPENSSL_PREFIX` to the selected OpenSSL
installation. For 3.2–3.4 endpoints set `KPQC_PQC_MODULE` to the absolute
path of the tested `autobricks-pqc.so`. The runner detects `lib64` or `lib` and accepts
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
Download each `archive_url` under the corresponding `archive` filename.
The verifier checks archive digests before extraction, replays the patches
in a temporary directory, and compares the files and license copies.
Without the directory, TC-014 reports BLOCKED even if the local KATs pass.
[The vector inventory](vendor/vectors.txt) lists every expected response
file, hash and case count.

For the full runtime matrix set `PREFIX35` and `PREFIX36` to the installation
prefixes and `LIB35` and `LIB36` to their actual library directories.
With `--peer-prefix`, the validator runs the certificate suite in both
local and both cross-version directions. Run from the project root. Use `--exhaustive` on the validator to expand the
signed-message matrix from 56 to 252 rows.

```sh
export KPQC_ARCHIVES
scripts/validate.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35" \
    --peer-prefix "$PREFIX36" --peer-libdir "$LIB36"
scripts/check-provider-rebuild.sh "$PREFIX35" "$LIB35"
scripts/check-provider-rebuild.sh "$PREFIX36" "$LIB36"
scripts/sanitize.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35"
scripts/sanitize.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35" --tsan
scripts/sanitize.sh --openssl-prefix "$PREFIX35" --openssl-libdir "$LIB35" --rust
scripts/sanitize.sh --openssl-prefix "$PREFIX36" --openssl-libdir "$LIB36"
scripts/sanitize.sh --openssl-prefix "$PREFIX36" --openssl-libdir "$LIB36" --tsan
scripts/sanitize.sh --openssl-prefix "$PREFIX36" --openssl-libdir "$LIB36" --rust
```

TC-055 runs during normal Linux validation with glibc 2.33 or newer and
readable `/proc/self/smaps_rollup`. It samples the process after warmup and
at completed operation batches. Sanitizer builds skip footprint sampling
because instrumented allocators change memory use.

TC-056 uses `--rust` to run the library tests with compiler-instrumented Rust
AddressSanitizer and leak detection. Install Rust nightly through rustup for
this check. Set `KPQC_RUST_TOOLCHAIN` to select an installed dated nightly.
The stable production toolchain stays unchanged. Run the Rust and C sanitizer
checks separately. See [memory test criteria](TESTCASE.md#tc-055--memory-use).

Builds use `bin/<OpenSSL-version>/release/` with separate modules, child
executables and Cargo targets. Each child checks its headers, loaded
libcrypto and provider version. The validator leaves the primary build in
`bin/providers/` and `bin/bm-kpqc`. The deterministic KAT generator and fault
injection controls are confined to test programs.

### Rebuild a platform candidate

Run from a clean checkout in a Linux x86-64 environment with Docker, Rust
1.89.0, the Rust target libraries, and the locked Cargo dependencies cached
locally. Supply a build image with GCC, GNU Make and binutils for the
selected Ubuntu version. Use the AArch64 GNU cross compiler for arm64.
Use Ubuntu 22.04 with MinGW-w64 for Windows. The target OpenSSL 3.5.10
prefix must contain `include/` and `lib/` with the appropriate link library.

```sh
python3 package/build-archive.py --check-version
package/build-docker.sh "$PLATFORM" "$BUILD_IMAGE" "$OPENSSL_PREFIX"
python3 package/build-archive.py --platform "$PLATFORM"
```

Use one of the five platform keys in [package/manifest.json](package/manifest.json).
The Docker wrapper compiles production inputs into `bin/`. The archive builder
checks the provider, benchmark, notices and final archive against reviewed
SHA-256 values. It refuses different bytes at an existing destination.
Build all five before running [TC-058](test/TC-058-binary-matrix.md).
The Docker candidate procedure does not replace the upstream archive
verification required for a production release.

### Production package verification

Run the commands below from the repository root on Ubuntu 22.04 amd64.
Use a new output directory on a controlled build host. The default builder
requires a clean commit. An explicit `--candidate` before the paths records
an uncommitted development build for local validation.

```sh
set -eu
: "${OUT:?Set OUT to a new absolute path outside the checkout}"
package/build-production.sh "$PREFIX35" "$LIB35" "$OUT"
version=$(cat VERSION)
module="libautobricks_kpqc_${version}.so"
sha256sum -c "$OUT/evidence/artifacts.sha256"
cmp "$OUT/$module" bin/3.5.10/release/providers/autobricks-kpqc.so
cmp "$OUT/bm-kpqc" bin/3.5.10/release/bm-kpqc
dest=bin/ubuntu-22.04/amd64
install -d "$dest"
install -m 0644 "$OUT/$module" "$dest/"
install -m 0755 "$OUT/bm-kpqc" "$dest/"
(cd bin && sha256sum ubuntu-22.04/amd64/bm-kpqc \
    "ubuntu-22.04/amd64/$module" > SHA256SUMS)
python3 package/build-archive.py
scripts/test-release.sh "$PREFIX35" "$LIB35" "$PREFIX36" "$LIB36"
```

Compare the independent build with the full validator's outputs before
packaging. [DEPENDENCIES.md](DEPENDENCIES.md) pins the two binaries.
[The package manifest](package/manifest.json) pins all archive members,
including documentation and license digests. Review any discrepancy before
changing either file. TC-046 checks the archive and runs the extracted
binaries on both runtimes, including installation under a temporary root.
No host installation is required.

**Credential compatibility and detached signatures**

For TC-053, set `BASELINE_MODULES` to an isolated 1.0.8 provider directory.
Both directories must contain the loader name `autobricks-kpqc.so`.
The test generates disposable credentials and checks both directions.

```sh
LD_LIBRARY_PATH="$LIB35" python3 scripts/version-interop.py \
    "$PREFIX35/bin/openssl" "$BASELINE_MODULES" bin/providers
```

The release builder requires `KPQC_ARCHIVES` and verifies original sources
before compilation. TC-052 uses a disposable signer in the package test.
The detached signature covers a SHA-256 inventory of the named archive,
package and vendor manifests, vector inventory and Cargo lockfile. Run
verification from the matching reviewed source tree with a public key
obtained independently. Keep the detached signature outside the archive.

```sh
LD_LIBRARY_PATH="$LIB35" python3 package/release-signature.py verify \
    "$ARCHIVE" "$SIGNATURE" "$TRUSTED_PUBLIC_KEY" --openssl "$PREFIX35/bin/openssl"
```

The signing operation uses the same arguments with `sign` and an external
signing key reference. It checks archive contents against the reviewed
package manifest and owner binaries before creating a new signature file.
An existing signature is never overwritten.

### Version 1.0.8 mutual TLS sessions

Set `PREFIX35` and `PREFIX36` to OpenSSL installations with matching
headers, shared libssl and libcrypto, and the OpenSSL executable. Run the
focused session tests from the repository root.

```sh
scripts/validate.sh --mtls-only --openssl-prefix "$PREFIX35" \
    --peer-prefix "$PREFIX36"
```

Omit `--peer-prefix` to test just the selected runtime. The script builds
the module and test endpoints. Each endpoint runs in a separate process
on a local socket pair. The test creates fresh root, intermediate, server
and client identities in a private temporary directory.

- **Authentication** uses one signature profile throughout each chain and
  for both TLS CertificateVerify signatures. Autobricks PQC on 3.2–3.4 and the
  default provider on 3.5–3.6 supply ML-DSA-44, ML-DSA-65 and ML-DSA-87.
  The experimental KpqC test module supplies AIMer
  and HAETAE.
- **Key exchange** uses the OpenSSL hybrid group `X25519MLKEM768`.
  No classical fallback is permitted. NTRU+ and SMAUG-T remain separate
  EVP KEM tests.
- **Acceptance** requires strict path validation on both sides, expected
  DNS subject alternative names, key and signature OIDs throughout each
  chain, the expected handshake signatures and group, a verified
  `ping`/`pong` exchange and TLS shutdown.

For the nine KpqC profiles only, the harness loads a separate, non-distributable
provider from `bin/<OpenSSL-version>/test-mtls/providers/`. Cargo builds it
with `--no-default-features --features test-mtls` and a dedicated target directory.
ML-DSA sessions and all identity issuance use the production module instead.
The test harness opts into [provider TLS signature capabilities](https://docs.openssl.org/3.5/man7/provider-base/)
via `OSSL_PROVIDER_load_ex` with `kpqc-test-mtls=yes`. The identifiers
`0xFE40` through `0xFE48` are [private-use signature schemes](https://www.rfc-editor.org/rfc/rfc8446.html#section-4.2.3)
assigned for these tests. They are absent from the production binary, including
explicit opt-in attempts. They are disabled by default in the test binary.
Both endpoints must agree on the assignments in
[mtls.h](src/test/provider/mtls.h). The tests establish local interoperability
between these builds only. Never copy the test provider into `bin/providers/`,
`build/` or an installation. TC-045 and TC-046 gate the production binary and
package; a packaged module must reject private-use TLS schemes. For package
ML-DSA checks use `scripts/mtls.py --production-only`. The earlier 1.0.7
report covers a single module with optional registration.

| Case | Combined result |
| --- | --- |
| TC-041 · ML-DSA | 12 authenticated sessions |
| TC-042 · AIMer and HAETAE | 36 authenticated sessions |
| TC-043 · Six rejection cases per profile and runtime pair | 288 rejected handshakes |
| TC-044 · ML-DSA binary messages in both directions | 24,000 byte-for-byte matches |
| TC-045 · Production and test activation | 12 load checks across both runtimes |
| TC-046 · Extracted package | 12 ML-DSA sessions, 72 rejections and 24,000 messages |

Each ML-DSA profile used a separate root, issuer, server and client
certificate. Each of the four runtime pairs exchanged 1,000 requests and
1,000 replies per profile after the initial ping and pong. The
[per-profile results](REPORT.md#108-mutual-tls)
include OpenSSL security bits, certificate key and signature sizes, and
the negotiated key exchange group.

### Version 1.0.6 results

| Test | OpenSSL 3.5.10 | OpenSSL 3.6.5 |
| --- | ---: | ---: |
| TC-034–036 · public and encrypted private round trips, including rejection tests | 32/32 | 32/32 |
| TC-037 · root and intermediate certificates | 9 + 9 | 9 + 9 |
| TC-038–039 · verified leaves and certified-key operations | 16/16 | 16/16 |
| TC-040 · invalid chains rejected | 64/64 | 64/64 |
| TC-040 · KEM signing attempts rejected | 7/7 | 7/7 |
| TC-024 · benchmark samples | 16,000 | 16,000 |

The original and restored leaf certificates verified on both runtimes.
Separate runs also verified credentials written by the other runtime in
both directions. See the [1.0.6 report](REPORT.md#version-106-result)
for the runtime matrix, detector startup retries and operation timings.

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

Autobricks KpqC original code is available under the [MIT License](LICENSE).
Third-party components retain their respective licenses.

Verified third-party license texts and source-identification hashes are kept
in [third-party-licenses/README.md](third-party-licenses/README.md). Distribution packaging must carry
the notices required by the exact source and OpenSSL revisions included in
that build.
