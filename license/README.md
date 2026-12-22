# Third-Party Licenses

This directory preserves the license notices distributed with the upstream
KpqC reference implementation archives adopted by this project. The files are
copied verbatim except for line-ending normalization.

| Component | Source | Version or commit | Archive SHA-256 | License files |
| --- | --- | --- | --- | --- |
| AIMer | `https://github.com/samsungsds-opensource/AIMer` | `1453a7c3a76d763b23f6459a50bf815d8eb32dc0` | `e9a6ad1c16eaaaf7abe6ae9f953b40d9c4addf1adedaca00539077d409682139` | `AIMer-LICENSE.txt`, `AIMer-NOTICE.txt` |
| HAETAE | `https://www.kpqc.cryptolab.co.kr/haetae` | `1.2.1` | `337dc78247124081efa27f23ae4fda2379c77367560430a7235f2beaffb83d29` | `HAETAE-LICENSE.txt` |
| NTRU+ | `https://www.ntruplus.org/specification` | `0c648674f33c962bd067db0715cf2111f37916ea` | `0668a385c1900613874b8401d5b6640af3357d221a8dfb91c65e9b1ddfa12294` | `NTRUplus-LICENSE.txt` |
| SMAUG-T | `https://www.kpqc.cryptolab.co.kr/smaug-t` | `1.2.1` | `3fc6b6bbf85d9f0bd9b96567bab339f781acd63642f93f2b2090caaced5b0fc9` | `SMAUG-T-LICENSE.txt` |

The source identifiers and digests record the 2026-12-23 review.
`vendor/manifest.json` identifies the exact source and enabled profiles.
Changing an adopted revision requires checking this directory again against
the replacement source.

OpenSSL is a build and runtime dependency rather than vendored KpqC source.
Its license must be preserved in the eventual package according to the exact
OpenSSL distribution selected for that build.
