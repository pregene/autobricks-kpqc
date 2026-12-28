#include "native.h"
#include "profiles.h"
#include <openssl/asn1t.h>
#include <openssl/core_object.h>
#include <openssl/pem.h>
#include <openssl/pkcs12.h>
#include <openssl/core.h>
#include <openssl/crypto.h>
#include <openssl/core_dispatch.h>
#include <openssl/core_names.h>
#include <openssl/params.h>
#ifndef KPQC_TEST_MTLS
#error "KPQC_TEST_MTLS must be supplied by the build"
#endif
#if KPQC_TEST_MTLS != 0 && KPQC_TEST_MTLS != 1
#error "KPQC_TEST_MTLS must be 0 or 1"
#endif
#if KPQC_TEST_MTLS
#if OPENSSL_VERSION_MINOR < 2
#error "test-mtls requires provider TLS signature support in OpenSSL 3.2 or later"
#endif
#include <openssl/prov_ssl.h>
#endif
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define PROPERTIES "provider=autobricks-kpqc"

#ifndef AUTOBRICKS_KPQC_VERSION
#error "AUTOBRICKS_KPQC_VERSION must be supplied by the build"
#endif

#define STRINGIFY_VALUE_INNER(value) #value
#define STRINGIFY_VALUE(value) STRINGIFY_VALUE_INNER(value)

enum operation_kind { SIGNATURE, KEM };

struct profile {
    const char *name;
    const char *oid;
    const char *signature_oid;
    enum operation_kind kind;
    int security_bits;
    size_t (*public_key_bytes)(void);
    size_t (*private_key_bytes)(void);
    size_t (*result_bytes)(void);
    size_t (*secret_bytes)(void);
    int (*keypair)(uint8_t *, uint8_t *, kpqc_entropy_callback, void *);
    int (*sign)(uint8_t *, size_t *, const uint8_t *, size_t,
                const uint8_t *, kpqc_entropy_callback, void *);
    int (*verify)(const uint8_t *, size_t, const uint8_t *, size_t,
                  const uint8_t *);
    int (*encapsulate)(uint8_t *, uint8_t *, const uint8_t *,
                       kpqc_entropy_callback, void *);
    int (*decapsulate)(uint8_t *, const uint8_t *, const uint8_t *);
};

struct provider_context {
    const OSSL_CORE_HANDLE *handle;
    OSSL_FUNC_get_entropy_fn *get_entropy;
    OSSL_FUNC_cleanup_entropy_fn *cleanup_entropy;
    OSSL_FUNC_BIO_read_ex_fn *read;
    OSSL_FUNC_BIO_write_ex_fn *write;
#if KPQC_TEST_MTLS
    int test_mtls;
#endif
};

struct key {
    struct provider_context *provider;
    const struct profile *profile;
    unsigned char *public_key;
    unsigned char *private_key;
    size_t public_length;
    size_t private_length;
};

struct generation_context {
    struct provider_context *provider;
    const struct profile *profile;
};

struct operation_context {
    struct provider_context *provider;
    struct key *key;
    unsigned char *message;
    size_t length, capacity;
};

static void cleanse(void *pointer, size_t length)
{
    volatile unsigned char *byte = pointer;
    while (length-- != 0)
        *byte++ = 0;
}

static void sizes(const struct profile *profile, size_t *public_length,
                  size_t *private_length, size_t *result_length,
                  size_t *secret_length)
{
    *public_length = profile->public_key_bytes();
    *private_length = profile->private_key_bytes();
    *result_length = profile->result_bytes();
    *secret_length = profile->secret_bytes == NULL ? 0 : profile->secret_bytes();
}

static int entropy(void *argument, uint8_t *output, size_t length)
{
    struct provider_context *provider = argument;
    unsigned char *source = NULL;
    size_t received;
    if (provider == NULL || provider->get_entropy == NULL ||
        provider->cleanup_entropy == NULL || length > (size_t)INT32_MAX / 8)
        return 0;
    received = provider->get_entropy(provider->handle, &source,
                                     (int)(length * 8), length, length);
    if (received != length || source == NULL) {
        if (source != NULL)
            provider->cleanup_entropy(provider->handle, source, received);
        return 0;
    }
    memcpy(output, source, length);
    provider->cleanup_entropy(provider->handle, source, received);
    return 1;
}

static struct key *new_key(struct provider_context *provider,
                           const struct profile *profile)
{
    struct key *key = calloc(1, sizeof(*key));
    if (key != NULL) {
        key->provider = provider;
        key->profile = profile;
    }
    return key;
}

static void free_key(void *key_data)
{
    struct key *key = key_data;
    if (key == NULL)
        return;
    if (key->private_key != NULL) {
        cleanse(key->private_key, key->private_length);
        free(key->private_key);
    }
    free(key->public_key);
    cleanse(key, sizeof(*key));
    free(key);
}

static void *new_generation(struct provider_context *provider,
                            const struct profile *profile, int selection)
{
    struct generation_context *context;
    if ((selection & OSSL_KEYMGMT_SELECT_KEYPAIR) == 0)
        return NULL;
    context = calloc(1, sizeof(*context));
    if (context != NULL) {
        context->provider = provider;
        context->profile = profile;
    }
    return context;
}

#define SIGNATURE_PROFILE(FAMILY, PROFILE_NAME, LABEL, BITS, OID)              \
    static const struct profile profile_##FAMILY##_##PROFILE_NAME = {          \
        LABEL, OID, SIGNATURE_OID_##FAMILY(PROFILE_NAME, OID), SIGNATURE, BITS, \
        kpqc_##FAMILY##_##PROFILE_NAME##_public_key_bytes,                    \
        kpqc_##FAMILY##_##PROFILE_NAME##_private_key_bytes,                   \
        kpqc_##FAMILY##_##PROFILE_NAME##_signature_bytes, NULL,               \
        kpqc_##FAMILY##_##PROFILE_NAME##_keypair,                             \
        kpqc_##FAMILY##_##PROFILE_NAME##_sign,                                \
        kpqc_##FAMILY##_##PROFILE_NAME##_verify, NULL, NULL                    \
    };

#define KEM_PROFILE(FAMILY, PROFILE_NAME, LABEL, BITS, OID)                    \
    static const struct profile profile_##FAMILY##_##PROFILE_NAME = {          \
        LABEL, OID, NULL, KEM, BITS,                                           \
        kpqc_##FAMILY##_##PROFILE_NAME##_public_key_bytes,                    \
        kpqc_##FAMILY##_##PROFILE_NAME##_private_key_bytes,                   \
        kpqc_##FAMILY##_##PROFILE_NAME##_ciphertext_bytes,                    \
        kpqc_##FAMILY##_##PROFILE_NAME##_shared_secret_bytes,                 \
        kpqc_##FAMILY##_##PROFILE_NAME##_keypair, NULL, NULL,                 \
        kpqc_##FAMILY##_##PROFILE_NAME##_encapsulate,                         \
        kpqc_##FAMILY##_##PROFILE_NAME##_decapsulate                          \
    };

KPQC_SIGNATURES(SIGNATURE_PROFILE)
KPQC_KEMS(KEM_PROFILE)

#include "post.h"

#define PROFILE_CONSTRUCTORS(NAME, PROFILE)                                    \
    static void *NAME##_new(void *provider)                                    \
    { return new_key(provider, &PROFILE); }                                    \
    static void *NAME##_gen_init(void *provider, int selection,                \
                                  const OSSL_PARAM parameters[])                \
    { (void)parameters; return new_generation(provider, &PROFILE, selection); }

#define CONSTRUCT(F, P, LABEL, BITS, OID) PROFILE_CONSTRUCTORS(F##_##P, profile_##F##_##P)
KPQC_PROFILES(CONSTRUCT)

static void free_generation(void *context) { free(context); }

static void *generate(void *generation_data, OSSL_CALLBACK *callback,
                      void *callback_argument)
{
    struct generation_context *generation = generation_data;
    struct key *key;
    size_t result_length, secret_length;
    int status = -1;
    (void)callback;
    (void)callback_argument;
    if (post_state != RUNNING || generation == NULL)
        return NULL;
    key = new_key(generation->provider, generation->profile);
    if (key == NULL)
        return NULL;
    sizes(key->profile, &key->public_length, &key->private_length,
          &result_length, &secret_length);
    key->public_key = calloc(1, key->public_length);
    key->private_key = calloc(1, key->private_length);
    if (key->public_key == NULL || key->private_key == NULL)
        goto failure;
    status = key->profile->keypair(key->public_key, key->private_key, entropy,
                                   key->provider);
    if (status == 0)
        return key;
failure:
    free_key(key);
    return NULL;
}

static int key_has(const void *key_data, int selection)
{
    const struct key *key = key_data;
    if (key == NULL)
        return 0;
    if ((selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) && key->public_key == NULL)
        return 0;
    if ((selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) &&
        key->private_key == NULL)
        return 0;
    return 1;
}

/* The pinned NTRU+ and HAETAE encodings pack little-endian coefficients.
 * AIMer and SMAUG-T have no unused coefficient encodings. */
static int public_encoding(const struct profile *p, const unsigned char *data,
                           size_t length)
{
    unsigned width, limit;
    size_t offset = 0;
    if (p == &profile_ntruplus_768 || p == &profile_ntruplus_864 ||
        p == &profile_ntruplus_1152) {
        width = 12;
        limit = 3457;
    } else if (p == &profile_haetae_2 || p == &profile_haetae_3 ||
               p == &profile_haetae_5) {
        offset = 32; /* HAETAE seed */
        width = p == &profile_haetae_5 ? 16 : 15;
        limit = width == 16 ? 64513 : 32257;
    } else {
        return 1;
    }
    unsigned bits = 0, packed = 0;
    for (; offset < length; ++offset) {
        packed |= (unsigned)data[offset] << bits;
        bits += 8;
        if (bits >= width) {
            if ((packed & ((1u << width) - 1)) >= limit)
                return 0;
            packed >>= width;
            bits -= width;
        }
    }
    return bits == 0;
}

static int consistent_pair(const struct key *key, size_t capacity, size_t n)
{
    static const unsigned char challenge[] = "Autobricks KpqC key validation";
    const struct profile *p = key->profile;
    unsigned char *result = malloc(capacity);
    unsigned char *sent = NULL, *received = NULL;
    int ok = 0;
    if (result == NULL)
        return 0;
    if (p->kind == SIGNATURE) {
        size_t length = capacity;
        ok = p->sign(result, &length, challenge, sizeof(challenge) - 1,
                     key->private_key, entropy, key->provider) == 0 &&
             length <= capacity &&
             p->verify(result, length, challenge, sizeof(challenge) - 1,
                       key->public_key) == 0;
    } else {
        sent = malloc(n);
        received = malloc(n);
        ok = sent && received &&
             p->encapsulate(result, sent, key->public_key, entropy, key->provider) == 0 &&
             p->decapsulate(received, result, key->private_key) == 0 &&
             CRYPTO_memcmp(sent, received, n) == 0;
    }
    if (sent) cleanse(sent, n);
    if (received) cleanse(received, n);
    cleanse(result, capacity);
    free(sent);
    free(received);
    free(result);
    return ok;
}

static int key_validate(const void *key, int selection, int check_type)
{
    const struct key *value = key;
    size_t public_length = 0, private_length = 0, result_length = 0;
    size_t secret_length = 0;
    if (check_type != OSSL_KEYMGMT_VALIDATE_FULL_CHECK &&
        check_type != OSSL_KEYMGMT_VALIDATE_QUICK_CHECK)
        return 0;
    if (!key_has(key, selection) || value == NULL)
        return 0;
    sizes(value->profile, &public_length, &private_length, &result_length,
          &secret_length);
    if ((selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) != 0 &&
        value->public_length != public_length)
        return 0;
    if ((selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) != 0 &&
        value->private_length != private_length)
        return 0;
    if ((selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) &&
        !public_encoding(value->profile, value->public_key, public_length))
        return 0;
    if ((selection & OSSL_KEYMGMT_SELECT_KEYPAIR) == OSSL_KEYMGMT_SELECT_KEYPAIR &&
        check_type == OSSL_KEYMGMT_VALIDATE_FULL_CHECK)
        return consistent_pair(value, result_length, secret_length);
    return 1;
}

static size_t parameter_count(const OSSL_PARAM parameters[], const char *key)
{
    size_t count = 0;
    const OSSL_PARAM *parameter;
    if (parameters == NULL)
        return 0;
    for (parameter = parameters; parameter->key != NULL; parameter++) {
        if (strcmp(parameter->key, key) == 0)
            count++;
    }
    return count;
}

static int key_import(void *key_data, int selection,
                      const OSSL_PARAM parameters[])
{
    struct key *key = key_data;
    const OSSL_PARAM *public_parameter;
    unsigned char *public_key;
    size_t public_length = 0, private_length = 0, result_length = 0;
    size_t secret_length = 0;
    if (key == NULL || key->private_key != NULL || parameters == NULL ||
        (selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) == 0 ||
        (selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) != 0 ||
        parameter_count(parameters, OSSL_PKEY_PARAM_PUB_KEY) != 1 ||
        parameter_count(parameters, OSSL_PKEY_PARAM_PRIV_KEY) != 0)
        return 0;
    public_parameter =
        OSSL_PARAM_locate_const(parameters, OSSL_PKEY_PARAM_PUB_KEY);
    sizes(key->profile, &public_length, &private_length, &result_length,
          &secret_length);
    if (public_parameter == NULL ||
        public_parameter->data_type != OSSL_PARAM_OCTET_STRING ||
        public_parameter->data == NULL ||
        public_parameter->data_size != public_length ||
        !public_encoding(key->profile, public_parameter->data, public_length))
        return 0;
    public_key = malloc(public_length);
    if (public_key == NULL)
        return 0;
    memcpy(public_key, public_parameter->data, public_length);
    free(key->public_key);
    key->public_key = public_key;
    key->public_length = public_length;
    return 1;
}

static int key_export(void *key_data, int selection, OSSL_CALLBACK *callback,
                      void *callback_argument)
{
    struct key *key = key_data;
    OSSL_PARAM parameters[2];
    if (key == NULL || callback == NULL || key->public_key == NULL ||
        (selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) == 0 ||
        (selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) != 0)
        return 0;
    parameters[0] = OSSL_PARAM_construct_octet_string(
        OSSL_PKEY_PARAM_PUB_KEY, key->public_key, key->public_length);
    parameters[1] = OSSL_PARAM_construct_end();
    return callback(parameters, callback_argument);
}

static const OSSL_PARAM public_key_types[] = {
    OSSL_PARAM_octet_string(OSSL_PKEY_PARAM_PUB_KEY, NULL, 0), OSSL_PARAM_END
};

static const OSSL_PARAM *key_import_types(int selection)
{
    if ((selection & OSSL_KEYMGMT_SELECT_PUBLIC_KEY) == 0 ||
        (selection & OSSL_KEYMGMT_SELECT_PRIVATE_KEY) != 0)
        return NULL;
    return public_key_types;
}

static const OSSL_PARAM *key_export_types(int selection)
{
    return key_import_types(selection);
}

static int key_get_params(void *key_data, OSSL_PARAM parameters[])
{
    struct key *key = key_data;
    OSSL_PARAM *parameter;
    size_t public_length = 0, private_length = 0, result_length = 0;
    size_t secret_length = 0;
    if (key == NULL)
        return 0;
    sizes(key->profile, &public_length, &private_length, &result_length,
          &secret_length);
    parameter = OSSL_PARAM_locate(parameters, OSSL_PKEY_PARAM_MANDATORY_DIGEST);
    if (parameter && key->profile->kind == SIGNATURE && !OSSL_PARAM_set_utf8_string(parameter, ""))
        return 0;
    parameter = OSSL_PARAM_locate(parameters, OSSL_PKEY_PARAM_BITS);
    if (parameter != NULL &&
        !OSSL_PARAM_set_int(parameter, key->profile->security_bits))
        return 0;
    parameter = OSSL_PARAM_locate(parameters, OSSL_PKEY_PARAM_SECURITY_BITS);
    if (parameter != NULL &&
        !OSSL_PARAM_set_int(parameter, key->profile->security_bits))
        return 0;
    parameter = OSSL_PARAM_locate(parameters, OSSL_PKEY_PARAM_MAX_SIZE);
    return parameter == NULL || OSSL_PARAM_set_size_t(parameter, result_length);
}

static const OSSL_PARAM gettable_key_params[] = {
    OSSL_PARAM_utf8_string(OSSL_PKEY_PARAM_MANDATORY_DIGEST, NULL, 0),
    OSSL_PARAM_int(OSSL_PKEY_PARAM_BITS, NULL),
    OSSL_PARAM_int(OSSL_PKEY_PARAM_SECURITY_BITS, NULL),
    OSSL_PARAM_size_t(OSSL_PKEY_PARAM_MAX_SIZE, NULL), OSSL_PARAM_END
};

static const OSSL_PARAM *key_gettable_params(void *provider)
{
    (void)provider;
    return gettable_key_params;
}

#include "codec.h"

#define KEYMGMT_TABLE(TABLE, NAME)                                              \
    static const OSSL_DISPATCH TABLE[] = {                                     \
        { OSSL_FUNC_KEYMGMT_LOAD, (void (*)(void))load_key },                  \
        { OSSL_FUNC_KEYMGMT_MATCH, (void (*)(void))match_key },                \
        { OSSL_FUNC_KEYMGMT_NEW, (void (*)(void))NAME##_new },                 \
        { OSSL_FUNC_KEYMGMT_GEN_INIT, (void (*)(void))NAME##_gen_init },       \
        { OSSL_FUNC_KEYMGMT_GEN, (void (*)(void))generate },                   \
        { OSSL_FUNC_KEYMGMT_GEN_CLEANUP, (void (*)(void))free_generation },    \
        { OSSL_FUNC_KEYMGMT_FREE, (void (*)(void))free_key },                  \
        { OSSL_FUNC_KEYMGMT_HAS, (void (*)(void))key_has },                    \
        { OSSL_FUNC_KEYMGMT_VALIDATE, (void (*)(void))key_validate },          \
        { OSSL_FUNC_KEYMGMT_IMPORT, (void (*)(void))key_import },              \
        { OSSL_FUNC_KEYMGMT_IMPORT_TYPES,                                      \
          (void (*)(void))key_import_types },                                  \
        { OSSL_FUNC_KEYMGMT_EXPORT, (void (*)(void))key_export },              \
        { OSSL_FUNC_KEYMGMT_EXPORT_TYPES,                                      \
          (void (*)(void))key_export_types },                                  \
        { OSSL_FUNC_KEYMGMT_GET_PARAMS, (void (*)(void))key_get_params },      \
        { OSSL_FUNC_KEYMGMT_GETTABLE_PARAMS,                                   \
          (void (*)(void))key_gettable_params },                              \
        { 0, NULL }                                                            \
    }

#define KEY_TABLE(F, P, LABEL, BITS, OID) KEYMGMT_TABLE(F##_##P##_keymgmt, F##_##P);
KPQC_PROFILES(KEY_TABLE)

static void *new_operation(void *provider, const char *properties)
{
    struct operation_context *context = calloc(1, sizeof(*context));
    (void)properties;
    if (context != NULL)
        context->provider = provider;
    return context;
}

static void reset_message(struct operation_context *op);

static void free_operation(void *context)
{
    if (context)
        reset_message(context);
    free(context);
}

static int operation_init(void *operation_data, void *key_data,
                          const OSSL_PARAM parameters[])
{
    struct operation_context *operation = operation_data;
    if (post_state != RUNNING)
        return 0;
    (void)parameters;
    if (operation == NULL || key_data == NULL)
        return 0;
    reset_message(operation);
    operation->key = key_data;
    return 1;
}

static int digest_init(void *operation, const char *digest, void *key,
                       const OSSL_PARAM parameters[])
{
    if (digest != NULL && digest[0] != '\0')
        return 0;
    return operation_init(operation, key, parameters);
}

static int sign_message(void *operation_data, unsigned char *signature,
                        size_t *signature_length, size_t signature_capacity,
                        const unsigned char *message, size_t message_length)
{
    struct operation_context *operation = operation_data;
    if (post_state != RUNNING)
        return 0;
    size_t public_length = 0, private_length = 0, maximum = 0;
    size_t secret_length = 0;
    if (operation == NULL || operation->key == NULL ||
        operation->key->private_key == NULL || signature_length == NULL)
        return 0;
    sizes(operation->key->profile, &public_length, &private_length, &maximum,
          &secret_length);
    if (signature == NULL) {
        *signature_length = maximum;
        return 1;
    }
    if (signature_capacity < maximum)
        return 0;
    if (operation->key->profile->kind != SIGNATURE)
        return 0;
    return operation->key->profile->sign(
               signature, signature_length, message, message_length,
               operation->key->private_key, entropy, operation->provider) == 0;
}

static int verify_message(void *operation_data, const unsigned char *signature,
                          size_t signature_length,
                          const unsigned char *message, size_t message_length)
{
    struct operation_context *operation = operation_data;
    if (post_state != RUNNING)
        return 0;
    if (operation == NULL || operation->key == NULL ||
        operation->key->public_key == NULL)
        return 0;
    if (operation->key->profile->kind != SIGNATURE)
        return 0;
    return operation->key->profile->verify(
               signature, signature_length, message, message_length,
               operation->key->public_key) == 0;
}

#include "stream.h"

static const OSSL_DISPATCH signature_functions[] = {
    { OSSL_FUNC_SIGNATURE_DUPCTX, (void (*)(void))duplicate_operation },
    { OSSL_FUNC_SIGNATURE_DIGEST_SIGN_UPDATE, (void (*)(void))update_message },
    { OSSL_FUNC_SIGNATURE_DIGEST_SIGN_FINAL, (void (*)(void))finish_sign },
    { OSSL_FUNC_SIGNATURE_DIGEST_VERIFY_UPDATE, (void (*)(void))update_message },
    { OSSL_FUNC_SIGNATURE_DIGEST_VERIFY_FINAL, (void (*)(void))finish_verify },
    { OSSL_FUNC_SIGNATURE_NEWCTX, (void (*)(void))new_operation },
    { OSSL_FUNC_SIGNATURE_SIGN_INIT, (void (*)(void))operation_init },
    { OSSL_FUNC_SIGNATURE_SIGN, (void (*)(void))sign_message },
    { OSSL_FUNC_SIGNATURE_VERIFY_INIT, (void (*)(void))operation_init },
    { OSSL_FUNC_SIGNATURE_VERIFY, (void (*)(void))verify_message },
    { OSSL_FUNC_SIGNATURE_DIGEST_SIGN_INIT, (void (*)(void))digest_init },
    { OSSL_FUNC_SIGNATURE_DIGEST_SIGN, (void (*)(void))sign_message },
    { OSSL_FUNC_SIGNATURE_DIGEST_VERIFY_INIT, (void (*)(void))digest_init },
    { OSSL_FUNC_SIGNATURE_DIGEST_VERIFY, (void (*)(void))verify_message },
    { OSSL_FUNC_SIGNATURE_GET_CTX_PARAMS, (void (*)(void))signature_params },
    { OSSL_FUNC_SIGNATURE_GETTABLE_CTX_PARAMS, (void (*)(void))signature_gettable },
    { OSSL_FUNC_SIGNATURE_FREECTX, (void (*)(void))free_operation },
    { 0, NULL }
};

static int encapsulate(void *operation_data, unsigned char *ciphertext,
                       size_t *ciphertext_length, unsigned char *secret,
                       size_t *secret_length)
{
    struct operation_context *operation = operation_data;
    if (post_state != RUNNING)
        return 0;
    size_t public_length = 0, private_length = 0, required_ciphertext = 0;
    size_t required_secret = 0;
    if (operation == NULL || operation->key == NULL ||
        operation->key->public_key == NULL || ciphertext_length == NULL ||
        secret_length == NULL)
        return 0;
    sizes(operation->key->profile, &public_length, &private_length,
          &required_ciphertext, &required_secret);
    if (ciphertext == NULL || secret == NULL) {
        *ciphertext_length = required_ciphertext;
        *secret_length = required_secret;
        return 1;
    }
    if (*ciphertext_length < required_ciphertext ||
        *secret_length < required_secret)
        return 0;
    *ciphertext_length = required_ciphertext;
    *secret_length = required_secret;
    if (operation->key->profile->kind != KEM)
        return 0;
    return operation->key->profile->encapsulate(
               ciphertext, secret, operation->key->public_key, entropy,
               operation->provider) == 0;
}

static int decapsulate(void *operation_data, unsigned char *secret,
                       size_t *secret_length, const unsigned char *ciphertext,
                       size_t ciphertext_length)
{
    struct operation_context *operation = operation_data;
    if (post_state != RUNNING)
        return 0;
    size_t public_length = 0, private_length = 0, required_ciphertext = 0;
    size_t required_secret = 0;
    if (operation == NULL || operation->key == NULL ||
        operation->key->private_key == NULL || secret_length == NULL)
        return 0;
    sizes(operation->key->profile, &public_length, &private_length,
          &required_ciphertext, &required_secret);
    if (secret == NULL) {
        *secret_length = required_secret;
        return 1;
    }
    if (ciphertext == NULL || ciphertext_length != required_ciphertext ||
        *secret_length < required_secret)
        return 0;
    *secret_length = required_secret;
    if (operation->key->profile->kind != KEM)
        return 0;
    return operation->key->profile->decapsulate(
               secret, ciphertext, operation->key->private_key) == 0;
}

static const OSSL_DISPATCH kem_functions[] = {
    { OSSL_FUNC_KEM_NEWCTX, (void (*)(void))new_operation },
    { OSSL_FUNC_KEM_ENCAPSULATE_INIT, (void (*)(void))operation_init },
    { OSSL_FUNC_KEM_ENCAPSULATE, (void (*)(void))encapsulate },
    { OSSL_FUNC_KEM_DECAPSULATE_INIT, (void (*)(void))operation_init },
    { OSSL_FUNC_KEM_DECAPSULATE, (void (*)(void))decapsulate },
    { OSSL_FUNC_KEM_FREECTX, (void (*)(void))free_operation },
    { 0, NULL }
};

#define KEY_ENTRY(F, P, LABEL, BITS, OID) \
    { LABEL ":" OID, PROPERTIES, F##_##P##_keymgmt, LABEL " key management" },
#define SIG_ENTRY(F, P, LABEL, BITS, OID) \
    { LABEL ":" SIGNATURE_OID_##F(P, OID), PROPERTIES, signature_functions, LABEL " signature" },
#define KEM_ENTRY(F, P, LABEL, BITS, OID) \
    { LABEL ":" OID, PROPERTIES, kem_functions, LABEL " KEM" },
static const OSSL_ALGORITHM keymgmt[] = {
    KPQC_PROFILES(KEY_ENTRY) { NULL, NULL, NULL, NULL }
};
static const OSSL_ALGORITHM signatures[] = {
    KPQC_SIGNATURES(SIG_ENTRY) { NULL, NULL, NULL, NULL }
};
static const OSSL_ALGORITHM kems[] = {
    KPQC_KEMS(KEM_ENTRY) { NULL, NULL, NULL, NULL }
};

static const OSSL_ALGORITHM *query(void *provider, int operation,
                                   int *no_cache)
{
    (void)provider;
    *no_cache = 0;
    if (!provider || post_state != RUNNING)
        return NULL;
    if (operation == OSSL_OP_ENCODER)
        return encoders;
    if (operation == OSSL_OP_DECODER)
        return decoders;
    if (operation == OSSL_OP_KEYMGMT)
        return keymgmt;
    if (operation == OSSL_OP_SIGNATURE)
        return signatures;
    if (operation == OSSL_OP_KEM)
        return kems;
    return NULL;
}

static const OSSL_PARAM provider_params[] = {
    OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_NAME, NULL, 0),
    OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_VERSION, NULL, 0),
    OSSL_PARAM_int(OSSL_PROV_PARAM_STATUS, NULL), OSSL_PARAM_END
};

static const OSSL_PARAM *gettable_params(void *provider)
{
    (void)provider;
    return provider_params;
}

static int get_params(void *provider, OSSL_PARAM parameters[])
{
    OSSL_PARAM *parameter;
    (void)provider;
    parameter = OSSL_PARAM_locate(parameters, OSSL_PROV_PARAM_NAME);
#if KPQC_TEST_MTLS
    const char *name = "Autobricks KpqC [TEST ONLY]";
#else
    const char *name = "Autobricks KpqC";
#endif
    if (parameter != NULL &&
        !OSSL_PARAM_set_utf8_ptr(parameter, name))
        return 0;
    parameter = OSSL_PARAM_locate(parameters, OSSL_PROV_PARAM_VERSION);
    if (parameter != NULL &&
        !OSSL_PARAM_set_utf8_ptr(
            parameter, STRINGIFY_VALUE(AUTOBRICKS_KPQC_VERSION)))
        return 0;
    parameter = OSSL_PARAM_locate(parameters, OSSL_PROV_PARAM_STATUS);
    return parameter == NULL || OSSL_PARAM_set_int(parameter, post_state == RUNNING);
}

static void teardown(void *provider) { free(provider); }

#if KPQC_TEST_MTLS
#include "../test/provider/mtls.h"
#endif

static const OSSL_DISPATCH provider_functions[] = {
#if KPQC_TEST_MTLS
    { OSSL_FUNC_PROVIDER_GET_CAPABILITIES, (void (*)(void))capabilities },
#endif
    { OSSL_FUNC_PROVIDER_TEARDOWN, (void (*)(void))teardown },
    { OSSL_FUNC_PROVIDER_GETTABLE_PARAMS, (void (*)(void))gettable_params },
    { OSSL_FUNC_PROVIDER_GET_PARAMS, (void (*)(void))get_params },
    { OSSL_FUNC_PROVIDER_QUERY_OPERATION, (void (*)(void))query },
    { 0, NULL }
};

int kpqc_provider_init(const OSSL_CORE_HANDLE *handle,
                       const OSSL_DISPATCH *input,
                       const OSSL_DISPATCH **output, void **provider)
{
    if (!output || !provider)
        return 0;
    *output = NULL;
    *provider = NULL;
    if (!handle || !input || !kpqc_ready())
        return 0;
    struct provider_context *context = calloc(1, sizeof(*context));
    if (context == NULL)
        return 0;
    OSSL_FUNC_core_obj_create_fn *create = NULL;
    OSSL_FUNC_core_obj_add_sigid_fn *sigid = NULL;
    context->handle = handle;
    for (; input->function_id != 0; input++) {
#if KPQC_TEST_MTLS
        if (input->function_id == OSSL_FUNC_CORE_GET_PARAMS) {
            char *value = NULL;
            OSSL_PARAM options[] = {
                OSSL_PARAM_utf8_ptr("kpqc-test-mtls", &value, 0), OSSL_PARAM_END
            };
            if (OSSL_FUNC_core_get_params(input)(handle, options) && value)
                context->test_mtls = strcmp(value, "yes") == 0;
        } else
#endif
        if (input->function_id == OSSL_FUNC_GET_ENTROPY)
            context->get_entropy = OSSL_FUNC_get_entropy(input);
        else if (input->function_id == OSSL_FUNC_CLEANUP_ENTROPY)
            context->cleanup_entropy = OSSL_FUNC_cleanup_entropy(input);
        else if (input->function_id == OSSL_FUNC_BIO_READ_EX)
            context->read = OSSL_FUNC_BIO_read_ex(input);
        else if (input->function_id == OSSL_FUNC_BIO_WRITE_EX)
            context->write = OSSL_FUNC_BIO_write_ex(input);
        else if (input->function_id == OSSL_FUNC_CORE_OBJ_CREATE)
            create = OSSL_FUNC_core_obj_create(input);
        else if (input->function_id == OSSL_FUNC_CORE_OBJ_ADD_SIGID)
            sigid = OSSL_FUNC_core_obj_add_sigid(input);
    }
    if (!context->get_entropy || !context->cleanup_entropy || !context->read ||
        !context->write || !create || !sigid || !register_profiles(handle, create, sigid)) {
        free(context);
        return 0;
    }
    *provider = context;
    *output = provider_functions;
    return 1;
}
