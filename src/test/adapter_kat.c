#include "fixture.h"
#include "rng.h"

/* HAETAE encodes a context in the signed input but omits it from the response. */
struct context_api {
    int (*sign)(uint8_t *, size_t *, const uint8_t *, size_t, const uint8_t *, const uint8_t *,
                size_t, kpqc_entropy_callback, void *);
    int (*verify)(const uint8_t *, size_t, const uint8_t *, size_t, const uint8_t *,
                  const uint8_t *, size_t);
};
#define API(mode)                                                                              \
    extern int kpqc_haetae_##mode##_sign_context(uint8_t *, size_t *, const uint8_t *, size_t, \
                                                 const uint8_t *, const uint8_t *, size_t,     \
                                                 kpqc_entropy_callback, void *);               \
    extern int kpqc_haetae_##mode##_verify_context(const uint8_t *, size_t, const uint8_t *,   \
                                                   size_t, const uint8_t *, const uint8_t *,   \
                                                   size_t);                                    \
    static const struct context_api api##mode = {kpqc_haetae_##mode##_sign_context,            \
                                                 kpqc_haetae_##mode##_verify_context}
API(2);
API(3);
API(5);

static const char *profile_name;
static int index_no;
static char *line;
static size_t capacity;

static void check(int ok, const char *operation)
{
    if (!ok) {
        fprintf(stderr, "[TC-029][FAIL] profile=%s case=%d operation=%s\n", profile_name,
                index_no, operation);
        exit(1);
    }
}

static char *field(FILE *file, const char *label)
{
    do {
        check(getline(&line, &capacity, file) > 0, label);
        line[strcspn(line, "\r\n")] = 0;
    } while (!line[0] || line[0] == '#');
    size_t n = strlen(label);
    check(!strncmp(line, label, n) && !strncmp(line + n, " = ", 3), label);
    return line + n + 3;
}

static size_t number(FILE *file, const char *name)
{
    char *end, *start = field(file, name);
    unsigned long n = strtoul(start, &end, 10);
    check(end != start && !*end && n < 1048576, name);
    return n;
}

static uint8_t *bytes(FILE *file, const char *name, size_t n)
{
    uint8_t *out = malloc(n);
    size_t used;
    check(out && OPENSSL_hexstr2buf_ex(out, n, &used, field(file, name), 0) && used == n, name);
    return out;
}

static int replay(void *arg, uint8_t *out, size_t n)
{
    (void)arg;
    return randombytes(out, n) == 0;
}

static int saved(void *arg, uint8_t *out, size_t n)
{
    check(n == 32, "randomness");
    memcpy(out, arg, n);
    return 1;
}

static void run_case(FILE *file, const struct profile *p)
{
    size_t a, b, c, d;
    sizes(p, &a, &b, &c, &d);
    check(number(file, "count") == (size_t)index_no, "index");
    uint8_t *seed = bytes(file, "seed", 48);
    randombytes_init(seed, NULL, 256);
    size_t mlen = p->sign ? number(file, "mlen") : 0;
    uint8_t *msg = p->sign ? bytes(file, "msg", mlen) : NULL;
    uint8_t *pk = bytes(file, "pk", a), *sk = bytes(file, "sk", b);
    uint8_t *pub = malloc(a), *priv = malloc(b), *out = malloc(c);
    check(pub && priv && out && !p->keypair(pub, priv, replay, NULL) && !memcmp(pk, pub, a) &&
              !memcmp(sk, priv, b),
          "keygen");
    if (p->sign) {
        const struct context_api *api = p == &profile_haetae_2   ? &api2
                                        : p == &profile_haetae_3 ? &api3
                                        : p == &profile_haetae_5 ? &api5
                                                                 : NULL;
        size_t n = c;
        if (api) {
            uint8_t rnd[32], ctx[255], len;
            check(!randombytes(rnd, 32) && !randombytes(&len, 1) && !randombytes(ctx, len),
                  "context");
            check(number(file, "siglen") == c, "siglen");
            uint8_t *sig = bytes(file, "sig", c);
            check(!api->sign(out, &n, msg, mlen, sk, ctx, len, saved, rnd) && n == c &&
                      !memcmp(out, sig, c),
                  "sign");
            check(!api->verify(sig, c, msg, mlen, pk, ctx, len), "verify");
            free(sig);
        } else {
            check(number(file, "smlen") == mlen + c, "smlen");
            uint8_t *sm = bytes(file, "sm", mlen + c);
            check(!memcmp(sm, msg, mlen) && !p->sign(out, &n, msg, mlen, sk, replay, NULL) &&
                      n == c && !memcmp(out, sm + mlen, c),
                  "sign");
            check(!p->verify(sm + mlen, c, msg, mlen, pk), "verify");
            free(sm);
        }
    } else {
        uint8_t *ct = bytes(file, "ct", c), *ss = bytes(file, "ss", d), *secret = malloc(d);
        check(secret && !p->encapsulate(out, secret, pk, replay, NULL) && !memcmp(ct, out, c) &&
                  !memcmp(secret, ss, d),
              "encapsulate");
        memset(secret, 0, d);
        check(!p->decapsulate(secret, ct, sk) && !memcmp(secret, ss, d), "decapsulate");
        free(secret);
        free(ss);
        free(ct);
    }
    free(seed);
    free(msg);
    free(pk);
    cleanse(sk, b);
    free(sk);
    free(pub);
    cleanse(priv, b);
    free(priv);
    free(out);
}

int main(void)
{
    REQUIRE(kpqc_ready());
    FILE *inventory = fopen("vendor/vectors.txt", "r");
    REQUIRE(inventory);
    char name[64], path[256];
    int count;
    for (size_t i = 0; i < sizeof(profiles) / sizeof(*profiles); ++i) {
        const struct profile *p = profiles[i];
        profile_name = p->name;
        REQUIRE(fscanf(inventory, "%63s %d %*64s %255s", name, &count, path) == 3 &&
                !strcmp(name, p->name) && count == 100);
        FILE *file = fopen(path, "r");
        REQUIRE(file);
        printf("[TC-029][START] profile=%s\n", name);
        fflush(stdout);
        for (index_no = 0; index_no < count; index_no++)
            run_case(file, p);
        int ch;
        while ((ch = fgetc(file)) != EOF)
            check(ch == '\r' || ch == '\n', "extra-data");
        REQUIRE(!ferror(file));
        fclose(file);
        printf("[TC-029][PASS] profile=%s cases=%d operations=%s\n", name, count,
               p->sign ? "keygen,sign,verify" : "keygen,encapsulate,decapsulate");
    }
    REQUIRE(fscanf(inventory, "%63s", name) == EOF && !ferror(inventory));
    fclose(inventory);
    free(line);
    return 0;
}
