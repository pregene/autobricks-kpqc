# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.4 | libautobricks_kpqc_1.0.4.so | Ubuntu 22.04 amd64 | 2a76dbd8c31771ffeda643e0a6da8212d500adbd2260f3cb07656203768d92f0 |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`e498b122b2ef5d2d08f1eff98a9c15c0e29c320355a5c8e8d4391d134ae40909`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
