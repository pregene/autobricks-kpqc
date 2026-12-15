# TC-012 — Panic Gate

## Objective

Verify that production Rust and the distributed runtime boundary do not expose
an uncontrolled panic, abort or signal exit.

## Preconditions

- The release provider and `bin/bm-kpqc` have been built.
- The selected OpenSSL 3.5 prefix is available.
- All 16 provider profiles are enabled.

## Procedure

1. Confirm that the release Cargo profile uses `panic = "abort"`.
2. Audit production Rust source for direct `panic!`, `unwrap`, `expect`,
   `todo!` and `unimplemented!` calls.
3. Execute the distributed binary with `--version` and `--help` and compare
   the exact banner to `VERSION`.
4. Exercise missing and invalid arguments and confirm exit status 2.
5. Exercise an absent provider and confirm exit status 1.
6. Execute key generation and matching operations for all 16 profiles.

## Expected result

Every PG-001 through PG-005 check reports `PASS`. No runtime check terminates
with SIGABRT or another signal-derived exit status.

## Evidence

Retain the labeled output from `scripts/panic-gate.sh`. The validation runner
executes this gate after producing the release provider and benchmark binary.
