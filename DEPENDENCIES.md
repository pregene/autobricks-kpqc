# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.14 | libautobricks_kpqc_1.0.14.so | Ubuntu 22.04 amd64 | 3d6246054766a00f66d09771766f350756754d2fd1e9a58d7d0cba1ad816dc8f |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`24e513da1ea0c92990c797729ce7af373410394fb688136f6dccf355c64ca6c7`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
