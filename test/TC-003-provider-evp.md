# TC-003: OpenSSL Provider EVP Integration

## Objective

Verify that OpenSSL 3.5 loads `autobricks-kpqc.so`, fetches every enabled
profile from that provider and completes the public EVP operations.

## Preconditions

- TC-001 and TC-002 pass.
- The tested OpenSSL 3.5 prefix contains matching headers and runtime libraries.
- The provider and benchmark executable were produced from the same source.

## Procedure

1. Run `scripts/validate.sh --openssl-prefix <prefix>`.
2. Verify provider and key-manager discovery.
3. Generate a key, sign and verify with AIMer-256s and HAETAE-5.
4. Generate a key, encapsulate and decapsulate with NTRUplus-1152 and
   SMAUG-T-5.
5. Compare each sender and recipient secret with `CRYPTO_memcmp`.
6. Run the benchmark with the module absent and confirm provider loading fails.

## Expected result

All enabled algorithms are fetched from `provider=autobricks-kpqc`; valid
operations succeed, secrets agree and an absent module cannot be masked by the
default provider.

## Evidence requirements

Record the OS, architecture, OpenSSL header and runtime versions, module hash,
upstream revisions, operation counts, output sizes and timing output.
