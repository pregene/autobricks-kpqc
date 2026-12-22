# HAETAE

Reference source code for HAETAE -- efficient and compact KpqC-winning, lattice-based, post-quantum Digital Signature Algorithm (DSA). Visit our [official website](https://www.kpqc.cryptolab.co.kr/haetae) for more information.

HAETAE is a module lattice-based signature scheme for shorter and easily maskable signatures. While based on the Fiat-Shamir with Aborts paradigm, like the NIST-selected Dilithium signature scheme, our design choices target an improved complexity/compactness compromise that is highly relevant for many space-limited scenarios such as DNSSEC. We primarily focus on reducing signature and verification key sizes so that signatures fit into one TCP or UDP datagram while preserving a high level of security against various attacks.

## Build

Please refer to [Reference Implementation README](reference_implementation/README.md).

## Known Answer Tests

`kat/` holds the Known Answer Test (KAT) files of every parameter set, and
`kat/SHA256SUMS` their SHA-256. `./kat.sh check` builds the reference
implementation from source and checks that it reproduces these files byte for
byte. It needs CMake, a C compiler and the OpenSSL development files (the KAT
generator draws its randomness with AES-256 in counter mode, as in NIST's
`PQCgenKAT`).

## License

The codes and the specifications are under the MIT license.

## Contributors

- Jung Hee Cheon (Seoul National University (SNU) & CryptoLab Inc.)
- Hyeongmin Choe (University of Luxembourg)
- Julien Devevey (ANSSI)
- Tim Güneysu (Ruhr University Bochum & DFKI)
- Dongyeon Hong (Samsung Electronics)
- Minhyeok Kang (CryptoLab Inc.)
- Taekyung Kim (CryptoLab Inc.)
- Jeongbeen Ko
- Markus Krausz (TÜV Informationstechnik GmbH)
- Georg Land (Intel)
- Marc Möller (Ruhr University Bochum) *
- Junbum Shin (CryptoLab Inc.)
- Damien Stehlé (CryptoLab Inc.)
- MineJune Yi
