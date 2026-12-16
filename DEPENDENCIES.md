# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.8 | libautobricks_kpqc_1.0.8.so | Ubuntu 22.04 amd64 | 460c64727f467b34cbcce609839ca0320730e006494fd269a418a611254def1f |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`94b612119f5721f91907fb473fe9aaf2502ae7a929373a18e279fc7b0f35b0dc`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
