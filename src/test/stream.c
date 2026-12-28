/* TC-059. Compile the production callbacks with test-only allocation faults. */
#include <openssl/crypto.h>
static int fail_growth;
static void *grow(void *p, size_t old, size_t next)
{
    if (fail_growth)
        return NULL;
    return OPENSSL_clear_realloc(p, old, next);
}
#undef OPENSSL_clear_realloc
#define OPENSSL_clear_realloc(p, old, next) grow(p, old, next)
#include "fixture.h"

static size_t provide(const OSSL_CORE_HANDLE *handle, unsigned char **out, int bits,
                      size_t length, size_t maximum)
{
    (void)handle;
    (void)bits;
    (void)maximum;
    *out = OPENSSL_malloc(length);
    REQUIRE(*out && RAND_bytes(*out, (int)length) == 1);
    return length;
}

static void release(const OSSL_CORE_HANDLE *handle, unsigned char *p, size_t length)
{
    (void)handle;
    OPENSSL_clear_free(p, length);
}

static void exercise(struct provider_context *provider, const struct profile *profile)
{
    struct generation_context gen = {provider, profile};
    struct key *key = generate(&gen, NULL, NULL);
    struct operation_context *op = new_operation(provider, NULL);
    unsigned char data[65537];
    for (size_t i = 0; i < sizeof(data); ++i)
        data[i] = (unsigned char)i;
    REQUIRE(key && op && !update_message(op, data, 1));
    REQUIRE(operation_init(op, key, NULL));
    REQUIRE(update_message(op, NULL, 0) && !update_message(op, NULL, 1));
    size_t size = 0, n = 0;
    REQUIRE(finish_sign(op, NULL, &size, 0) && size > 1);
    unsigned char *sig = OPENSSL_malloc(size);
    REQUIRE(sig && finish_sign(op, sig, &n, size) && finish_verify(op, sig, n));

    REQUIRE(update_message(op, data, 1));
    REQUIRE(!update_message(op, data, SIZE_MAX));
    fail_growth = 1;
    REQUIRE(!update_message(op, data + 1, 32) && !duplicate_operation(op));
    fail_growth = 0;
    REQUIRE(op->length == 1 && op->message[0] == data[0]);
    for (size_t offset = 1; offset < sizeof(data); offset *= 2)
        REQUIRE(update_message(op, data + offset, offset == 65536 ? 1 : offset));
    REQUIRE(op->length == sizeof(data) && !memcmp(op->message, data, sizeof(data)));
    struct operation_context *copy = duplicate_operation(op);
    REQUIRE(copy && copy->message != op->message);
    REQUIRE(update_message(op, data, 1));
    REQUIRE(!finish_sign(copy, sig, &n, size - 1));
    REQUIRE(finish_sign(copy, sig, &n, size));
    REQUIRE(!finish_verify(op, sig, n) && verify_message(copy, sig, n, data, sizeof(data)));
    REQUIRE(operation_init(op, key, NULL));
    REQUIRE(!op->message && !op->length && !op->capacity);
    free_operation(op);
    REQUIRE(finish_verify(copy, sig, n));
    sig[0] ^= 1;
    REQUIRE(!finish_verify(copy, sig, n));
    for (int i = 0; i < 100; ++i) {
        REQUIRE(operation_init(copy, key, NULL));
        REQUIRE(update_message(copy, data, 4096));
        REQUIRE(update_message(copy, data + 4096, sizeof(data) - 4096));
        struct operation_context *tmp = duplicate_operation(copy);
        REQUIRE(tmp && tmp->length == sizeof(data));
        free_operation(tmp);
    }
    free_operation(copy);
    OPENSSL_free(sig);
    free_key(key);
    printf("[TC-059][PASS] profile=%s bytes=%zu cycles=100\n", profile->name, sizeof(data));
}

int main(void)
{
    REQUIRE(kpqc_ready());
    struct provider_context provider = {.get_entropy = provide, .cleanup_entropy = release};
    unsigned count = 0;
    for (size_t i = 0; i < sizeof(profiles) / sizeof(*profiles); ++i) {
        if (profiles[i]->kind == SIGNATURE) {
            exercise(&provider, profiles[i]);
            ++count;
        }
    }
    REQUIRE(count == 9);
    return 0;
}
