# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.13 | libautobricks_kpqc_1.0.13.so | Ubuntu 22.04 amd64 | a2670ae4fe5ec74a252f4c2764c79a9c01b2f7b09030ec7f05d52ee5773b3999 |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`149cd61c0f9301b1c190aa527b427f597b7673086b1488ea6518bafe0700aa47`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
