/* Only test endpoints on 3.2–3.4 load the independent Autobricks PQC module.
 * Take its absolute path from the test harness, never from the KpqC module. */
#include <stdlib.h>
#if OPENSSL_VERSION_MINOR < 5
static OSSL_PROVIDER *load_pqc(OSSL_LIB_CTX *ctx)
{
    const char *path = getenv("KPQC_PQC_MODULE");
    if (!path || path[0] != '/')
        return NULL;
    OSSL_PROVIDER *provider = OSSL_PROVIDER_load(ctx, path);
    char *name = NULL;
    OSSL_PARAM info[] = {
        OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_NAME, &name, 0), OSSL_PARAM_END
    };
    if (provider && OSSL_PROVIDER_get_params(provider, info) &&
        name && !strcmp(name, "Autobricks PQC"))
        return provider;
    OSSL_PROVIDER_unload(provider);
    return NULL;
}
#endif

