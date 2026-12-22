# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.10 | libautobricks_kpqc_1.0.10.so | Ubuntu 22.04 amd64 | b4a78947560066d6a7257c3fafb084856fd34b3142bba8300b0bcf3173e54cfb |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`90bb05708b755a7afc087e93971ad3173d6a63bddd96a8f2f8a66db88a70d2a9`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
