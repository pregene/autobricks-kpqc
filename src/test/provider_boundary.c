/* TC-045: run each load mode in a fresh process and library context. */
#include <openssl/core_names.h>
#include <openssl/core_dispatch.h>
#include <openssl/err.h>
#include <openssl/provider.h>
#include <openssl/ssl.h>
#include <stdio.h>
#include <string.h>
#include "provider/pqc.h"
#include "provider/compat.h"

#define STR1(v) #v
#define STR(v) STR1(v)
#define REQUIRE(x) do { if (!(x)) { \
    fprintf(stderr, "[TC-045][FAIL] line=%d check=%s\n", __LINE__, #x); \
    ERR_print_errors_fp(stderr); goto done; } } while (0)

static const struct {
    const char *name;
    unsigned int bits;
} expected[] = {
    {"AIMer-128f", 128}, {"AIMer-128s", 128},
    {"AIMer-192f", 192}, {"AIMer-192s", 192},
    {"AIMer-256f", 256}, {"AIMer-256s", 256},
    {"HAETAE-2", 128}, {"HAETAE-3", 192}, {"HAETAE-5", 256}
};

struct observed {
    unsigned int seen;
    int invalid;
};

static int capability(const OSSL_PARAM params[], void *arg)
{
    struct observed *o = arg;
    const char *name = NULL, *iana = NULL;
    unsigned int code = 0, bits = 0;
    int min = 0, max = 0, min_dtls = 0, max_dtls = 0;
    if (!OSSL_PARAM_get_utf8_string_ptr(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_NAME), &name) ||
        !OSSL_PARAM_get_utf8_string_ptr(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_IANA_NAME), &iana) ||
        !OSSL_PARAM_get_uint(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_CODE_POINT), &code) ||
        !OSSL_PARAM_get_uint(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_SECURITY_BITS), &bits) ||
        !OSSL_PARAM_get_int(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_MIN_TLS), &min) ||
        !OSSL_PARAM_get_int(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_MAX_TLS), &max) ||
        !OSSL_PARAM_get_int(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_MIN_DTLS), &min_dtls) ||
        !OSSL_PARAM_get_int(OSSL_PARAM_locate_const(params,
            OSSL_CAPABILITY_TLS_SIGALG_MAX_DTLS), &max_dtls) ||
        code < 0xfe40 || code > 0xfe48 || !name || !iana) {
        o->invalid = 1;
        return 0;
    }
    unsigned int i = code - 0xfe40, bit = 1u << i;
    if ((o->seen & bit) || strcmp(name, expected[i].name) ||
        strcmp(iana, expected[i].name) || bits != expected[i].bits ||
        min != TLS1_3_VERSION || max != TLS1_3_VERSION ||
        min_dtls != -1 || max_dtls != -1) {
        o->invalid = 1;
        return 0;
    }
    o->seen |= bit;
    return 1;
}

int main(int argc, char **argv)
{
    /* directory, runtime version, production|test, default|yes|config,
     * configuration path (only for config). */
    if (argc != 6 || (strcmp(argv[3], "production") && strcmp(argv[3], "test")) ||
        (strcmp(argv[4], "default") && strcmp(argv[4], "yes") &&
         strcmp(argv[4], "config")))
        return 2;
    int test = !strcmp(argv[3], "test"), opt_in = strcmp(argv[4], "default") != 0;
    int active = test && opt_in, status = 1;
    OSSL_LIB_CTX *libctx = OSSL_LIB_CTX_new();
    OSSL_PROVIDER *base = NULL, *kpqc = NULL;
#if OPENSSL_VERSION_MINOR < 5
    OSSL_PROVIDER *pqc = NULL;
#endif
    SSL_CTX *ssl = NULL;
    struct observed o = {0, 0};
    char *name = NULL, *version = NULL;
    OSSL_PARAM info[] = {
        OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_NAME, &name, 0),
        OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_VERSION, &version, 0),
        OSSL_PARAM_END
    };
    OSSL_PARAM options[] = {
        OSSL_PARAM_utf8_string("kpqc-test-mtls", "yes", 0), OSSL_PARAM_END
    };
    REQUIRE(!strcmp(OPENSSL_VERSION_STR, argv[2]) &&
            !strcmp(OpenSSL_version(OPENSSL_VERSION_STRING), argv[2]));
    REQUIRE(libctx && OSSL_PROVIDER_set_default_search_path(libctx, argv[1]));
    if (!strcmp(argv[4], "config"))
        REQUIRE(OSSL_LIB_CTX_load_config(libctx, argv[5]));
    base = OSSL_PROVIDER_load(libctx, "default");
#if OPENSSL_VERSION_MINOR < 5
    pqc = load_pqc(libctx);
    REQUIRE(pqc);
#endif
    kpqc = !strcmp(argv[4], "yes") ?
        OSSL_PROVIDER_load_ex(libctx, "autobricks-kpqc", options) :
        OSSL_PROVIDER_load(libctx, "autobricks-kpqc");
    REQUIRE(base && kpqc && OSSL_PROVIDER_get_params(kpqc, info) && name && version);
    REQUIRE(!strcmp(version, STR(AUTOBRICKS_KPQC_VERSION)) &&
            !strcmp(name, test ? "Autobricks KpqC [TEST ONLY]" : "Autobricks KpqC"));
    const OSSL_DISPATCH *dispatch = OSSL_PROVIDER_get0_dispatch(kpqc);
    int capability_slot = 0;
    REQUIRE(dispatch);
    for (; dispatch->function_id != 0; ++dispatch)
        if (dispatch->function_id == OSSL_FUNC_PROVIDER_GET_CAPABILITIES)
            ++capability_slot;
    REQUIRE(capability_slot == test);
    int result = OSSL_PROVIDER_get_capabilities(kpqc, "TLS-SIGALG", capability, &o);
    REQUIRE(!o.invalid && o.seen == (active ? 0x1ffu : 0u) && (!active || result == 1));
    ERR_clear_error();
    ssl = SSL_CTX_new_ex(libctx, NULL, TLS_method());
    REQUIRE(ssl && SSL_CTX_set_min_proto_version(ssl, TLS1_3_VERSION) &&
            SSL_CTX_set_max_proto_version(ssl, TLS1_3_VERSION));
    REQUIRE(SSL_CTX_set1_sigalgs_list(ssl, "mldsa44") == 1);
    REQUIRE(SSL_CTX_set1_groups_list(ssl, "X25519MLKEM768") == 1);
    for (size_t i = 0; i < sizeof(expected) / sizeof(*expected); ++i) {
        ERR_clear_error();
        int accepted = SSL_CTX_set1_sigalgs_list(ssl, expected[i].name);
        REQUIRE((accepted == 1) == active);
    }
    puts(active ? "[TC-045][PASS] nine test TLS schemes" :
                  "[TC-045][PASS] zero test TLS schemes; ML-DSA and hybrid group available");
    status = 0;
done:
    SSL_CTX_free(ssl);
    OSSL_PROVIDER_unload(kpqc);
#if OPENSSL_VERSION_MINOR < 5
    OSSL_PROVIDER_unload(pqc);
#endif
    OSSL_PROVIDER_unload(base);
    OSSL_LIB_CTX_free(libctx);
    return status;
}
