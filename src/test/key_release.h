/* TC-054. Observe only the selected live allocation in the single-threaded
 * dispatcher fixture. Never read freed storage or print key material. */
static unsigned char *watched_key;
static size_t watched_length;
static unsigned releases;

static void watch_key(unsigned char *bytes, size_t length)
{
    REQUIRE(!watched_key && bytes && length);
    unsigned char any = 0;
    for (size_t i = 0; i < length; ++i)
        any |= bytes[i];
    REQUIRE(any != 0);
    watched_key = bytes;
    watched_length = length;
}

static void fixture_free(void *ptr)
{
    if (ptr && ptr == watched_key) {
        const volatile unsigned char *bytes = ptr;
        unsigned char residue = 0;
        for (size_t i = 0; i < watched_length; ++i)
            residue |= bytes[i];
        REQUIRE(residue == 0);
        watched_key = NULL;
        ++releases;
    }
    free(ptr);
}

static void check_release(struct key *key)
{
    size_t n = key->profile->private_key_bytes();
    REQUIRE(key->private_length == n);
    watch_key(key->private_key, n);
    free_key(key);
    REQUIRE(!watched_key);
}

static int fail_after_write(uint8_t *pub, uint8_t *priv,
                            kpqc_entropy_callback callback, void *context)
{
    (void)pub;
    (void)callback;
    (void)context;
    memset(priv, 0xa5, watched_length);
    watch_key(priv, watched_length);
    return -1;
}

static int test_password(char *pass, size_t capacity, size_t *used,
                         const OSSL_PARAM params[], void *arg)
{
    (void)params;
    if (capacity < 32)
        return 0;
    memcpy(pass, arg, 32);
    *used = 32;
    return 1;
}

static void check_key_release(struct key *generated)
{
    const struct profile *p = generated->profile;
    releases = 0;
    unsigned char password[32], *wrapped = NULL, *der = NULL;
    REQUIRE(RAND_bytes(password, sizeof(password)) == 1);
    int len = encode_private(generated, &wrapped, test_password, password);
    REQUIRE(len > 0);
    const unsigned char *cursor = wrapped;
    X509_SIG *encrypted = d2i_X509_SIG(NULL, &cursor, len);
    REQUIRE(encrypted && cursor == wrapped + len);
    PKCS8_PRIV_KEY_INFO *info = PKCS8_decrypt(encrypted, (char *)password, 32);
    OPENSSL_cleanse(password, sizeof(password));
    X509_SIG_free(encrypted);
    OPENSSL_free(wrapped);
    REQUIRE(info);
    len = i2d_PKCS8_PRIV_KEY_INFO(info, &der);
    PKCS8_PRIV_KEY_INFO_free(info);
    REQUIRE(len > 0);

    for (int reject = 0; reject <= 1; ++reject) {
        struct key *copy = new_key(generated->provider, p);
        REQUIRE(copy);
        /* Fail the validation allocation after the two key buffers are filled. */
        fail_at = reject ? 3 : 0;
        int ok = decode_private(copy, der, (size_t)len);
        REQUIRE(ok == !reject && !fail_at && copy->private_key);
        REQUIRE(!CRYPTO_memcmp(copy->private_key, generated->private_key, p->private_key_bytes()));
        check_release(copy);
    }
    OPENSSL_clear_free(der, (size_t)len);
    check_release(generated);

    struct profile failing = *p;
    failing.keypair = fail_after_write;
    struct provider_context provider = {0};
    watched_length = p->private_key_bytes();
    struct generation_context gen = {&provider, &failing};
    REQUIRE(!generate(&gen, NULL, NULL) && !watched_key && releases == 4);
    printf("[TC-054][PASS] profile=%s generated restored rejected failed-generation\n", p->name);
}
