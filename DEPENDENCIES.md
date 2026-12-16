# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.7 | libautobricks_kpqc_1.0.7.so | Ubuntu 22.04 amd64 | 1fd0860c2ca786282230e38e7179ba1915ca051bd496702b343e4632897004ed |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`8896c554f55efbe54dd8734a25c39910b2e3e94a4a327cd51c0a94b8ec3bc7c8`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
