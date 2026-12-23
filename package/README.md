# Autobricks KpqC 1.0.13 for Ubuntu 22.04

This x86-64 archive contains the OpenSSL provider `autobricks-kpqc.so`
and its command-line benchmark `bm-kpqc`. The benchmark loads the provider
at run time. The benchmark uses OpenSSL 3.5.10 headers. The provider and benchmark
were tested on Ubuntu 22.04.5 LTS with OpenSSL 3.5.10 and 3.6.5. The binaries are for development and integration testing.

### Upgrading from 1.0.8

HAETAE 1.2.1 uses new signature identifiers. Key identifiers are unchanged.
Inventory every certificate signed with HAETAE, including trust anchors,
intermediates and leaf certificates regardless of subject key type. Reissue
affected chains from the root down with the new provider. Distribute the
replacement trust anchors independently and validate both peers before
cutover. Keep the previous provider and credentials together for rollback.
Old and new HAETAE signatures do not verify across versions.

## 1. Select OpenSSL

Use a shared OpenSSL 3.5.10 or 3.6.5 installation with the `openssl` command and
`libcrypto.so.3`. The archive does not bundle OpenSSL. The system OpenSSL
3.0 installation on Ubuntu 22.04 is outside the tested configuration.
Keep the system libraries in place. Set the following variables in Bash
for the current session, adjusting the prefix to your installation.

```bash
: "${OPENSSL_PREFIX:?Set OPENSSL_PREFIX to the selected installation}"
OPENSSL_LIBDIR="$OPENSSL_PREFIX/lib"
if [ -f "$OPENSSL_PREFIX/lib64/libcrypto.so.3" ]; then
    OPENSSL_LIBDIR="$OPENSSL_PREFIX/lib64"
fi
test -r "$OPENSSL_LIBDIR/libcrypto.so.3" || echo "Check OPENSSL_LIBDIR"
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" "$OPENSSL_PREFIX/bin/openssl" version
```

Continue only when the library exists and the command reports the selected
OpenSSL version. For a custom library layout, set `OPENSSL_LIBDIR` to the
directory that contains `libcrypto.so.3`.

## 2. Extract and run without root

From the download directory, compare the SHA-256 digest with the release
notes before extraction. Keep the directory structure and symbolic links
intact. Run the remaining commands from the extracted directory.

```bash
sha256sum autobricks-kpqc-1.0.13-ubuntu-22.04-amd64.tar.gz
tar -xzf autobricks-kpqc-1.0.13-ubuntu-22.04-amd64.tar.gz
cd autobricks-kpqc-1.0.13-ubuntu-22.04-amd64
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" ./bm-kpqc --version
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" ./bm-kpqc --help
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" "$OPENSSL_PREFIX/bin/openssl" list -providers \
    -provider-path "$PWD" -provider default -provider autobricks-kpqc
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" ./bm-kpqc --provider-path "$PWD" --samples 3
```

Check the benchmark banner for `1.0.13` and the provider list for
`autobricks-kpqc` with version `1.0.13` and status `active`. A successful
benchmark exits with status zero and ends with `result=PASS`. Pass a
directory to `--provider-path`. The loader looks for `autobricks-kpqc.so`
inside it.

## 3. Run a full benchmark

```bash
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" ./bm-kpqc --provider-path "$PWD" \
    --samples 1000 > bm-kpqc.log && tail -n 1 bm-kpqc.log
grep '^summary ' bm-kpqc.log
```

The default is 1,000 samples per profile. A complete run produces 16,000
sample rows, 48 operation summaries and 16 functional results. Each summary
reports minimum, median, mean, p95 and maximum latency in microseconds.

| Family | Profiles | Operations |
| --- | --- | --- |
| AIMer | 128f, 128s, 192f, 192s, 256f, 256s | Generate keys, sign, verify |
| HAETAE | 2, 3, 5 | Generate keys, sign, verify |
| NTRU+ | 768, 864, 1152 | Generate keys, encapsulate, decapsulate |
| SMAUG-T | 1, 3, 5, T | Generate keys, encapsulate, decapsulate |

The benchmark exercises key-pair consistency, public-key export and import, signature tampering,
shared-secret agreement and malformed KEM inputs. Keys are ephemeral.

### Key storage, certificates and mutual TLS

The provider supports PEM and DER public keys and passphrase-protected
PKCS#8 private-key output. Load both the default and KpqC providers.
The following example creates an encrypted test key and derives its public
key in a new process. Set `KPQC_PASSFILE` to an absolute path to a private,
nonempty test passphrase file before running it. Use trusted backups only.
The private format contains a corruption checksum and project-specific OIDs.
Protect saved files against substitution.

```bash
(
    set -eu
    umask 077
    export LD_LIBRARY_PATH="$OPENSSL_LIBDIR"
    work=$(mktemp -d)
    printf 'Test files in %s\n' "$work"
    "$OPENSSL_PREFIX/bin/openssl" genpkey -provider-path "$PWD" \
        -provider default -provider autobricks-kpqc -algorithm AIMer-128f \
        -aes-256-cbc -pass "file:$KPQC_PASSFILE" -out "$work/private-key.pem"
    "$OPENSSL_PREFIX/bin/openssl" pkey -provider-path "$PWD" \
        -provider default -provider autobricks-kpqc -in "$work/private-key.pem" \
        -passin "file:$KPQC_PASSFILE" -pubout -out "$work/public-key.pem"
)
```

Remove the temporary test files after inspection. See the
certificate example in the source README
for issuance and chain verification.

The source test suite
runs TLS 1.3 sessions in separate processes. It requires development headers,
libssl, Rust, a C compiler and Python. From the v1.0.13 source root, run
`scripts/validate.sh --mtls-only --openssl-prefix "$OPENSSL_PREFIX"`.
The benchmark in this archive measures EVP operations. The session runner
is a separate source test.

The packaged provider supports all 16 EVP profiles and KpqC certificates.
The package session tests use ML-DSA-44, ML-DSA-65 or ML-DSA-87 and
X25519MLKEM768 from OpenSSL. Experimental AIMer and HAETAE TLS schemes
are compiled only into a separate development module. That module is
excluded from this archive.

## 4. Optional system installation

For a fresh installation, first check that the destination files and links
below are unused. Stop if any of the destination files or symlinks already exist.
Install only from the trusted extracted directory. The OpenSSL module
name is a link to the versioned file. The second link exposes the
standard Autobricks library name.

```bash
sudo install -d -m 0755 /usr/bin/autobricks /usr/lib/autobricks
sudo install -m 0755 bm-kpqc /usr/bin/autobricks/bm-kpqc
sudo install -m 0644 usr/lib/autobricks/libautobricks_kpqc_1.0.13.so \
    /usr/lib/autobricks/libautobricks_kpqc_1.0.13.so
sudo ln -s autobricks/libautobricks_kpqc_1.0.13.so /usr/lib/autobricks-kpqc.so
sudo ln -s autobricks/libautobricks_kpqc_1.0.13.so /usr/lib/libautobricks_kpqc.so
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" /usr/bin/autobricks/bm-kpqc \
    --provider-path /usr/lib --samples 3
```

To use the installed provider directly with OpenSSL, load both providers
in the same command. To inspect signatures or KEMs, replace
`-key-managers` with `-signature-algorithms` or `-kem-algorithms`.

```bash
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" "$OPENSSL_PREFIX/bin/openssl" list \
    -key-managers -provider-path /usr/lib -provider default -provider autobricks-kpqc
```

## 5. Remove a manual installation

Only remove the files installed above. Check that both links still point
to this version and that the benchmark still reports 1.0.13 before removal.

```bash
LD_LIBRARY_PATH="$OPENSSL_LIBDIR" /usr/bin/autobricks/bm-kpqc --version
readlink /usr/lib/autobricks-kpqc.so
readlink /usr/lib/libautobricks_kpqc.so
```

If both targets are `autobricks/libautobricks_kpqc_1.0.13.so` and the version
matches, remove the links, executable and provider.

```bash
sudo rm -- /usr/lib/autobricks-kpqc.so /usr/lib/libautobricks_kpqc.so
sudo rm -- /usr/bin/autobricks/bm-kpqc /usr/lib/autobricks/libautobricks_kpqc_1.0.13.so
```

## Build and notices

Source version `v1.0.13`. See
[DEPENDENCIES.md](DEPENDENCIES.md) for binary checksums and [third-party-licenses/](third-party-licenses/)
for third-party license texts and notices.
