#include "evp_fixture.h"
#include <pthread.h>

static const char *names[] = {"AIMer-128f", "AIMer-128s",   "AIMer-192f",   "AIMer-192s",
                              "AIMer-256f", "AIMer-256s",   "HAETAE-2",     "HAETAE-3",
                              "HAETAE-5",   "NTRUplus-768", "NTRUplus-864", "NTRUplus-1152",
                              "SMAUG-T-1",  "SMAUG-T-3",    "SMAUG-T-5",    "SMAUG-T-T"};
struct item {
    EVP_PKEY *key, *pub;
    unsigned char *sig;
    size_t len;
};
static struct state provider;
static struct item keys[16];
static pthread_barrier_t start;
struct job {
    int index, stride, mixed, completed;
};

static int agree(const struct item *item)
{
    EVP_PKEY_CTX *enc = EVP_PKEY_CTX_new_from_pkey(provider.ctx, item->pub, PROP);
    EVP_PKEY_CTX *dec = EVP_PKEY_CTX_new_from_pkey(provider.ctx, item->key, PROP);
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

static void *worker(void *arg)
{
    struct job *job = arg;
    int r = pthread_barrier_wait(&start);
    if (r && r != PTHREAD_BARRIER_SERIAL_THREAD)
        return NULL;
    int count = job->mixed ? (16 + job->stride - 1) / job->stride : 1;
    for (int i = 0; i < count; i++) {
        int index = job->mixed ? (job->index + i * job->stride) % 16 : 0;
        const struct item *key = &keys[index];
        int ok = key->sig
                     ? verify_transcript(provider.ctx, key->pub, msg, key->sig, key->len) == 1
                     : agree(key);
        if (!ok)
            return NULL;
        job->completed++;
    }
    return job;
}

int main(int argc, char **argv)
{
    alarm(120);
    if (argc != 2 || !load(&provider, argv[1]))
        return 1;
    for (int i = 0; i < 16; i++) {
        struct item *key = &keys[i];
        key->key = keygen(provider.ctx, names[i]);
        size_t n = 0;
        unsigned char *pub = key->key ? export_pub(key->key, &n) : NULL;
        key->pub = pub ? import_pub(provider.ctx, names[i], pub, n) : NULL;
        OPENSSL_free(pub);
        if (!key->pub)
            return 1;
        if (i < 9 && !(key->sig = sign_transcript(provider.ctx, key->key, msg, &key->len)))
            return 1;
    }
    for (int n = 2; n <= 32; n *= 2)
        for (int mixed = 0; mixed <= 1; mixed++) {
            pthread_t threads[32];
            struct job jobs[32];
            int completed = 0;
            if (pthread_barrier_init(&start, NULL, n))
                return 1;
            for (int i = 0; i < n; i++) {
                jobs[i] = (struct job){i, n, mixed, 0};
                if (pthread_create(&threads[i], NULL, worker, &jobs[i]))
                    return 1;
            }
            for (int i = 0; i < n; i++) {
                void *result;
                if (pthread_join(threads[i], &result) || result != &jobs[i])
                    return 1;
                completed += jobs[i].completed;
            }
            if (pthread_barrier_destroy(&start) || completed != (mixed && n < 16 ? 16 : n))
                return 1;
            printf("[TC-030][PASS] threads=%d workload=%s completed=%d\n", n,
                   mixed ? "mixed" : "shared", completed);
        }
    for (int i = 0; i < 16; i++) {
        OPENSSL_free(keys[i].sig);
        EVP_PKEY_free(keys[i].pub);
        EVP_PKEY_free(keys[i].key);
    }
    unload(&provider);
    return 0;
}
