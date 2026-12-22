/* TC-055. Sample a single glibc process only after complete EVP rounds. */
#include "evp_fixture.h"
#include "../provider/profiles.h"
#include <malloc.h>

#define SIGNER(F, P, NAME, BITS, OID) { NAME, 1 },
#define KEM(F, P, NAME, BITS, OID) { NAME, 0 },
static const struct {
    const char *name;
    int signing;
} profiles[] = {KPQC_SIGNATURES(SIGNER) KPQC_KEMS(KEM)};

static int round_trip(OSSL_LIB_CTX *ctx, const char *name, int signing)
{
    size_t len = 0;
    EVP_PKEY *key = keygen(ctx, name);
    unsigned char *raw = key ? export_pub(key, &len) : NULL;
    EVP_PKEY *pub = raw ? import_pub(ctx, name, raw, len) : NULL;
    OPENSSL_free(raw);
    int ok = 0;
    if (pub && signing) {
        size_t n = 0;
        unsigned char *sig = sign_transcript(ctx, key, msg, &n);
        ok = sig && verify_transcript(ctx, pub, msg, sig, n) == 1;
        OPENSSL_free(sig);
    } else if (pub) {
        ok = kem_agreement(ctx, pub, key);
    }
    EVP_PKEY_free(pub);
    EVP_PKEY_free(key);
    return ok;
}

static int sample(int round, size_t *live)
{
    FILE *file = fopen("/proc/self/smaps_rollup", "r");
    if (!file)
        return 0;
    char line[256];
    size_t rss = 0, pss = 0;
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "Rss: %zu kB", &rss) == 1)
            continue;
        if (sscanf(line, "Pss: %zu kB", &pss) == 1)
            break;
    }
    fclose(file);
    if (!rss || !pss)
        return 0;
    struct mallinfo2 heap = mallinfo2();
    *live = heap.uordblks + heap.hblkhd;
    printf("[TC-055][SAMPLE] round=%d rss_kib=%zu pss_kib=%zu "
           "heap_used_bytes=%zu heap_arena_bytes=%zu mmap_bytes=%zu\n",
           round, rss, pss, heap.uordblks, heap.arena, heap.hblkhd);
    return 1;
}

int main(int argc, char **argv)
{
    enum { WARMUP = 10, BATCH = 10, BATCHES = 10 };
    const size_t count = sizeof(profiles) / sizeof(*profiles);
    struct state state;
    /* Keep stdout buffer allocation out of the first measured interval. */
    if (setvbuf(stdout, NULL, _IONBF, 0) != 0)
        return EXIT_FAILURE;
    if (argc != 2 || count != 16 || !load(&state, argv[1]))
        return EXIT_FAILURE;
    size_t previous = 0;
    int rising = 0, result = EXIT_FAILURE;
    for (int i = 1; i <= WARMUP + BATCH * BATCHES; ++i) {
        for (size_t j = 0; j < count; ++j) {
            if (!round_trip(state.ctx, profiles[j].name, profiles[j].signing)) {
                fprintf(stderr, "[TC-055][FAIL] round=%d profile=%s\n", i, profiles[j].name);
                goto done;
            }
        }
        if (i < WARMUP || (i - WARMUP) % BATCH)
            continue;
        size_t live;
        if (!sample(i - WARMUP, &live)) {
            fprintf(stderr, "[TC-055][FAIL] unavailable smaps_rollup\n");
            goto done;
        }
        if (i > WARMUP)
            rising = live > previous ? rising + 1 : 0;
        if (rising == BATCHES / 2) {
            fprintf(stderr, "[TC-055][FAIL] five consecutive heap increases\n");
            goto done;
        }
        previous = live;
    }
    printf("[TC-055][PASS] profiles=%zu warmup=%d rounds=%d samples=%d\n",
           count, WARMUP, BATCH * BATCHES, BATCHES + 1);
    result = EXIT_SUCCESS;
done:
    unload(&state);
    return result;
}
