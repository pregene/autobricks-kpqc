# Autobricks KPQC Error Codes

The Autobricks Family registry allocates `9201–9250` to KPQC. Released
meanings are permanent and must not be reused.

| Code | Name | Meaning |
| ---: | --- | --- |
| 9201 | `CONFIGURATION_INVALID` | Required KPQC runtime or benchmark configuration is missing or invalid. |
| 9202 | `PROVIDER_LOAD_FAILED` | The Autobricks KPQC OpenSSL provider cannot be loaded. |
| 9203 | `ENTROPY_FAILED` | OpenSSL core entropy could not be obtained for a randomized operation. |
| 9204 | `KEY_GENERATION_FAILED` | A selected KPQC profile could not generate a key pair. |
| 9205 | `SIGNATURE_FAILED` | A signature could not be generated. |
| 9206 | `VERIFICATION_FAILED` | A signature verification operation failed internally. An ordinary invalid signature is not logged. |
| 9207 | `ENCAPSULATION_FAILED` | A KEM encapsulation operation failed. |
| 9208 | `DECAPSULATION_FAILED` | A KEM decapsulation operation failed internally. Scheme-defined ciphertext rejection is not logged separately. |
| 9209 | `INPUT_INVALID` | An operation name, profile, argument, key component, or buffer length is invalid. |
| 9210 | `INTERNAL_FAILED` | An otherwise classified KPQC internal operation failed. |
| 9211 | `RSA_WRONG_PRIVATE_KEY_ACCEPTED` | The RSA-OAEP integration test unexpectedly succeeded in decrypting with an unrelated private key. |
| 9212–9250 | Reserved | Reserved for future KPQC errors. |

Runtime events use `ERROR [KPQC:<CODE>]` or `ERROR [KPQC-BM:<CODE>]`
followed by a stable `reason` token and bounded structured context.
