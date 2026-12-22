# Autobricks KpqC binary dependencies

| Component | Version | Linux artifact | Architecture | SHA-256 |
| --- | --- | --- | --- | --- |
| kpqc | 1.0.9 | libautobricks_kpqc_1.0.9.so | Ubuntu 22.04 amd64 | c67f45b6627722a94b67a132c4ab651ff18bf7450c0fa8abc1e2525b74fae5ed |

The OpenSSL module name `autobricks-kpqc.so` resolves to the versioned
provider. The SHA-256 of `bm-kpqc` is
`bd162db4884045b950ab7efbc10563c2beef01a7a0807f17c0b21bbbe8a49aa0`.

The benchmark was compiled with OpenSSL 3.5.10 headers. The host supplies
`libcrypto.so.3`, `libgcc_s.so.1`, glibc and the x86-64 ELF loader.
OpenSSL is a separate runtime dependency.
