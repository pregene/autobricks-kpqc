# TC-001: Upstream KAT Baseline

## Objective

Verify that every source revision adopted in `vendor/manifest.json` matches
its recorded provenance and that the enabled upstream implementation produces
the corresponding known-answer vectors before provider integration.

## Preconditions

- The four upstream distributions and archive hashes are independently retrievable.
- A C11 compiler and the upstream build prerequisites are available.
- Deterministic KAT random generators are confined to the KAT executables.

## Procedure

1. Compare each pinned revision or distribution version, archive SHA-256 and license notice with the
   manifest and `third-party-licenses/` records.
2. Build the portable reference implementation outside the repository tree.
3. Generate the KAT response for each enabled profile.
4. Compare the generated response byte-for-byte with the vendored response.

## Expected result

Every provenance check and KAT comparison succeeds. A mismatch prevents the
revision from being marked adopted.

## Evidence requirements

Record the compiler, flags, platform, source revision, archive hash, profile,
vector count and comparison result.
