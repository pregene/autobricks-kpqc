# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.12 | libautobricks_kpqc_1.0.12.so | Ubuntu 22.04 amd64 | 553a1d5abb10ec84b5aab3c17a664f2bdcae927f22c2f128507236ccc606b32a |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`34155114471b40624d7c7c5315fa15cc3fcf4cb7a8b5d0b3f8fbebc32e7e46fe`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
