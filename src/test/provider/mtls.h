#include "compat.h"
/* Private-use TLS 1.3 schemes for the explicitly opted-in session tests.
 * Keep the wire values independent of the order of the profile inventory. */
#if !defined(KPQC_TEST_MTLS) || KPQC_TEST_MTLS != 1
#error "Test TLS capabilities require KPQC_TEST_MTLS=1"
#endif
static int capabilities(void *provider, const char *name, OSSL_CALLBACK *cb, void *arg)
{
    static const struct {
        const struct profile *profile;
        unsigned int code;
    } schemes[] = {
        { &profile_aimer_128f, 0xfe40 }, { &profile_aimer_128s, 0xfe41 },
        { &profile_aimer_192f, 0xfe42 }, { &profile_aimer_192s, 0xfe43 },
        { &profile_aimer_256f, 0xfe44 }, { &profile_aimer_256s, 0xfe45 },
        { &profile_haetae_2, 0xfe46 }, { &profile_haetae_3, 0xfe47 },
        { &profile_haetae_5, 0xfe48 }
    };
    const struct provider_context *ctx = provider;
    if (!ctx->test_mtls || strcmp(name, "TLS-SIGALG") != 0)
        return 1;
    for (size_t i = 0; i < sizeof(schemes) / sizeof(*schemes); i++) {
        const struct profile *p = schemes[i].profile;
        unsigned int code = schemes[i].code, bits = p->security_bits;
        int tls = TLS1_3_VERSION, disabled = -1;
        OSSL_PARAM params[] = {
            OSSL_PARAM_utf8_string(OSSL_CAPABILITY_TLS_SIGALG_IANA_NAME, (char *)p->name, 0),
            OSSL_PARAM_utf8_string(OSSL_CAPABILITY_TLS_SIGALG_NAME, (char *)p->name, 0),
            OSSL_PARAM_uint(OSSL_CAPABILITY_TLS_SIGALG_CODE_POINT, &code),
            OSSL_PARAM_uint(OSSL_CAPABILITY_TLS_SIGALG_SECURITY_BITS, &bits),
            OSSL_PARAM_int(OSSL_CAPABILITY_TLS_SIGALG_MIN_TLS, &tls),
            OSSL_PARAM_int(OSSL_CAPABILITY_TLS_SIGALG_MAX_TLS, &tls),
            OSSL_PARAM_int(OSSL_CAPABILITY_TLS_SIGALG_MIN_DTLS, &disabled),
            OSSL_PARAM_int(OSSL_CAPABILITY_TLS_SIGALG_MAX_DTLS, &disabled),
            OSSL_PARAM_END
        };
        if (!cb(params, arg))
            return 0;
    }
    return 1;
}
