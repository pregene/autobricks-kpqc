# TC-058 Packaged binary compatibility

## Objective

Run each unchanged integration package against seven OpenSSL runtimes.
Keep this evidence separate from TC-057, which rebuilds against each version.

## Preconditions

Use a Linux x86-64 WSL host with Python 3.12, Docker with ARM64 emulation,
Windows executable interop, and the matching OpenSSL shared libraries.
Provide the five archives in `build/` and a private JSON configuration.
The `images` object maps each Ubuntu platform in `package/manifest.json`
to its matching Docker image. Each of `amd64`, `arm64` and `windows` maps
all seven version strings below to absolute paths. Use the directory
containing libcrypto.so.3 on Linux and the complete path to libcrypto-3-x64.dll
on Windows. Set `windows_temp` to a writable Windows directory mounted in WSL.

## Procedure

1. Run `python3 package/build-archive.py --check-version`. Confirm that
   replacing the manifest or dependency file with the preceding version in
   a disposable checkout fails the same check.
2. Build the five archives following the repository README. Repeat the
   build in a fresh directory and compare the archive SHA-256 values.
3. Run `python3 scripts/binary-matrix.py "$CONFIG"`. Extract each package
   once. Run the same benchmark and provider on 3.0.2, 3.1.8, 3.2.6, 3.3.7,
   3.4.8, 3.5.10 and 3.6.5. Change only the runtime between executions.

## Expected result

Require matching archive, benchmark and module digests. Check the version
banner and help sections on 3.5.10. Require 3.5.10 build headers, the exact
requested runtime, 16 distinct functional passes, 48 samples and a final
`result=PASS` for each invocation. The runner must report 35 successful
combinations. The benchmark does not test certificates or TLS.

## Evidence

Record all platform/runtime results, emulation, build environment and
archive hashes in REPORT.md or the linked manifest. Keep failures and
retest outcomes separate. Identify release candidates separately from
published assets.

### Per-run records

Set `evidence_directory` in the private JSON to an existing empty directory
to retain command arguments, exit codes, output and pinned artifact hashes
for each platform and version. Use a new directory for a rerun. These logs
contain local paths and should remain private.
