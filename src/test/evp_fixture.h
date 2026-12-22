#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/params.h>
#include <openssl/provider.h>
#include <openssl/rand.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>

#define PROP "provider=autobricks-kpqc"
static const unsigned char msg[32] = "Autobricks KpqC process test";

struct state {
    OSSL_LIB_CTX *ctx;
    OSSL_PROVIDER *def;
    OSSL_PROVIDER *kpqc;
};

static int load(struct state *s, const char *path)
{
    memset(s, 0, sizeof(*s));
    s->ctx = OSSL_LIB_CTX_new();
    if (!s->ctx || !OSSL_PROVIDER_set_default_search_path(s->ctx, path))
        return 0;
    s->def = OSSL_PROVIDER_load(s->ctx, "default");
    s->kpqc = OSSL_PROVIDER_load(s->ctx, "autobricks-kpqc");
    return s->def && s->kpqc;
}
static void unload(struct state *s)
{
    OSSL_PROVIDER_unload(s->kpqc);
    OSSL_PROVIDER_unload(s->def);
    OSSL_LIB_CTX_free(s->ctx);
}
static EVP_PKEY *keygen(OSSL_LIB_CTX *ctx, const char *name)
{
    EVP_PKEY_CTX *c = EVP_PKEY_CTX_new_from_name(ctx, name, PROP);
    EVP_PKEY *k = NULL;
    if (!c || EVP_PKEY_keygen_init(c) <= 0 || EVP_PKEY_generate(c, &k) <= 0) {
        EVP_PKEY_free(k);
        k = NULL;
    }
    EVP_PKEY_CTX_free(c);
    return k;
}
static unsigned char *export_pub(EVP_PKEY *k, size_t *n)
{
    OSSL_PARAM *ps = NULL;
    const OSSL_PARAM *p;
    unsigned char *out = NULL;
    if (EVP_PKEY_todata(k, EVP_PKEY_PUBLIC_KEY, &ps) <= 0)
        return NULL;
    p = OSSL_PARAM_locate_const(ps, OSSL_PKEY_PARAM_PUB_KEY);
    if (p && !ps[1].key && p->data && p->data_size) {
        *n = p->data_size;
        out = OPENSSL_memdup(p->data, *n);
    }
    OSSL_PARAM_free(ps);
    return out;
}
static EVP_PKEY *import_pub(OSSL_LIB_CTX *ctx, const char *name, unsigned char *p, size_t n)
{
    EVP_PKEY_CTX *c = EVP_PKEY_CTX_new_from_name(ctx, name, PROP);
    EVP_PKEY *k = NULL;
    OSSL_PARAM ps[2] = {OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, p, n),
                        OSSL_PARAM_construct_end()};
    if (!c || EVP_PKEY_fromdata_init(c) <= 0 ||
        EVP_PKEY_fromdata(c, &k, EVP_PKEY_PUBLIC_KEY, ps) <= 0) {
        EVP_PKEY_free(k);
        k = NULL;
    }
    EVP_PKEY_CTX_free(c);
    return k;
}
static unsigned char *sign_transcript(OSSL_LIB_CTX *ctx, EVP_PKEY *k,
                                      const unsigned char digest_value[32], size_t *n)
{
    EVP_MD_CTX *m = EVP_MD_CTX_new();
    unsigned char *out = NULL;
    if (!m || EVP_DigestSignInit_ex(m, NULL, NULL, ctx, PROP, k, NULL) <= 0 ||
        EVP_DigestSign(m, NULL, n, digest_value, 32) <= 0)
        goto done;
    out = OPENSSL_malloc(*n);
    if (!out || EVP_DigestSign(m, out, n, digest_value, 32) <= 0) {
        OPENSSL_free(out);
        out = NULL;
    }
done:
    EVP_MD_CTX_free(m);
    return out;
}
static int verify_transcript(OSSL_LIB_CTX *ctx, EVP_PKEY *k,
                             const unsigned char digest_value[32], const unsigned char *sig,
                             size_t sn)
{
    EVP_MD_CTX *m = EVP_MD_CTX_new();
    int ok = m && EVP_DigestVerifyInit_ex(m, NULL, NULL, ctx, PROP, k, NULL) > 0
                 ? EVP_DigestVerify(m, sig, sn, digest_value, 32)
                 : -1;
    EVP_MD_CTX_free(m);
    return ok;
}

static inline int kem_agreement(OSSL_LIB_CTX *ctx, EVP_PKEY *pub, EVP_PKEY *key)
{
    EVP_PKEY_CTX *enc = EVP_PKEY_CTX_new_from_pkey(ctx, pub, PROP);
    EVP_PKEY_CTX *dec = EVP_PKEY_CTX_new_from_pkey(ctx, key, PROP);
    size_t a = 0, b = 0, d = 0;
    unsigned char *ct = NULL, *ss = NULL, *got = NULL;
    int ok = enc && dec && EVP_PKEY_encapsulate_init(enc, NULL) == 1 &&
             EVP_PKEY_decapsulate_init(dec, NULL) == 1 &&
             EVP_PKEY_encapsulate(enc, NULL, &a, NULL, &b) == 1;
    if (ok) {
        ct = OPENSSL_malloc(a);
        ss = OPENSSL_malloc(b);
        got = OPENSSL_malloc(b);
        d = b;
        ok = ct && ss && got && EVP_PKEY_encapsulate(enc, ct, &a, ss, &b) == 1 &&
             EVP_PKEY_decapsulate(dec, got, &d, ct, a) == 1 && d == b &&
             !CRYPTO_memcmp(ss, got, b);
    }
    OPENSSL_free(ct);
    OPENSSL_clear_free(ss, b);
    OPENSSL_clear_free(got, b);
    EVP_PKEY_CTX_free(enc);
    EVP_PKEY_CTX_free(dec);
    return ok;
}
