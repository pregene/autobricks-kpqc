#define TEST_ALLOCATIONS
#include "fixture.h"
#include "key_release.h"

static size_t provide(const OSSL_CORE_HANDLE *h, unsigned char **out, int bits, size_t n,
                      size_t max)
{
    (void)h;
    (void)bits;
    (void)max;
    *out = OPENSSL_malloc(n);
    return *out && RAND_bytes(*out, (int)n) == 1 ? n : 0;
}

static void release(const OSSL_CORE_HANDLE *h, unsigned char *p, size_t n)
{
    (void)h;
    OPENSSL_clear_free(p, n);
}

static void check_imports(struct key *a, struct key *b)
{
    const size_t n = a->public_length;
    unsigned char *bytes = calloc(1, n + 1);
    REQUIRE(bytes);
    memcpy(bytes, b->public_key, n);
    struct key *copy = new_key(a->provider, a->profile);
    OSSL_PARAM valid[] = {OSSL_PARAM_octet_string(OSSL_PKEY_PARAM_PUB_KEY, a->public_key, n),
                          OSSL_PARAM_END};
    REQUIRE(copy && key_import(copy, EVP_PKEY_PUBLIC_KEY, valid));
    REQUIRE(!copy->private_key && copy->public_key != a->public_key);
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_from_name(NULL, a->profile->name, PROPERTIES);
    REQUIRE(ctx && EVP_PKEY_fromdata_init(ctx) == 1);
    for (int i = 0; i < 10; ++i) {
        OSSL_PARAM input[] = {OSSL_PARAM_octet_string(OSSL_PKEY_PARAM_PUB_KEY, bytes, n),
                              OSSL_PARAM_END, OSSL_PARAM_END};
        int selection = EVP_PKEY_PUBLIC_KEY;
        switch (i) {
        case 0:
            input[0] = OSSL_PARAM_construct_end();
            break;
        case 1:
            input[1] = input[0];
            break;
        case 2:
            input[0].data = NULL;
            break;
        case 3:
            input[0].data_type = OSSL_PARAM_UTF8_STRING;
            break;
        case 4:
            input[0].data_size--;
            break;
        case 5:
            input[0].data_size++;
            break;
        case 6:
            input[1] = input[0];
            input[1].key = OSSL_PKEY_PARAM_PRIV_KEY;
            break;
        case 7:
            selection = (EVP_PKEY_KEY_PARAMETERS | OSSL_KEYMGMT_SELECT_PRIVATE_KEY);
            break;
        case 8:
            selection = EVP_PKEY_KEYPAIR;
            break;
        case 9:
            if (strncmp(a->profile->name, "HAETAE", 6) &&
                strncmp(a->profile->name, "NTRUplus", 8))
                continue;
            memset(bytes, 0xff, n);
            break;
        }
        REQUIRE(!key_import(copy, selection, input));
        REQUIRE(!memcmp(copy->public_key, a->public_key, n));
        EVP_PKEY *out = NULL;
        REQUIRE(EVP_PKEY_fromdata(ctx, &out, selection, input) <= 0 && !out);
        ERR_clear_error();
    }
    REQUIRE(!key_import(copy, EVP_PKEY_PUBLIC_KEY, NULL));
    REQUIRE(!key_import(a, EVP_PKEY_PUBLIC_KEY, valid));
    REQUIRE(!key_import_types(EVP_PKEY_KEYPAIR) && !key_export_types((EVP_PKEY_KEY_PARAMETERS | OSSL_KEYMGMT_SELECT_PRIVATE_KEY)));
    fail_at = 1;
    REQUIRE(!key_import(copy, EVP_PKEY_PUBLIC_KEY, valid) && !fail_at);
    REQUIRE(!memcmp(copy->public_key, a->public_key, n));
    struct key recovered = *a;
    recovered.public_key = copy->public_key;
    REQUIRE(key_validate(&recovered, EVP_PKEY_KEYPAIR, OSSL_KEYMGMT_VALIDATE_FULL_CHECK));
    REQUIRE(key_import(copy, EVP_PKEY_PUBLIC_KEY, valid));
    EVP_PKEY *out = NULL;
    REQUIRE(EVP_PKEY_fromdata(ctx, &out, EVP_PKEY_PUBLIC_KEY, valid) == 1);
    EVP_PKEY_CTX *check = EVP_PKEY_CTX_new_from_pkey(NULL, out, PROPERTIES);
    REQUIRE(check && EVP_PKEY_public_check(check) == 1 &&
            EVP_PKEY_public_check_quick(check) == 1);
    REQUIRE(EVP_PKEY_pairwise_check(check) == 0);
    EVP_PKEY_CTX_free(check);
    EVP_PKEY_free(out);
    EVP_PKEY_CTX_free(ctx);
    free_key(copy);
    free(bytes);
}

struct fault {
    int calls, reject;
};

static int inject(void *arg, uint8_t *bytes, size_t n)
{
    struct fault *f = arg;
    return ++f->calls < f->reject && RAND_bytes(bytes, (int)n) == 1;
}

static void check_zero(const unsigned char *buf, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        REQUIRE(buf[i] == 0);
}

static void check_ntru_encoding(const struct key *key)
{
    const struct profile *p = key->profile;
    size_t pub, priv, len, sec;
    sizes(p, &pub, &priv, &len, &sec);
    unsigned char *pk = malloc(pub), *sk = malloc(priv), *ct = malloc(len);
    unsigned char *ss = malloc(sec);
    struct fault f = {0, INT32_MAX};
    REQUIRE(pk && sk && ct && ss && pub == len && priv >= 2 * pub);
    for (unsigned value = 3456; value <= 3457; ++value) {
        memcpy(pk, key->public_key, pub);
        pk[0] = (unsigned char)value;
        pk[1] = (pk[1] & 0xf0) | (value >> 8);
        REQUIRE(public_encoding(p, pk, pub) == (value < 3457));
        memset(ct, 0xaa, len);
        memset(ss, 0xaa, sec);
        REQUIRE((p->encapsulate(ct, ss, pk, inject, &f) == 0) == (value < 3457));
    }
    check_zero(ct, len);
    check_zero(ss, sec);
    REQUIRE(!p->encapsulate(ct, ss, key->public_key, inject, &f));
    for (size_t i = 0; i < 2; ++i) {
        memcpy(sk, key->private_key, priv);
        sk[(i + 1) * pub - 1] = 0xff;
        memset(ss, 0xaa, sec);
        REQUIRE(p->decapsulate(ss, ct, sk) != 0);
        check_zero(ss, sec);
    }
    ct[len - 1] = 0xff;
    memset(ss, 0xaa, sec);
    REQUIRE(p->decapsulate(ss, ct, key->private_key) != 0);
    check_zero(ss, sec);
    cleanse(sk, priv);
    free(sk);
    free(pk);
    free(ct);
    free(ss);
    printf("[TC-047][PASS] profile=%s canonical-boundary and cleared outputs\n", p->name);
}

static int check_entropy(const struct profile *p)
{
    const unsigned char msg[] = "recovery";
    size_t pub, priv, len, sec;
    sizes(p, &pub, &priv, &len, &sec);
    unsigned char *pk = malloc(pub), *sk = malloc(priv), *out = malloc(len);
    unsigned char *ss = malloc(sec + 1), *other = malloc(sec + 1);
    REQUIRE(pk && sk && out && ss && other);
    int key_calls = p->kind == KEM || !strncmp(p->name, "AIMer", 5) ? 2 : 1;
    for (int j = 1; j <= key_calls; ++j) {
        struct fault f = {0, j};
        memset(pk, 0xaa, pub);
        memset(sk, 0xaa, priv);
        REQUIRE(p->keypair(pk, sk, inject, &f) != 0 && f.calls >= j);
        check_zero(pk, pub);
        check_zero(sk, priv);
        f = (struct fault){0, INT32_MAX};
        REQUIRE(!p->keypair(pk, sk, inject, &f));
    }
    struct fault f = {0, 1};
    memset(out, 0xaa, len);
    memset(ss, 0xaa, sec);
    size_t n = len;
    if (p->kind == SIGNATURE)
        REQUIRE(p->sign(out, &n, msg, sizeof(msg), sk, inject, &f) != 0 && n == 0);
    else
        REQUIRE(p->encapsulate(out, ss, pk, inject, &f) != 0);
    REQUIRE(f.calls == 1);
    check_zero(out, len);
    check_zero(ss, sec);
    f = (struct fault){0, INT32_MAX};
    n = len;
    if (p->kind == SIGNATURE) {
        REQUIRE(!p->sign(out, &n, msg, sizeof(msg), sk, inject, &f));
        REQUIRE(!p->verify(out, n, msg, sizeof(msg), pk));
    } else {
        REQUIRE(!p->encapsulate(out, ss, pk, inject, &f));
        REQUIRE(!p->decapsulate(other, out, sk) && !CRYPTO_memcmp(other, ss, sec));
    }
    REQUIRE(f.calls == 1);
    /* TC-051. Flip one bit at reproducible positions in a valid output. */
    unsigned state = 109;
    for (int i = 0; i < 16; ++i) {
        state = state * 1664525u + 1013904223u;
        size_t pos = state % n;
        unsigned char bit = (unsigned char)(1u << (state >> 29));
        out[pos] ^= bit;
        if (p->kind == SIGNATURE)
            REQUIRE(p->verify(out, n, msg, sizeof(msg), pk) != 0);
        else
            REQUIRE(p->decapsulate(other, out, sk) != 0 || CRYPTO_memcmp(other, ss, sec));
        out[pos] ^= bit;
    }
    printf("[TC-051][PASS] profile=%s seed=109 mutations=16\n", p->name);
    cleanse(sk, priv);
    cleanse(ss, sec);
    cleanse(other, sec);
    free(ss);
    free(other);
    free(pk);
    free(sk);
    free(out);
    return key_calls + 1;
}

int main(int argc, char **argv)
{
    REQUIRE(kpqc_ready());
    REQUIRE(argc == 2 && OSSL_PROVIDER_set_default_search_path(NULL, argv[1]));
    OSSL_PROVIDER *def = OSSL_PROVIDER_load(NULL, "default");
    OSSL_PROVIDER *mod = OSSL_PROVIDER_load(NULL, "autobricks-kpqc");
    REQUIRE(def && mod);
    struct provider_context provider = {.get_entropy = provide, .cleanup_entropy = release};
    for (size_t i = 0; i < sizeof(profiles) / sizeof(*profiles); ++i) {
        alarm(20);
        const struct profile *p = profiles[i];
        printf("[TC-018/028/021][START] %s\n", p->name);
        fflush(stdout);
        int faults = check_entropy(p);
        struct generation_context gen = {&provider, p};
        struct key *a = generate(&gen, NULL, NULL), *b = generate(&gen, NULL, NULL);
        REQUIRE(a && b);
        REQUIRE(key_validate(a, EVP_PKEY_KEYPAIR, OSSL_KEYMGMT_VALIDATE_FULL_CHECK));
        REQUIRE(key_validate(b, EVP_PKEY_KEYPAIR, OSSL_KEYMGMT_VALIDATE_FULL_CHECK));
        struct key mixed = *a;
        mixed.public_key = b->public_key;
        REQUIRE(!key_validate(&mixed, EVP_PKEY_KEYPAIR, OSSL_KEYMGMT_VALIDATE_FULL_CHECK));
        for (int j = 1; j <= (p->kind == SIGNATURE ? 1 : 3); ++j) {
            fail_at = j;
            REQUIRE(!key_validate(a, EVP_PKEY_KEYPAIR, OSSL_KEYMGMT_VALIDATE_FULL_CHECK));
            REQUIRE(!fail_at);
        }
        REQUIRE(key_validate(a, EVP_PKEY_KEYPAIR, OSSL_KEYMGMT_VALIDATE_FULL_CHECK));
        check_imports(a, b);
        if (!strncmp(p->name, "NTRUplus", 8))
            check_ntru_encoding(a);
        for (int j = 1; j <= 3; ++j) {
            fail_at = j;
            REQUIRE(!generate(&gen, NULL, NULL) && !fail_at);
            struct key *retry = generate(&gen, NULL, NULL);
            REQUIRE(retry);
            free_key(retry);
        }
        fail_at = 1;
        REQUIRE(!new_operation(&provider, NULL) && !fail_at);
        void *op = new_operation(&provider, NULL);
        REQUIRE(op && operation_init(op, a, NULL));
        free_operation(op);
        check_key_release(a);
        free_key(b);
        printf("[TC-021][PASS] profile=%s entropy_faults=%d allocations=%d recovery=yes\n",
               p->name, faults, p->kind == SIGNATURE ? 6 : 8);
        printf("[TC-018/028][PASS] profile=%s imports=PASS pairs=2 mixed=REJECTED\n", p->name);
    }
    alarm(0);
    OSSL_PROVIDER_unload(mod);
    OSSL_PROVIDER_unload(def);
    return 0;
}
