# Test Case Registry

| ID | Purpose | Case file |
| --- | --- | --- |
| TC-001 | Verify the pinned upstream source and KAT baseline. | `TC-001-upstream-kat.md` |
| TC-002 | Verify native Rust adapters, entropy failure and malformed input handling. | `TC-002-native-adapters.md` |
| TC-003 | Build, provider loading and discovery. | [Provider](TC-003-provider-evp.md) |
| TC-004 | Signature key generation. | [Acceptance cases](../TESTCASE.md) |
| TC-005 | Signature generation and verification. | [Acceptance cases](../TESTCASE.md) |
| TC-006 | Signature tamper rejection. | [Acceptance cases](../TESTCASE.md) |
| TC-007 | KEM key generation. | [Acceptance cases](../TESTCASE.md) |
| TC-008 | KEM encapsulation and decapsulation. | [Acceptance cases](../TESTCASE.md) |
| TC-009 | KEM malformed input behavior. | [Acceptance cases](../TESTCASE.md) |
| TC-010 | Provider and CLI failure paths. | [Acceptance cases](../TESTCASE.md) |
| TC-011 | Performance report and bottleneck analysis. | [Acceptance cases](../TESTCASE.md) |
| TC-012 | Panic gate. | [Panic gate](TC-012-panic-gate.md) |
| TC-013 | Build with OpenSSL 3.5 and 3.6; verify version, exact algorithm names, and adapter/header incremental rebuilds. | [Acceptance cases](../TESTCASE.md) |
| TC-014 | Supply KPQC_ARCHIVES and run scripts/verify-vendor.py with Python 3.10+. | [Acceptance cases](../TESTCASE.md) |
| TC-015 | Regenerate the pinned KAT response files for all profiles with `scripts/kat.sh`. | [Acceptance cases](../TESTCASE.md) |
| TC-016 | Export, import and re-export raw public bytes for every profile. | [Acceptance cases](../TESTCASE.md) |
| TC-017 | Request private/keypair transfer and attempt private operations with public-only keys. | [Acceptance cases](../TESTCASE.md) |
| TC-018 | Use the provider callback and EVP to submit absent, duplicate, null, wrong-type, short, long and private inputs. | [Acceptance cases](../TESTCASE.md) |
| TC-019 | Exchange signature public keys between exec-created processes for every 3.5/3.6 direction. | [Acceptance cases](../TESTCASE.md) |
| TC-020 | Exchange KEM public keys between exec-created processes for every version direction. | [Acceptance cases](../TESTCASE.md) |
| TC-021 | Fail request one and, when present, request two of key generation. | [Acceptance cases](../TESTCASE.md) |
| TC-022 | Run 2, 4, 8, 16 and 32 independent workers across all profiles. | [Acceptance cases](../TESTCASE.md) |
| TC-023 | Run C adapters, dispatcher and vendored code with ASan and UBSan. | [Acceptance cases](../TESTCASE.md) |
| TC-024 | Run 1,000 benchmark samples for every profile on each recorded runtime. | [Acceptance cases](../TESTCASE.md) |
| TC-025 | Issue recipient KEM and sender signature key pairs, exchange only public keys between independent processes, derive a per-message key and send an authenticated AES-256-GCM ciphertext. | [Acceptance cases](../TESTCASE.md) |
| TC-026 | Issue an RSA-3072 private key and derived public key with the OpenSSL default provider, encrypt with RSA-OAEP SHA-256 and decrypt with the private key. | [Acceptance cases](../TESTCASE.md) |
| TC-027 | Create a one-day self-signed X.509 CA test certificate from the RSA key, verify it with `-check_ss_sig` and compare its public key with the issued public key. | [Acceptance cases](../TESTCASE.md) |
| TC-028 | Generate two independent pairs per profile. | [Acceptance cases](../TESTCASE.md) |
| TC-029 | Run adapter_kat against vendor/vectors.txt. | [Acceptance cases](../TESTCASE.md) |
| TC-030 | Start 2, 4, 8, 16 and 32 pthreads at a barrier. | [Acceptance cases](../TESTCASE.md) |
| TC-031 | Run scripts/sanitize.sh with --tsan on the TC-030 workloads. | [Acceptance cases](../TESTCASE.md) |
| TC-032 | Run scripts/validate.sh with --peer-prefix. | [Acceptance cases](../TESTCASE.md) |
| TC-033 | Exercise the two signers per KEM in the README table on each runtime pair. | [Acceptance cases](../TESTCASE.md) |
| TC-034 | Round-trip public keys and profile OIDs. | [Acceptance cases](../TESTCASE.md#key-persistence-and-x509-in-106) |
| TC-035 | Restore encrypted private keys. | [Acceptance cases](../TESTCASE.md#key-persistence-and-x509-in-106) |
| TC-036 | Reject invalid keys and unsafe exports. | [Acceptance cases](../TESTCASE.md#key-persistence-and-x509-in-106) |
| TC-037 | Issue KpqC CA certificates. | [Acceptance cases](../TESTCASE.md#key-persistence-and-x509-in-106) |
| TC-038 | Verify three-certificate paths. | [Acceptance cases](../TESTCASE.md#key-persistence-and-x509-in-106) |
| TC-039 | Use certified keys in fresh processes. | [Acceptance cases](../TESTCASE.md#key-persistence-and-x509-in-106) |
| TC-040 | Reject invalid chains and KEM signing. | [Acceptance cases](../TESTCASE.md#key-persistence-and-x509-in-106) |
| TC-041 | ML-DSA mutual TLS sessions. | [Acceptance cases](../TESTCASE.md#tls-13-mutual-authentication-in-108) |
| TC-042 | KpqC mutual TLS sessions. | [Acceptance cases](../TESTCASE.md#tls-13-mutual-authentication-in-108) |
| TC-043 | Reject invalid credentials, incorrect OIDs and classical-only key exchange. | [Acceptance cases](../TESTCASE.md#tls-13-mutual-authentication-in-108) |
| TC-044 | Verify binary traffic in both directions for all three ML-DSA profiles. | [Acceptance cases](../TESTCASE.md#tc-044--ml-dsa-bidirectional-application-messages) |
| TC-045 | Prove production/test provider build and activation separation. | [Acceptance cases](../TESTCASE.md#productiontest-provider-boundary) |
| TC-046 | Validate production-only package inventory and extracted artifacts. | [Acceptance cases](../TESTCASE.md#productiontest-provider-boundary) |
| TC-047 | NTRU+ canonical encoding and output clearing. | [1.0.9 cases](../TESTCASE.md#version-109-acceptance) |
| TC-048 | HAETAE signature separation and reissuance. | [1.0.9 cases](../TESTCASE.md#version-109-acceptance) |
| TC-049 | SMAUG-T entropy and interoperability. | [1.0.9 cases](../TESTCASE.md#version-109-acceptance) |
| TC-050 | Archive provenance and patch rejection. | [1.0.9 cases](../TESTCASE.md#version-109-acceptance) |
| TC-051 | Malformed input regression tests. | [1.0.9 cases](../TESTCASE.md#version-109-acceptance) |
| TC-052 | Detached inventory signatures. | [1.0.9 cases](../TESTCASE.md#version-109-acceptance) |
| TC-053 | Bidirectional credential and operation compatibility. | [1.0.9 cases](../TESTCASE.md#version-109-acceptance) |
| TC-054 | Verify private key erasure immediately before deallocation. | [Key erasure](../TESTCASE.md#tc-054--private-key-erasure) |
| TC-055 | Track RSS, PSS and glibc heap use after EVP rounds. | [Memory use](../TESTCASE.md#tc-055--memory-use) |
| TC-056 | Verify compiler instrumentation and run Rust ASan tests. | [Rust ASan](../TESTCASE.md#tc-056--rust-addresssanitizer) |
| TC-057 | Verify OpenSSL 3.0 through 3.6 interoperability. | [Compatibility](TC-057-openssl-compatibility.md) |
| TC-058 | Run unchanged packages with seven OpenSSL runtimes. | [Binary matrix](TC-058-binary-matrix.md) |
| TC-059 | Check streaming signature state and allocation failures. | [Streaming callbacks](TC-059-stream.md) |
| TC-060 | Check TLS test isolation on all packages. | [Package boundaries](TC-060-package-boundary.md) |
| TC-061 | Verify module integrity, POST and operation gating. | [Provider startup](TC-061-provider-post.md) |

[TESTCASE.md](../TESTCASE.md) and the linked specifications define all 61 cases.
