/* Only the startup path supplies this deterministic byte stream. */
static int post_entropy(void *argument, uint8_t *out, size_t length)
{
    uint8_t *next = argument;
    while (length--)
        *out++ = (*next)++;
    return 1;
}

static int post_digest(const struct profile *p, const EVP_MD *sha256,
                       unsigned char digest[32])
{
    static const uint8_t message[] = "Autobricks KpqC POST";
    uint8_t next = 0;
    size_t pub, priv, result, secret;
    sizes(p, &pub, &priv, &result, &secret);
    size_t total = pub + priv + result + 2 * secret;
    uint8_t *buf = OPENSSL_zalloc(total);
    int ok = 0;
    if (!buf)
        return 0;
    uint8_t *sk = buf + pub, *out = sk + priv, *ss = out + result;
    if (p->keypair(buf, sk, post_entropy, &next) != 0)
        goto done;
    if (p->kind == SIGNATURE) {
        size_t n = result;
        if (p->sign(out, &n, message, sizeof(message) - 1, sk, post_entropy, &next) ||
            n > result || p->verify(out, n, message, sizeof(message) - 1, buf))
            goto done;
        total = pub + priv + n;
    } else if (p->encapsulate(out, ss, buf, post_entropy, &next) ||
               p->decapsulate(ss + secret, out, sk) ||
               CRYPTO_memcmp(ss, ss + secret, secret)) {
        goto done;
    }
    ok = EVP_Digest(buf, total, digest, NULL, sha256, NULL);
done:
    OPENSSL_clear_free(buf, pub + priv + result + 2 * secret);
    return ok;
}

static int post_profiles(const EVP_MD *sha256)
{
#define POST_PROFILE(F, P, LABEL, BITS, OID) &profile_##F##_##P,
    static const struct profile *const list[] = {KPQC_PROFILES(POST_PROFILE)};
#undef POST_PROFILE
    static const unsigned char expected[][32] = {
#include "post_answers.inc"
    };
    _Static_assert(sizeof(list) / sizeof(*list) == sizeof(expected) / 32,
                   "Every profile needs a POST answer");
    for (size_t i = 0; i < sizeof(list) / sizeof(*list); i++) {
        unsigned char digest[32];
        if (!post_digest(list[i], sha256, digest) ||
            CRYPTO_memcmp(digest, expected[i], sizeof(digest)))
            return 0;
    }
    return 1;
}

extern int kpqc_image_valid(const EVP_MD *sha256);
static CRYPTO_ONCE post_once = CRYPTO_ONCE_STATIC_INIT;
static enum { UNINITIALIZED, SELF_TESTING, RUNNING, POST_ERROR } post_state;

static void run_post(void)
{
    post_state = SELF_TESTING;
    OSSL_LIB_CTX *ctx = OSSL_LIB_CTX_new();
    EVP_MD *sha256 = ctx ? EVP_MD_fetch(ctx, "SHA256", "provider=default") : NULL;
    int ok = sha256 && kpqc_image_valid(sha256) && post_profiles(sha256);
    EVP_MD_free(sha256);
    OSSL_LIB_CTX_free(ctx);
    post_state = ok ? RUNNING : POST_ERROR;
}

/* Both final images use the same once barrier. No operation can see an
 * intermediate result, and failure is terminal for the loaded image. */
int kpqc_ready(void)
{
    return CRYPTO_THREAD_run_once(&post_once, run_post) && post_state == RUNNING;
}
