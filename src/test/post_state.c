/* TC-061: internal callback unit test, separate from the OpenSSL load test. */
#include "fixture.h"

static size_t requests;

static size_t provide(const OSSL_CORE_HANDLE *handle, unsigned char **out, int bits,
                      size_t length, size_t maximum)
{
    (void)handle;
    (void)bits;
    (void)maximum;
    requests++;
    *out = OPENSSL_malloc(length);
    REQUIRE(*out && RAND_bytes(*out, (int)length) == 1);
    return length;
}

static void release(const OSSL_CORE_HANDLE *handle, unsigned char *data, size_t n)
{
    (void)handle;
    OPENSSL_clear_free(data, n);
}

int main(int argc, char **argv)
{
    REQUIRE(argc == 2);
    int allowed = strcmp(argv[1], "allow") == 0;
    struct provider_context provider = {.get_entropy = provide, .cleanup_entropy = release};
    struct generation_context generation = {&provider, profiles[0]};
    int cache;
    REQUIRE(post_state == UNINITIALIZED);
    REQUIRE(!query(&provider, OSSL_OP_KEYMGMT, &cache));
    REQUIRE(!generate(&generation, NULL, NULL) && !requests);
    for (int i = 0; i < 2; i++) {
        REQUIRE(kpqc_ready() == allowed);
        REQUIRE(post_state == (allowed ? RUNNING : POST_ERROR));
        REQUIRE((query(&provider, OSSL_OP_KEYMGMT, &cache) != NULL) == allowed);
        struct key *key = generate(&generation, NULL, NULL);
        REQUIRE((key != NULL) == allowed && (requests != 0) == allowed);
        free_key(key);
    }
    return 0;
}
