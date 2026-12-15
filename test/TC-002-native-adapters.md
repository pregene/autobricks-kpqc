# TC-002: Native Adapter Contracts

## Objective

Verify the Rust-to-C adapters for the four enabled profiles, including
entropy failure propagation and length validation.

## Preconditions

- TC-001 passes for the enabled profiles.
- `OPENSSL_DIR` identifies an OpenSSL 3.5 installation.

## Procedure

1. Run `cargo test` with `OPENSSL_DIR` set.
2. Generate and verify signatures with AIMer-256s and HAETAE-5.
3. Alter each message and confirm verification rejects it.
4. Encapsulate and decapsulate with NTRUplus-1152 and SMAUG-T-5.
5. Pass a truncated ciphertext and confirm rejection before native dispatch.
6. Inject an entropy callback failure and confirm key generation fails.

## Expected result

All four profiles complete their valid operation, tampering and malformed
lengths are rejected, and entropy failures return without retaining an output.

## Evidence requirements

Record the Rust and C compiler versions, OpenSSL version, test count and test
result. Retain sanitizer results separately when run.
