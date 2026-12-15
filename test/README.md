# Test Case Registry

| ID | Purpose | Case file |
| --- | --- | --- |
| TC-001 | Verify the pinned upstream source and KAT baseline. | `TC-001-upstream-kat.md` |
| TC-002 | Verify native Rust adapters, entropy failure and malformed input handling. | `TC-002-native-adapters.md` |
| TC-003 | Load the provider with OpenSSL 3.5 and exercise all enabled profiles through EVP. | `TC-003-provider-evp.md` |
| TC-012 | Reject uncontrolled panic, abort and signal exits at runtime boundaries. | `TC-012-panic-gate.md` |
| TC-013–TC-024 | Version 1.0.2 build, KAT, public exchange, process, failure, concurrency, sanitizer and benchmark acceptance cases. | `../TESTCASE.md` |
| TC-025–TC-027 | Version 1.0.3 signed KEM/AES-GCM messaging, RSA-OAEP and X.509 integration. | `../TESTCASE.md` |

The repository-root `TESTCASE.md` is the current complete acceptance matrix.
These original case files retain the detailed baseline procedures from initial
implementation.
