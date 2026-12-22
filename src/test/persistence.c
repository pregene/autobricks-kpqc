#include "../provider/profiles.h"
#include <openssl/decoder.h>
#include <openssl/encoder.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/provider.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct entry {
    const char *name, *oid;
};
#define ENTRY(F, P, L, B, O) {L, O},
static const struct entry entries[] = {KPQC_PROFILES(ENTRY)};
static const char *current;
#define CHECK(test)                                                                            \
    do {                                                                                       \
        if (!(test)) {                                                                         \
            fprintf(stderr, "[PERSIST][FAIL] profile=%s line=%d check=%s\n", current,          \
                    __LINE__, #test);                                                          \
            ERR_print_errors_fp(stderr);                                                       \
            exit(EXIT_FAILURE);                                                                \
        }                                                                                      \
    } while (0)

static int encode(EVP_PKEY *key, int selection, const char *format, const char *cipher,
                  const unsigned char *pass, unsigned char **out, size_t *n)
{
    int priv = (selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) != 0;
    OSSL_ENCODER_CTX *ctx = OSSL_ENCODER_CTX_new_for_pkey(
        key, selection, format, priv ? "EncryptedPrivateKeyInfo" : "SubjectPublicKeyInfo",
        NULL);
    int ok = ctx && (!cipher || OSSL_ENCODER_CTX_set_cipher(ctx, cipher, NULL)) &&
             (!pass || OSSL_ENCODER_CTX_set_passphrase(ctx, pass, 32)) &&
             OSSL_ENCODER_to_data(ctx, out, n) == 1;
    OSSL_ENCODER_CTX_free(ctx);
    return ok;
}

static EVP_PKEY *decode(const unsigned char *buf, size_t n, int selection, const char *format,
                        const unsigned char *pass)
{
    EVP_PKEY *key = NULL;
    OSSL_DECODER_CTX *ctx =
        OSSL_DECODER_CTX_new_for_pkey(&key, format, NULL, current, selection, NULL, NULL);
    CHECK(ctx && (!pass || OSSL_DECODER_CTX_set_passphrase(ctx, pass, 32) == 1));
    int ok = OSSL_DECODER_from_data(ctx, &buf, &n) == 1 && n == 0;
    OSSL_DECODER_CTX_free(ctx);
    if (!ok) {
        EVP_PKEY_free(key);
        key = NULL;
    }
    return key;
}

/* TC-051. Replay the same truncation offsets for each DER input. */
static void check_truncations(const unsigned char *data, size_t length, int selection,
                              const unsigned char *pass)
{
    unsigned state = 109;
    CHECK(length > 1);
    for (int i = 0; i < 32; ++i) {
        state = state * 1664525u + 1013904223u;
        size_t n = 1 + state % (length - 1);
        CHECK(!decode(data, n, selection, "DER", pass));
        ERR_clear_error();
    }
}

static void check_encoding(EVP_PKEY *key, const struct entry *entry, const char *format)
{
    unsigned char pass[32], *pub = NULL, *priv = NULL, *again = NULL;
    size_t pn = 0, sn = 0, an = 0;
    CHECK(RAND_bytes(pass, sizeof(pass)) == 1);
    CHECK(encode(key, EVP_PKEY_PUBLIC_KEY, format, NULL, NULL, &pub, &pn));
    EVP_PKEY *public_key = decode(pub, pn, EVP_PKEY_PUBLIC_KEY, format, NULL);
    CHECK(public_key && EVP_PKEY_eq(key, public_key) == 1);
    CHECK(encode(public_key, EVP_PKEY_PUBLIC_KEY, format, NULL, NULL, &again, &an));
    CHECK(an == pn && !memcmp(again, pub, pn));
    OPENSSL_free(again);
    again = NULL;
    an = 0;
    CHECK(encode(key, EVP_PKEY_KEYPAIR, format, "AES-256-CBC", pass, &priv, &sn));
    if (!strcmp(format, "DER")) {
        check_truncations(pub, pn, EVP_PKEY_PUBLIC_KEY, NULL);
        check_truncations(priv, sn, EVP_PKEY_KEYPAIR, pass);
        printf("[TC-051][PASS] profile=%s seed=109 DER truncations=64\n", current);
        const unsigned char *p = priv;
        X509_SIG *container = d2i_X509_SIG(NULL, &p, (long)sn);
        CHECK(container && p == priv + sn);
        const X509_ALGOR *alg = NULL;
        X509_SIG_get0(container, &alg, NULL);
        CHECK(OBJ_obj2nid(alg->algorithm) == NID_pbes2);
        X509_SIG_free(container);
        p = pub;
        X509_PUBKEY *spki = d2i_X509_PUBKEY(NULL, &p, (long)pn);
        ASN1_OBJECT *oid = NULL;
        CHECK(spki && p == pub + pn && X509_PUBKEY_get0_param(&oid, NULL, NULL, NULL, spki));
        char text[80];
        CHECK(OBJ_obj2txt(text, sizeof(text), oid, 1) > 0 && !strcmp(text, entry->oid));
        unsigned char *encoded_oid = NULL;
        int oid_len = i2d_ASN1_OBJECT(oid, &encoded_oid);
        CHECK(oid_len > 2 && (size_t)oid_len < pn);
        X509_PUBKEY_free(spki);
        CHECK(!decode(pub, pn - 1, EVP_PKEY_PUBLIC_KEY, format, NULL));
        ERR_clear_error();
        /* A DER length octet can also be 0x06. Match the whole identifier. */
        size_t i = 0;
        while (i + (size_t)oid_len <= pn && memcmp(pub + i, encoded_oid, (size_t)oid_len))
            i++;
        CHECK(i + (size_t)oid_len <= pn);
        OPENSSL_free(encoded_oid);
        pub[i + (size_t)oid_len - 1] ^= 1;
        CHECK(!decode(pub, pn, EVP_PKEY_PUBLIC_KEY, format, NULL));
        ERR_clear_error();
    } else {
        CHECK(sn > 37 && !memcmp(priv, "-----BEGIN ENCRYPTED PRIVATE KEY-----", 37));
    }
    EVP_PKEY *restored = decode(priv, sn, EVP_PKEY_KEYPAIR, format, pass);
    CHECK(restored && EVP_PKEY_is_a(restored, current) &&
          EVP_PKEY_eq(restored, public_key) == 1);
    EVP_PKEY_CTX *pair = EVP_PKEY_CTX_new_from_pkey(NULL, restored, NULL);
    CHECK(pair && EVP_PKEY_pairwise_check(pair) == 1);
    EVP_PKEY_CTX_free(pair);
    OSSL_PARAM *raw = NULL;
    CHECK(EVP_PKEY_todata(restored, EVP_PKEY_KEYPAIR, &raw) <= 0 && !raw);
    ERR_clear_error();
    CHECK(!encode(restored, EVP_PKEY_KEYPAIR, format, NULL, pass, &again, &an) && !again);
    ERR_clear_error();
    pass[0] ^= 1;
    CHECK(!decode(priv, sn, EVP_PKEY_KEYPAIR, format, pass));
    ERR_clear_error();
    pass[0] ^= 1;
    if (!strcmp(format, "DER")) {
        priv[sn - 1] ^= 1;
        CHECK(!decode(priv, sn, EVP_PKEY_KEYPAIR, format, pass));
        ERR_clear_error();
    }
    OPENSSL_cleanse(pass, sizeof(pass));
    EVP_PKEY_free(restored);
    EVP_PKEY_free(public_key);
    OPENSSL_free(pub);
    OPENSSL_free(priv);
    printf("[TC-034/035/036][PASS] profile=%s format=%s public=%zu encrypted=%zu\n", current,
           format, pn, sn);
}

int main(int argc, char **argv)
{
    current = "provider";
    CHECK(argc == 2 && OSSL_PROVIDER_set_default_search_path(NULL, argv[1]));
    OSSL_PROVIDER *def = OSSL_PROVIDER_load(NULL, "default");
    OSSL_PROVIDER *kpqc = OSSL_PROVIDER_load(NULL, "autobricks-kpqc");
    CHECK(def && kpqc && sizeof(entries) / sizeof(*entries) == 16);
    for (size_t i = 0; i < 16; i++) {
        current = entries[i].name;
        printf("[TC-034/035/036][START] profile=%s\n", current);
        fflush(stdout);
        EVP_PKEY_CTX *gen =
            EVP_PKEY_CTX_new_from_name(NULL, entries[i].oid, "provider=autobricks-kpqc");
        EVP_PKEY *key = NULL;
        CHECK(gen && EVP_PKEY_keygen_init(gen) == 1 && EVP_PKEY_generate(gen, &key) == 1);
        CHECK(EVP_PKEY_is_a(key, current));
        check_encoding(key, entries + i, "DER");
        check_encoding(key, entries + i, "PEM");
        EVP_PKEY_free(key);
        EVP_PKEY_CTX_free(gen);
    }
    OSSL_PROVIDER_unload(kpqc);
    OSSL_PROVIDER_unload(def);
    puts("[PERSIST][RESULT] PASS profiles=16 formats=2");
    return 0;
}
