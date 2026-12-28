# TC-061 Provider initialization and power-on self-tests

## Objective

Verify that the OpenSSL module and a separate Rust consumer require a valid
final image and successful known-answer tests before key generation.

## Preconditions

Use a Linux release build from the project root with OpenSSL 3, Python 3,
Rust and a C compiler. Set OPENSSL_DIR, OPENSSL_LIBDIR and LD_LIBRARY_PATH
for the selected OpenSSL installation. Use its matching module and rlib.

## Procedure

Run the TC-061 step of scripts/validate.sh or run the following command
from the repository root with the default Cargo target directory.

```sh
python3 scripts/provider-post.py "$OPENSSL_DIR/bin/openssl" \
    bin/cargo/release/libautobricks_kpqc.so \
    bin/cargo/release/libautobricks_kpqc.rlib
```

1. Exercise encrypted AIMer key generation through OpenSSL in a fresh process.
2. Link a standalone Rust consumer and attempt NTRUplus key generation twice.
3. Exercise the internal query and generation callbacks before initialization
   and twice after initialization. Keep this unit evidence separate.
4. Repeat each path with an empty digest, an incorrect digest, an appended
   byte, and an intentionally incorrect known answer with a matching image
   digest. The runner changes only temporary copies.

## Expected result and evidence

Keep the OpenSSL version, input image hash, exit status and all 15 result
lines. The normal image produces an encrypted key and permits Rust generation.
Each invalid module fails initialization without output or a signal.
Rust must return an operation error twice without requesting entropy.
The callback test must deny discovery and generation before initialization
and retain the error state on repeated failure. No private keys are logged.

## Extracted package checks

After TC-058, run `python3 scripts/package-post.py "$CONFIG"` with the same
private runtime configuration. The runner verifies each archive and extracted
binary against the manifest before copying the module to a private directory.
Each of the 35 combinations requires a normal benchmark pass and four
initialization failures. Missing and incorrect references, an appended byte,
and a wrong known answer with a matching file digest must each produce exit
code 1, an OpenSSL initialization failure and no benchmark output.
Retain all per-case exit codes. The original archives remain unchanged.
