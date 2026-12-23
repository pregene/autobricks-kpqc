# TC-057 OpenSSL compatibility

## Objective

Verify the production provider on OpenSSL 3.0 through 3.6 and test TLS
interoperability on 3.2 through 3.6. This targeted suite excludes release
packaging, sanitizers, performance qualification and the full KAT suite.

## Preconditions

Use the build prerequisites in the README and matching headers, CLI and
shared libraries for each prefix. For any 3.2–3.4 TLS endpoint, export
`KPQC_PQC_MODULE` with the absolute path to the Autobricks PQC 1.0.4 module.
Allow local socket pairs. Use distinct patch versions for paired tests.

## Procedure

Run the first command per installation. Run the second for each pair.
Use `--openssl-libdir` and `--peer-libdir` for nonstandard library layouts.

```sh
scripts/validate.sh --compat-only --openssl-prefix "$OPENSSL_PREFIX"
scripts/validate.sh --compat-only --openssl-prefix "$OPENSSL_PREFIX" --peer-prefix "$PEER_PREFIX"
```

## Expected result

All 16 profiles complete key persistence, independent process exchange,
certificate validation and one benchmark sample. Nine signers create and verify CSRs and issue chains.
All seven KEM recipients recover matching secrets and cannot issue certificates.
Use the EVP probe for older readers without CLI encapsulation. Reject altered
chains and mismatched keys. Paired runs read certificates in both directions.

Exclude TLS when either endpoint is below 3.2. Otherwise require TLS 1.3 with
X25519MLKEM768, three production ML-DSA controls and nine experimental
AIMer / HAETAE profiles. Require six rejected handshakes per successful
session. The production KPQC module must exclude private TLS capabilities.

## Evidence

Keep the CLI and library versions, module identities, per-profile results,
certificate counts, applicable handshake and rejection totals, and the
TC-057 PASS line. Record exclusions and failures in REPORT.md.
