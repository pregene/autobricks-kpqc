/* Test-only translation units exercise the actual dispatcher callbacks.
 * The linker resolves the adapters from Cargo's profile-specific objects. */
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/provider.h>
#include <openssl/rand.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#ifdef TEST_ALLOCATIONS
static int fail_at;
static void *fixture_alloc(size_t n, size_t size)
{
    if (fail_at && --fail_at == 0)
        return NULL;
    return calloc(n, size);
}
static void fixture_free(void *ptr);
#define free(ptr) fixture_free(ptr)
#define malloc(n) fixture_alloc(1, n)
#define calloc(n, size) fixture_alloc(n, size)
#endif
#define KPQC_TEST_MTLS 0
#include "../provider/provider.c"
#undef KPQC_TEST_MTLS
#undef malloc
#undef calloc
#undef free
static const struct profile *const profiles[] = {
    &profile_aimer_128f, &profile_aimer_128s,   &profile_aimer_192f,   &profile_aimer_192s,
    &profile_aimer_256f, &profile_aimer_256s,   &profile_haetae_2,     &profile_haetae_3,
    &profile_haetae_5,   &profile_ntruplus_768, &profile_ntruplus_864, &profile_ntruplus_1152,
    &profile_smaug_t_1,  &profile_smaug_t_3,    &profile_smaug_t_5,    &profile_smaug_t_t};

#define REQUIRE(expr)                                                                          \
    do {                                                                                       \
        if (!(expr)) {                                                                         \
            fprintf(stderr, "FAIL file=%s line=%d check=%s\n", __FILE__, __LINE__, #expr);     \
            exit(EXIT_FAILURE);                                                                \
        }                                                                                      \
    } while (0)
