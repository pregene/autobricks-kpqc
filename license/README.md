# Third-Party Licenses

This directory preserves the license notices distributed with the upstream
KpqC reference implementation archives adopted by this project. The files are
copied verbatim except for line-ending normalization.

| Component | Upstream repository | Commit | Archive SHA-256 | License files |
| --- | --- | --- | --- | --- |
| AIMer | `https://github.com/samsungsds-opensource/AIMer` | `1453a7c3a76d763b23f6459a50bf815d8eb32dc0` | `e9a6ad1c16eaaaf7abe6ae9f953b40d9c4addf1adedaca00539077d409682139` | `AIMer-LICENSE.txt`, `AIMer-NOTICE.txt` |
| HAETAE | `https://github.com/CryptoLabInc/HAETAE` | `743c31df48183fc8c8a39a4f50a634da1c4af03a` | `9b69afb55ed96a20d9626b3ea729c291f9e4bfd8d880b740fcb30f6955c4ca72` | `HAETAE-LICENSE.txt` |
| NTRU+ | `https://github.com/ntruplus/reference` | `7166f57807899de407458fa46ce8929ac6491903` | `44fa5b5b6edbb2849322f41e6b0e808874caa9f6efcaa83ba72dce0d47512615` | `NTRUplus-LICENSE.txt` |
| SMAUG-T | `https://github.com/CryptoLabInc/SMAUG-T` | `bbc463cd788eae36c6d155cef667ac9dbd9054cd` | `d7213f1618282cbcb4090abe808a164f9689062f2b65b34fd86496b9923200d7` | `SMAUG-T-LICENSE.txt` |

The commit and archive digest identify the material adopted on 2026-12-15.
`vendor/manifest.json` identifies the exact source and enabled profiles.
Changing an adopted revision requires checking this directory again against
the replacement source.

OpenSSL is a build and runtime dependency rather than vendored KpqC source.
Its license must be preserved in the eventual package according to the exact
OpenSSL distribution selected for that build.
