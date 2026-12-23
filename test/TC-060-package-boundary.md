# TC-060 Package isolation of experimental TLS signatures

## Objective

Check the extracted production module on every platform against a separate
positive control built with the same version and target architecture.

## Preconditions

Use the five pinned archives and the [TC-058 configuration](TC-058-binary-matrix.md).
Supply OpenSSL 3.5.10 libssl beside libcrypto. Add a `probes` object mapping
`amd64`, `arm64` and `windows` to private control directories. Use the
corresponding compiler, Rust target and OpenSSL development prefix for each.
Use Ubuntu 22.04 controls on both Ubuntu versions.

## Procedure

1. Build `src/test/provider_boundary.c` outside the archive using the target
   compiler with `-DAUTOBRICKS_KPQC_VERSION="$(cat VERSION)"`, OpenSSL include
   and library paths and `-lssl -lcrypto`. Save as `probe` or `probe.exe`.
2. In a separate Cargo target directory run
   `cargo build --locked --release --no-default-features --features test-mtls --target "$target"`.
   Copy the resulting module into the control directory as
   `test/autobricks-kpqc.so` or `test/autobricks-kpqc.dll`.
3. Run `python3 scripts/package-boundary.py CONFIG.json`. The runner verifies
   archive, module and benchmark digests and checks both binaries for test
   markers and ASan/TSan initialization symbols. It requires the four TLS
   test markers in the control.
4. Run the probe in a new process for each module and each load mode.
   Use default loading, explicit activation via the provider API and
   configuration-file activation. Run ARM64 under emulation and execute
   Windows programs via WSL interop.

## Expected result and evidence

Record all 30 TC-060 rows with their TC-045 probe output. Production has no
provider capability callback and advertises zero experimental signatures in
all modes. The control advertises zero by default and nine when enabled
through either explicit path. Check the provider name and version, private
signature selection and availability of standard ML-DSA and X25519MLKEM768.
