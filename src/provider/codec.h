/* Private implementation of the dispatcher. Only OSSL_provider_init is exported. */
#define PROFILE_PTR(F, P, L, B, O) &profile_##F##_##P,
static const struct profile *const registered[] = {KPQC_PROFILES(PROFILE_PTR)};
#define PROFILE_COUNT (sizeof(registered) / sizeof(*registered))

static int register_profiles(const OSSL_CORE_HANDLE *handle,
                             OSSL_FUNC_core_obj_create_fn *create,
                             OSSL_FUNC_core_obj_add_sigid_fn *sigid)
{
    for (size_t i = 0; i < PROFILE_COUNT; i++) {
        const struct profile *p = registered[i];
        if (!create(handle, p->oid, p->name, p->name))
            return 0;
        int nid = OBJ_txt2nid(p->oid);
        if (nid == NID_undef || nid != OBJ_sn2nid(p->name))
            return 0;
        if (p->kind != SIGNATURE)
            continue;
        const char *signature_name = p->name;
        char distinct[64];
        if (strcmp(p->signature_oid, p->oid)) {
            int n = snprintf(distinct, sizeof(distinct), "%s-SIG-1.2.1", p->name);
            if (n < 0 || (size_t)n >= sizeof(distinct) ||
                !create(handle, p->signature_oid, distinct, distinct) ||
                OBJ_txt2nid(p->signature_oid) == NID_undef ||
                OBJ_txt2nid(p->signature_oid) != OBJ_sn2nid(distinct))
                return 0;
            signature_name = distinct;
        }
        if (!sigid(handle, signature_name, "", p->name))
            return 0;
    }
    return 1;
}

static int match_key(const void *left, const void *right, int selection)
{
    const struct key *a = left, *b = right;
    /* OpenSSL 3.0 requests KEYPAIR for X509_check_private_key even though
     * the certificate contains only the public component. */
    if (a && b && (selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) &&
        (!a->private_key || !b->private_key))
        selection &= ~OSSL_KEYMGMT_SELECT_PRIVATE_KEY;
    if (!a || !b || a->profile != b->profile || !key_has(a, selection) ||
        !key_has(b, selection))
        return 0;
    if ((selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) &&
        (a->public_length != b->public_length ||
         CRYPTO_memcmp(a->public_key, b->public_key, a->public_length)))
        return 0;
    if ((selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) &&
        (a->private_length != b->private_length ||
         CRYPTO_memcmp(a->private_key, b->private_key, a->private_length)))
        return 0;
    return 1;
}

static const OSSL_PARAM *signature_gettable(void *ctx, void *prov)
{
    (void)ctx;
    (void)prov;
    static const OSSL_PARAM params[] = {
        OSSL_PARAM_octet_string(OSSL_SIGNATURE_PARAM_ALGORITHM_ID, NULL, 0), OSSL_PARAM_END};
    return params;
}

static int set_identifier(X509_ALGOR *alg, const char *oid)
{
    return X509_ALGOR_set0(alg, OBJ_nid2obj(OBJ_txt2nid(oid)), V_ASN1_UNDEF, NULL);
}

static int signature_params(void *ctx, OSSL_PARAM params[])
{
    struct operation_context *op = ctx;
    OSSL_PARAM *id = OSSL_PARAM_locate(params, OSSL_SIGNATURE_PARAM_ALGORITHM_ID);
    if (!id)
        return 1;
    if (!op || !op->key || op->key->profile->kind != SIGNATURE)
        return 0;
    X509_ALGOR *alg = X509_ALGOR_new();
    unsigned char *der = NULL;
    int n = alg && set_identifier(alg, op->key->profile->signature_oid) ? i2d_X509_ALGOR(alg, &der) : 0;
    int ok = n > 0 && OSSL_PARAM_set_octet_string(id, der, (size_t)n);
    X509_ALGOR_free(alg);
    OPENSSL_free(der);
    return ok;
}

/* A plain ASN.1 template avoids recursively invoking the SPKI decoder. */
typedef struct {
    X509_ALGOR *algorithm;
    ASN1_BIT_STRING *bits;
} KPQC_SPKI;
ASN1_SEQUENCE(KPQC_SPKI) = {
    ASN1_SIMPLE(KPQC_SPKI, algorithm, X509_ALGOR),
    ASN1_SIMPLE(KPQC_SPKI, bits, ASN1_BIT_STRING)
} ASN1_SEQUENCE_END(KPQC_SPKI)
IMPLEMENT_ASN1_FUNCTIONS(KPQC_SPKI)
static int encode_public(const struct key *key, unsigned char **der)
{
    KPQC_SPKI *pub = KPQC_SPKI_new();
    int n = 0;
    if (pub && set_identifier(pub->algorithm, key->profile->oid) &&
        ASN1_BIT_STRING_set(pub->bits, key->public_key, (int)key->public_length)) {
        pub->bits->flags &= ~(ASN1_STRING_FLAG_BITS_LEFT | 7);
        pub->bits->flags |= ASN1_STRING_FLAG_BITS_LEFT;
        n = i2d_KPQC_SPKI(pub, der);
    }
    KPQC_SPKI_free(pub);
    return n;
}

struct codec {
    struct provider_context *provider;
    const struct profile *profile;
    int encrypted;
};

static void *encoder_new(void *provider)
{
    struct codec *ctx = calloc(1, sizeof(*ctx));
    if (ctx)
        ctx->provider = provider;
    return ctx;
}

static const OSSL_PARAM *encoder_settable(void *prov)
{
    (void)prov;
    static const OSSL_PARAM options[] = {
        OSSL_PARAM_utf8_string(OSSL_ENCODER_PARAM_CIPHER, NULL, 0), OSSL_PARAM_END};
    return options;
}

static int encoder_set(void *vctx, const OSSL_PARAM params[])
{
    struct codec *ctx = vctx;
    const OSSL_PARAM *param = OSSL_PARAM_locate_const(params, OSSL_ENCODER_PARAM_CIPHER);
    if (!param)
        return 1;
    ctx->encrypted = 0;
    const char *name = NULL;
    if (!OSSL_PARAM_get_utf8_string_ptr(param, &name) || !name ||
        EVP_get_cipherbyname(name) != EVP_aes_256_cbc())
        return 0;
    ctx->encrypted = 1;
    return 1;
}

/* The inner, profile-specific octets are public || private || checksum.
 * The checksum detects damage before using the private bytes. It does not
 * authenticate a file supplied by a third party. */
static int key_checksum(const struct profile *p, const unsigned char *bytes, size_t n,
                        unsigned char *out)
{
    EVP_MD_CTX *md = EVP_MD_CTX_new();
    unsigned len = 0;
    int ok = md && EVP_DigestInit_ex(md, EVP_sha256(), NULL) == 1 &&
             EVP_DigestUpdate(md, p->oid, strlen(p->oid)) == 1 &&
             EVP_DigestUpdate(md, bytes, n) == 1 && EVP_DigestFinal_ex(md, out, &len) == 1 &&
             len == 32;
    EVP_MD_CTX_free(md);
    return ok;
}

static int encode_private(const struct key *key, unsigned char **der,
                          OSSL_PASSPHRASE_CALLBACK *cb, void *arg)
{
    char pass[1024] = {0};
    size_t used = 0, n = key->public_length + key->private_length;
    unsigned char *payload = NULL;
    PKCS8_PRIV_KEY_INFO *info = NULL;
    X509_SIG *wrapped = NULL;
    int len = 0;
    OSSL_PARAM params[] = {OSSL_PARAM_END};
    if (!cb || !cb(pass, sizeof(pass), &used, params, arg) || !used || used > sizeof(pass))
        goto done;
    payload = OPENSSL_malloc(n + 32);
    info = PKCS8_PRIV_KEY_INFO_new();
    if (!payload || !info)
        goto done;
    memcpy(payload, key->public_key, key->public_length);
    memcpy(payload + key->public_length, key->private_key, key->private_length);
    if (!key_checksum(key->profile, payload, n, payload + n) ||
        !PKCS8_pkey_set0(info, OBJ_nid2obj(OBJ_txt2nid(key->profile->oid)), 0, V_ASN1_UNDEF,
                         NULL, payload, (int)n + 32))
        goto done;
    payload = NULL;
    wrapped = PKCS8_encrypt(-1, EVP_aes_256_cbc(), pass, (int)used, NULL, 16, 600000, info);
    if (wrapped)
        len = i2d_X509_SIG(wrapped, der);
done:
    OPENSSL_cleanse(pass, sizeof(pass));
    OPENSSL_clear_free(payload, n + 32);
    PKCS8_PRIV_KEY_INFO_free(info);
    X509_SIG_free(wrapped);
    return len;
}

static int write_object(void *vctx, OSSL_CORE_BIO *out, const void *obj, int selection,
                        OSSL_PASSPHRASE_CALLBACK *cb, void *arg, int pem)
{
    struct codec *ctx = vctx;
    const struct key *key = obj;
    unsigned char *der = NULL;
    BIO *bio = NULL;
    int secret = selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY, ok = 0;
    if (!ctx || !key || !key->public_key || !out ||
        (secret && (!ctx->encrypted || !key->private_key)))
        return 0;
    int len = secret ? encode_private(key, &der, cb, arg) : encode_public(key, &der);
    if (len <= 0)
        goto done;
    const unsigned char *ptr = der;
    if (pem) {
        bio = BIO_new(BIO_s_mem());
        if (!bio || PEM_write_bio(bio, secret ? "ENCRYPTED PRIVATE KEY" : "PUBLIC KEY", "", der,
                                  len) <= 0)
            goto done;
        char *buffer = NULL;
        len = (int)BIO_get_mem_data(bio, &buffer);
        if (len <= 0)
            goto done;
        ptr = (unsigned char *)buffer;
    }
    size_t written = 0;
    ok = ctx->provider->write(out, ptr, (size_t)len, &written) && written == (size_t)len;
done:
    BIO_free(bio);
    OPENSSL_free(der);
    return ok;
}

static int public_selection(void *provider, int selection)
{
    (void)provider;
    return (selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) &&
           !(selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY);
}

static int private_selection(void *provider, int selection)
{
    (void)provider;
    return (selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) != 0;
}

#define ENCODER_TABLE(NAME, PEM, SELECT)                                                       \
    static int NAME##_write(void *ctx, OSSL_CORE_BIO *out, const void *obj,                    \
                            const OSSL_PARAM abstract[], int selection,                        \
                            OSSL_PASSPHRASE_CALLBACK *cb, void *arg)                           \
    {                                                                                          \
        return !abstract && SELECT(NULL, selection) &&                                         \
               write_object(ctx, out, obj, selection, cb, arg, PEM);                           \
    }                                                                                          \
    static const OSSL_DISPATCH NAME[] = {                                                      \
        {OSSL_FUNC_ENCODER_NEWCTX, (void (*)(void))encoder_new},                               \
        {OSSL_FUNC_ENCODER_FREECTX, (void (*)(void))free},                                     \
        {OSSL_FUNC_ENCODER_SETTABLE_CTX_PARAMS, (void (*)(void))encoder_settable},             \
        {OSSL_FUNC_ENCODER_SET_CTX_PARAMS, (void (*)(void))encoder_set},                       \
        {OSSL_FUNC_ENCODER_DOES_SELECTION, (void (*)(void))SELECT},                            \
        {OSSL_FUNC_ENCODER_ENCODE, (void (*)(void))NAME##_write},                              \
        {0, NULL}};
ENCODER_TABLE(pub_der, 0, public_selection)
ENCODER_TABLE(pub_pem, 1, public_selection)
ENCODER_TABLE(priv_der, 0, private_selection)
ENCODER_TABLE(priv_pem, 1, private_selection)

#define ENCODER_ENTRY(F, P, L, B, O)                                                           \
    {L ":" O, PROPERTIES ",output=der,structure=SubjectPublicKeyInfo", pub_der, NULL},         \
        {L ":" O, PROPERTIES ",output=pem,structure=SubjectPublicKeyInfo", pub_pem, NULL},     \
        {L ":" O, PROPERTIES ",output=der,structure=PrivateKeyInfo", priv_der, NULL},          \
        {L ":" O, PROPERTIES ",output=pem,structure=PrivateKeyInfo", priv_pem, NULL},          \
        {L ":" O, PROPERTIES ",output=der,structure=EncryptedPrivateKeyInfo", priv_der, NULL}, \
        {L ":" O, PROPERTIES ",output=pem,structure=EncryptedPrivateKeyInfo", priv_pem, NULL},
static const OSSL_ALGORITHM encoders[] = {KPQC_PROFILES(ENCODER_ENTRY){NULL, NULL, NULL, NULL}};

static int correct_algorithm(const X509_ALGOR *alg, const struct profile *p)
{
    const ASN1_OBJECT *obj = NULL;
    int type = 0;
    X509_ALGOR_get0(&obj, &type, NULL, alg);
    return type == V_ASN1_UNDEF && OBJ_obj2nid(obj) == OBJ_txt2nid(p->oid);
}

static int decode_public(struct key *key, const unsigned char *der, size_t n)
{
    const unsigned char *ptr = der;
    KPQC_SPKI *spki = d2i_KPQC_SPKI(NULL, &ptr, (long)n);
    int ok = 0;
    if (spki && ptr == der + n && correct_algorithm(spki->algorithm, key->profile) &&
        !(spki->bits->flags & 7)) {
        OSSL_PARAM params[] = {OSSL_PARAM_octet_string(OSSL_PKEY_PARAM_PUB_KEY,
                                                       spki->bits->data,
                                                       (size_t)spki->bits->length),
                               OSSL_PARAM_END};
        unsigned char *canonical = NULL;
        ok = key_import(key, OSSL_KEYMGMT_SELECT_PUBLIC_KEY, params) &&
             encode_public(key, &canonical) == (int)n && !memcmp(der, canonical, n);
        OPENSSL_free(canonical);
    }
    KPQC_SPKI_free(spki);
    return ok;
}

/* OpenSSL's base/default decoders remove PEM armor and PBES2 before
 * dispatching the inner PrivateKeyInfo. Import trusted backups only. */
static int decode_private(struct key *key, const unsigned char *der, size_t n)
{
    const unsigned char *ptr = der, *bytes = NULL;
    const X509_ALGOR *alg = NULL;
    const struct profile *p = key->profile;
    size_t a = p->public_key_bytes(), b = p->private_key_bytes();
    unsigned char checksum[32] = {0}, *canonical = NULL;
    PKCS8_PRIV_KEY_INFO *info = d2i_PKCS8_PRIV_KEY_INFO(NULL, &ptr, (long)n);
    int len = 0, ok = 0, encoded = 0;
    if (!info || ptr != der + n || sk_X509_ATTRIBUTE_num(PKCS8_pkey_get0_attrs(info)) > 0 ||
        !PKCS8_pkey_get0(NULL, &bytes, &len, &alg, info) || !correct_algorithm(alg, p) ||
        len != (int)(a + b + 32) || !public_encoding(p, bytes, a) ||
        !key_checksum(p, bytes, a + b, checksum) || CRYPTO_memcmp(checksum, bytes + a + b, 32))
        goto done;
    encoded = i2d_PKCS8_PRIV_KEY_INFO(info, &canonical);
    if (encoded != (int)n || CRYPTO_memcmp(der, canonical, n))
        goto done;
    key->public_length = a;
    key->private_length = b;
    key->public_key = malloc(a);
    key->private_key = malloc(b);
    if (!key->public_key || !key->private_key)
        goto done;
    memcpy(key->public_key, bytes, a);
    memcpy(key->private_key, bytes + a, b);
    ok = key_validate(key, OSSL_KEYMGMT_SELECT_KEYPAIR, OSSL_KEYMGMT_VALIDATE_FULL_CHECK);
done:
    OPENSSL_cleanse(checksum, sizeof(checksum));
    OPENSSL_clear_free(canonical, encoded > 0 ? (size_t)encoded : 0);
    PKCS8_PRIV_KEY_INFO_free(info);
    return ok;
}

static void *load_key(const void *reference, size_t size)
{
    if (!reference || size != sizeof(struct key *))
        return NULL;
    struct key **slot = (struct key **)reference;
    struct key *key = *slot;
    *slot = NULL;
    return key;
}

static int decode_key(void *vctx, OSSL_CORE_BIO *in, int selection, OSSL_CALLBACK *cb,
                      void *arg, OSSL_PASSPHRASE_CALLBACK *pass, void *passarg)
{
    (void)pass;
    (void)passarg;
    struct codec *ctx = vctx;
    unsigned char der[8192];
    size_t n = 0, got = 0;
    int ok = 1;
    struct key *key = new_key(ctx->provider, ctx->profile);
    if (!key)
        return 0;
    while (n < sizeof(der) && ctx->provider->read(in, der + n, sizeof(der) - n, &got) && got)
        n += got;
    /* A non-match lets the core try another algorithm. */
    if (n && n < sizeof(der) &&
        (((!selection || public_selection(NULL, selection)) && decode_public(key, der, n)) ||
         ((!selection || private_selection(NULL, selection)) && decode_private(key, der, n)))) {
        int type = OSSL_OBJECT_PKEY;
        OSSL_PARAM params[] = {
            OSSL_PARAM_int(OSSL_OBJECT_PARAM_TYPE, &type),
            OSSL_PARAM_construct_utf8_string(OSSL_OBJECT_PARAM_DATA_TYPE,
                                             (char *)ctx->profile->name, 0),
            OSSL_PARAM_octet_string(OSSL_OBJECT_PARAM_REFERENCE, &key, sizeof(key)),
            OSSL_PARAM_END};
        ok = cb(params, arg);
    }
    OPENSSL_cleanse(der, n);
    free_key(key);
    return ok;
}

#define DECODER_TABLE(F, P, L, B, O)                                                           \
    static void *decoder_##F##_##P(void *provider)                                             \
    {                                                                                          \
        struct codec *ctx = encoder_new(provider);                                             \
        if (ctx)                                                                               \
            ctx->profile = &profile_##F##_##P;                                                 \
        return ctx;                                                                            \
    }                                                                                          \
    static const OSSL_DISPATCH decode_##F##_##P[] = {                                          \
        {OSSL_FUNC_DECODER_NEWCTX, (void (*)(void))decoder_##F##_##P},                         \
        {OSSL_FUNC_DECODER_FREECTX, (void (*)(void))free},                                     \
        {OSSL_FUNC_DECODER_DECODE, (void (*)(void))decode_key},                                \
        {0, NULL}};
KPQC_PROFILES(DECODER_TABLE)
#define DECODER_ENTRY(F, P, L, B, O)                                                           \
    {L ":" O, PROPERTIES ",input=der,structure=SubjectPublicKeyInfo", decode_##F##_##P, NULL}, \
        {L ":" O, PROPERTIES ",input=der,structure=PrivateKeyInfo", decode_##F##_##P, NULL},
static const OSSL_ALGORITHM decoders[] = {KPQC_PROFILES(DECODER_ENTRY){NULL, NULL, NULL, NULL}};
