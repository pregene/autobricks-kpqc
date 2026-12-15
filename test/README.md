# Test Case Registry

| ID | Purpose | Case file |
| --- | --- | --- |
| TC-001 | Verify the pinned upstream source and KAT baseline. | `TC-001-upstream-kat.md` |
| TC-002 | Verify native Rust adapters, entropy failure and malformed input handling. | `TC-002-native-adapters.md` |
| TC-003 | Load the provider with OpenSSL 3.5 and exercise all enabled profiles through EVP. | `TC-003-provider-evp.md` |
| TC-012 | Reject uncontrolled panic, abort and signal exits at runtime boundaries. | `TC-012-panic-gate.md` |

The repository-root `TESTCASE.md` is the current complete acceptance matrix.
These original case files retain the detailed baseline procedures from initial
implementation.
