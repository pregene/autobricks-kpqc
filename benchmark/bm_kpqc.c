#include <openssl/crypto.h>
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/opensslv.h>
#include <openssl/provider.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if OPENSSL_VERSION_MAJOR != 3 || OPENSSL_VERSION_MINOR > 6
#error "bm-kpqc requires OpenSSL 3.0 through 3.6"
#endif

#ifndef AUTOBRICKS_KPQC_VERSION
#error "AUTOBRICKS_KPQC_VERSION must be supplied by the build"
#endif

#define STRINGIFY_VALUE_INNER(value) #value
#define STRINGIFY_VALUE(value) STRINGIFY_VALUE_INNER(value)
#define BANNER                                                                \
    "Autobricks KpqC Benchmark " STRINGIFY_VALUE(AUTOBRICKS_KPQC_VERSION)     \
    " (C) 2026 Autobricks, Co."
#define PROPERTIES "provider=autobricks-kpqc"

static int compare_double(const void *left, const void *right)
{
    double first = *(const double *)left;
    double second = *(const double *)right;
    return (first > second) - (first < second);
}

static void report_statistics(const char *profile, const char *operation,
                              double *samples, size_t sample_count)
{
    double sum = 0.0;
    double median;
    size_t index;
    size_t p95_index = (sample_count * 95 + 99) / 100 - 1;

    qsort(samples, sample_count, sizeof(*samples), compare_double);
    for (index = 0; index < sample_count; index++)
        sum += samples[index];
    if (sample_count % 2 == 0)
        median = (samples[sample_count / 2 - 1] +
                  samples[sample_count / 2]) /
                 2.0;
    else
        median = samples[sample_count / 2];
    printf("summary profile=%s operation=%s count=%zu min_us=%.2f "
           "median_us=%.2f mean_us=%.2f p95_us=%.2f max_us=%.2f\n",
           profile, operation, sample_count, samples[0], median,
           sum / sample_count, samples[p95_index],
           samples[sample_count - 1]);
}

static void print_help(void)
{
    puts(BANNER);
    puts("");
    puts("Usage");
    puts("  bm-kpqc --provider-path <directory> [--samples <count>]");
    puts("");
    puts("Global options");
    puts("  --provider-path <directory>");
    puts("      Directory containing autobricks-kpqc.so.");
    puts("  --samples <count>");
    puts("      Number of measured samples per profile. Default: 1000.");
    puts("  -h, --help");
    puts("      Show this help.");
    puts("  -V, --version");
    puts("      Show the version banner.");
    puts("");
    puts("Examples");
    puts("  bm-kpqc --provider-path ./bin/providers --samples 1000");
}

static uint64_t nanoseconds(void)
{
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0)
        return 0;
    return (uint64_t)value.tv_sec * 1000000000ULL + (uint64_t)value.tv_nsec;
}

static int parse_count(const char *text, size_t *result)
{
    char *end = NULL;
    unsigned long long value;
    errno = 0;
    value = strtoull(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value == 0 ||
        value > 1000000ULL)
        return 0;
    *result = (size_t)value;
    return 1;
}

static EVP_PKEY *generate_key(OSSL_LIB_CTX *library_context, const char *name)
{
    EVP_PKEY_CTX *context = EVP_PKEY_CTX_new_from_name(
        library_context, name, PROPERTIES);
    EVP_PKEY *key = NULL;
    if (context == NULL || EVP_PKEY_keygen_init(context) <= 0 ||
        EVP_PKEY_generate(context, &key) <= 0) {
        EVP_PKEY_free(key);
        key = NULL;
    }
    EVP_PKEY_CTX_free(context);
    return key;
}

static EVP_PKEY *round_trip_public_key(OSSL_LIB_CTX *library_context,
                                       const char *name, EVP_PKEY *source)
{
    EVP_PKEY_CTX *context = NULL;
    EVP_PKEY *imported = NULL;
    OSSL_PARAM *exported = NULL;
    OSSL_PARAM *reexported = NULL;
    OSSL_PARAM *keypair = NULL;
    const OSSL_PARAM *first;
    const OSSL_PARAM *second;
    EVP_PKEY_CTX *check = EVP_PKEY_CTX_new_from_pkey(library_context, source, PROPERTIES);
    int consistent = check && EVP_PKEY_pairwise_check(check) == 1;
    EVP_PKEY_CTX_free(check);
    if (!consistent)
        goto cleanup;
    if (EVP_PKEY_todata(source, EVP_PKEY_PUBLIC_KEY, &exported) <= 0)
        goto cleanup;
    if (exported == NULL || exported[0].key == NULL || exported[1].key != NULL ||
        EVP_PKEY_todata(source, EVP_PKEY_KEYPAIR, &keypair) > 0 || keypair != NULL ||
        EVP_PKEY_todata(source, (EVP_PKEY_KEY_PARAMETERS | OSSL_KEYMGMT_SELECT_PRIVATE_KEY), &keypair) > 0 || keypair != NULL)
        goto cleanup;
    ERR_clear_error();
    context = EVP_PKEY_CTX_new_from_name(library_context, name, PROPERTIES);
    if (context == NULL || EVP_PKEY_fromdata_init(context) <= 0 ||
        EVP_PKEY_fromdata(context, &imported, EVP_PKEY_PUBLIC_KEY, exported) <= 0 ||
        EVP_PKEY_todata(imported, EVP_PKEY_PUBLIC_KEY, &reexported) <= 0) {
        EVP_PKEY_free(imported);
        imported = NULL;
        goto cleanup;
    }
    first = OSSL_PARAM_locate_const(exported, OSSL_PKEY_PARAM_PUB_KEY);
    second = OSSL_PARAM_locate_const(reexported, OSSL_PKEY_PARAM_PUB_KEY);
    if (first == NULL || second == NULL || first->data == NULL ||
        second->data == NULL || first->data_size != second->data_size ||
        CRYPTO_memcmp(first->data, second->data, first->data_size) != 0) {
        EVP_PKEY_free(imported);
        imported = NULL;
    }

cleanup:
    OSSL_PARAM_free(keypair);
    OSSL_PARAM_free(reexported);
    OSSL_PARAM_free(exported);
    EVP_PKEY_CTX_free(context);
    return imported;
}

static int benchmark_signature(OSSL_LIB_CTX *library_context, const char *name,
                               size_t sample_count)
{
    static const unsigned char message[] =
        "Autobricks KpqC benchmark message";
    EVP_PKEY *key = generate_key(library_context, name);
    EVP_PKEY *public_key = NULL;
    EVP_MD_CTX *sign_context = NULL;
    EVP_MD_CTX *verify_context = NULL;
    unsigned char *signature = NULL;
    size_t signature_length = 0;
    uint64_t sign_start, sign_end, verify_start, verify_end;
    uint64_t keygen_start, keygen_end;
    double *keygen_samples = NULL;
    double *sign_samples = NULL;
    double *verify_samples = NULL;
    size_t index;
    int result = 0;

    keygen_samples = calloc(sample_count, sizeof(*keygen_samples));
    if (keygen_samples == NULL)
        goto cleanup;
    for (index = 0; index < sample_count; index++) {
        EVP_PKEY *sample_key;
        keygen_start = nanoseconds();
        sample_key = generate_key(library_context, name);
        keygen_end = nanoseconds();
        if (sample_key == NULL)
            goto cleanup;
        keygen_samples[index] = (double)(keygen_end - keygen_start) / 1000.0;
        EVP_PKEY_free(sample_key);
    }
    if (key == NULL)
        goto cleanup;
    public_key = round_trip_public_key(library_context, name, key);
    if (public_key == NULL)
        goto cleanup;
    sign_context = EVP_MD_CTX_new();
    verify_context = EVP_MD_CTX_new();
    if (sign_context == NULL || verify_context == NULL ||
        EVP_DigestSignInit_ex(sign_context, NULL, NULL, library_context,
                              PROPERTIES, key, NULL) <= 0 ||
        EVP_DigestSign(sign_context, NULL, &signature_length, message,
                       sizeof(message) - 1) <= 0)
        goto cleanup;
    signature = OPENSSL_malloc(signature_length);
    sign_samples = calloc(sample_count, sizeof(*sign_samples));
    verify_samples = calloc(sample_count, sizeof(*verify_samples));
    if (signature == NULL || sign_samples == NULL || verify_samples == NULL)
        goto cleanup;

    for (index = 0; index < sample_count; index++) {
        size_t actual = signature_length;
        sign_start = nanoseconds();
        if (EVP_DigestSignInit_ex(sign_context, NULL, NULL, library_context,
                                  PROPERTIES, key, NULL) <= 0 ||
            EVP_DigestSign(sign_context, signature, &actual, message,
                           sizeof(message) - 1) <= 0)
            goto cleanup;
        sign_end = nanoseconds();
        signature_length = actual;
        sign_samples[index] = (double)(sign_end - sign_start) / 1000.0;

        verify_start = nanoseconds();
        if (EVP_DigestVerifyInit_ex(verify_context, NULL, NULL,
                                    library_context, PROPERTIES, public_key,
                                    NULL) <= 0 ||
            EVP_DigestVerify(verify_context, signature, signature_length,
                             message, sizeof(message) - 1) != 1)
            goto cleanup;
        verify_end = nanoseconds();
        verify_samples[index] = (double)(verify_end - verify_start) / 1000.0;
        printf("sample profile=%s index=%zu keygen_us=%.2f sign_us=%.2f "
               "verify_us=%.2f\n", name, index + 1, keygen_samples[index],
               sign_samples[index], verify_samples[index]);
    }
    signature[0] ^= 1U;
    if (EVP_DigestVerifyInit_ex(verify_context, NULL, NULL, library_context,
                                PROPERTIES, key, NULL) <= 0 ||
        EVP_DigestVerify(verify_context, signature, signature_length, message,
                         sizeof(message) - 1) != 0)
        goto cleanup;
    ERR_clear_error();
    signature[0] ^= 1U;
    printf("functional profile=%s valid_signature=PASS "
           "tampered_signature=PASS public_exchange=PASS\n", name);

    {
        EVP_MD_CTX *public_sign_context = EVP_MD_CTX_new();
        size_t public_signature_length = signature_length;
        if (public_sign_context == NULL)
            goto cleanup;
        if (EVP_DigestSignInit_ex(public_sign_context, NULL, NULL,
                                  library_context, PROPERTIES, public_key,
                                  NULL) > 0 &&
            EVP_DigestSign(public_sign_context, signature,
                           &public_signature_length, message,
                           sizeof(message) - 1) > 0) {
            EVP_MD_CTX_free(public_sign_context);
            goto cleanup;
        }
        EVP_MD_CTX_free(public_sign_context);
    }
    ERR_clear_error();

    report_statistics(name, "keygen", keygen_samples, sample_count);
    report_statistics(name, "sign", sign_samples, sample_count);
    report_statistics(name, "verify", verify_samples, sample_count);
    printf("size profile=%s signature_bytes=%zu\n", name, signature_length);
    result = 1;

cleanup:
    free(keygen_samples);
    free(verify_samples);
    free(sign_samples);
    if (signature != NULL) {
        OPENSSL_cleanse(signature, signature_length);
        OPENSSL_free(signature);
    }
    EVP_MD_CTX_free(verify_context);
    EVP_MD_CTX_free(sign_context);
    EVP_PKEY_free(key);
    EVP_PKEY_free(public_key);
    return result;
}

static int benchmark_kem(OSSL_LIB_CTX *library_context, const char *name,
                         size_t sample_count)
{
    EVP_PKEY *key = generate_key(library_context, name);
    EVP_PKEY *public_key = NULL;
    EVP_PKEY_CTX *sender = NULL;
    EVP_PKEY_CTX *recipient = NULL;
    unsigned char *ciphertext = NULL;
    unsigned char *sender_secret = NULL;
    unsigned char *recipient_secret = NULL;
    size_t ciphertext_capacity = 0, secret_capacity = 0;
    size_t ciphertext_length, sender_length, recipient_length;
    uint64_t enc_start, enc_end, dec_start, dec_end;
    uint64_t keygen_start, keygen_end;
    double *keygen_samples = NULL;
    double *encapsulate_samples = NULL;
    double *decapsulate_samples = NULL;
    size_t index;
    int result = 0;

    keygen_samples = calloc(sample_count, sizeof(*keygen_samples));
    if (keygen_samples == NULL)
        goto cleanup;
    for (index = 0; index < sample_count; index++) {
        EVP_PKEY *sample_key;
        keygen_start = nanoseconds();
        sample_key = generate_key(library_context, name);
        keygen_end = nanoseconds();
        if (sample_key == NULL)
            goto cleanup;
        keygen_samples[index] = (double)(keygen_end - keygen_start) / 1000.0;
        EVP_PKEY_free(sample_key);
    }
    if (key == NULL)
        goto cleanup;
    public_key = round_trip_public_key(library_context, name, key);
    if (public_key == NULL)
        goto cleanup;
    sender =
        EVP_PKEY_CTX_new_from_pkey(library_context, public_key, PROPERTIES);
    recipient = EVP_PKEY_CTX_new_from_pkey(library_context, key, PROPERTIES);
    if (sender == NULL || recipient == NULL ||
        EVP_PKEY_encapsulate_init(sender, NULL) <= 0 ||
        EVP_PKEY_encapsulate(sender, NULL, &ciphertext_capacity, NULL,
                             &secret_capacity) <= 0)
        goto cleanup;
    ciphertext = OPENSSL_malloc(ciphertext_capacity);
    sender_secret = OPENSSL_malloc(secret_capacity);
    recipient_secret = OPENSSL_malloc(secret_capacity);
    encapsulate_samples = calloc(sample_count, sizeof(*encapsulate_samples));
    decapsulate_samples = calloc(sample_count, sizeof(*decapsulate_samples));
    if (ciphertext == NULL || sender_secret == NULL ||
        recipient_secret == NULL || encapsulate_samples == NULL ||
        decapsulate_samples == NULL)
        goto cleanup;

    for (index = 0; index < sample_count; index++) {
        ciphertext_length = ciphertext_capacity;
        sender_length = secret_capacity;
        enc_start = nanoseconds();
        if (EVP_PKEY_encapsulate_init(sender, NULL) <= 0 ||
            EVP_PKEY_encapsulate(sender, ciphertext, &ciphertext_length,
                                 sender_secret, &sender_length) <= 0)
            goto cleanup;
        enc_end = nanoseconds();
        encapsulate_samples[index] = (double)(enc_end - enc_start) / 1000.0;

        recipient_length = secret_capacity;
        dec_start = nanoseconds();
        if (EVP_PKEY_decapsulate_init(recipient, NULL) <= 0 ||
            EVP_PKEY_decapsulate(recipient, recipient_secret,
                                 &recipient_length, ciphertext,
                                 ciphertext_length) <= 0 ||
            recipient_length != sender_length ||
            CRYPTO_memcmp(sender_secret, recipient_secret, sender_length) != 0)
            goto cleanup;
        dec_end = nanoseconds();
        decapsulate_samples[index] = (double)(dec_end - dec_start) / 1000.0;
        printf("sample profile=%s index=%zu keygen_us=%.2f "
               "encapsulate_us=%.2f decapsulate_us=%.2f\n",
               name, index + 1, keygen_samples[index], encapsulate_samples[index],
               decapsulate_samples[index]);
    }
    ciphertext[0] ^= 1U;
    recipient_length = secret_capacity;
    if (EVP_PKEY_decapsulate_init(recipient, NULL) <= 0)
        goto cleanup;
    {
        int tampered_status = EVP_PKEY_decapsulate(
            recipient, recipient_secret, &recipient_length, ciphertext,
            ciphertext_length);
        int explicit_rejection = strncmp(name, "NTRUplus-", 9) == 0;
        if (tampered_status != (explicit_rejection ? 0 : 1))
            goto cleanup;
        if (tampered_status > 0 &&
            (recipient_length != sender_length ||
             CRYPTO_memcmp(sender_secret, recipient_secret, sender_length) == 0))
            goto cleanup;
        if (tampered_status <= 0)
            ERR_clear_error();
    }
    ciphertext[0] ^= 1U;
    recipient_length = secret_capacity;
    if (EVP_PKEY_decapsulate_init(recipient, NULL) <= 0 ||
        EVP_PKEY_decapsulate(recipient, recipient_secret, &recipient_length,
                             ciphertext, ciphertext_length - 1) != 0)
        goto cleanup;
    ERR_clear_error();
    printf("functional profile=%s shared_secret_match=PASS "
           "tampered_ciphertext=PASS invalid_length=PASS "
           "public_exchange=PASS\n", name);

    {
        EVP_PKEY_CTX *public_recipient = EVP_PKEY_CTX_new_from_pkey(
            library_context, public_key, PROPERTIES);
        size_t public_secret_length = secret_capacity;
        if (public_recipient == NULL) {
            EVP_PKEY_CTX_free(public_recipient);
            goto cleanup;
        }
        if (EVP_PKEY_decapsulate_init(public_recipient, NULL) > 0 &&
            EVP_PKEY_decapsulate(public_recipient, recipient_secret,
                                 &public_secret_length, ciphertext,
                                 ciphertext_length) > 0) {
            EVP_PKEY_CTX_free(public_recipient);
            goto cleanup;
        }
        ERR_clear_error();
        EVP_PKEY_CTX_free(public_recipient);
    }

    report_statistics(name, "keygen", keygen_samples, sample_count);
    report_statistics(name, "encapsulate", encapsulate_samples, sample_count);
    report_statistics(name, "decapsulate", decapsulate_samples, sample_count);
    printf("size profile=%s ciphertext_bytes=%zu secret_bytes=%zu\n", name,
           ciphertext_length, sender_length);
    result = 1;

cleanup:
    free(keygen_samples);
    free(decapsulate_samples);
    free(encapsulate_samples);
    if (recipient_secret != NULL) {
        OPENSSL_clear_free(recipient_secret, secret_capacity);
        OPENSSL_clear_free(sender_secret, secret_capacity);
    } else {
        OPENSSL_free(sender_secret);
    }
    OPENSSL_free(ciphertext);
    EVP_PKEY_CTX_free(recipient);
    EVP_PKEY_CTX_free(sender);
    EVP_PKEY_free(key);
    EVP_PKEY_free(public_key);
    return result;
}

int main(int argc, char **argv)
{
    const char *provider_path = NULL;
    size_t sample_count = 1000;
    OSSL_LIB_CTX *library_context = NULL;
    OSSL_PROVIDER *default_provider = NULL;
    OSSL_PROVIDER *kpqc_provider = NULL;
    int index;
    int result = 1;

    if (setvbuf(stdout, NULL, _IOLBF, 0) != 0) {
        fprintf(stderr, "ERROR [KPQC-BM:9210] reason=OUTPUT_SETUP_FAILED\n");
        return 1;
    }

    if (argc == 1) {
        print_help();
        return 0;
    }
    for (index = 1; index < argc; index++) {
        if (strcmp(argv[index], "-h") == 0 ||
            strcmp(argv[index], "--help") == 0) {
            print_help();
            return 0;
        }
        if (strcmp(argv[index], "-V") == 0 ||
            strcmp(argv[index], "--version") == 0) {
            puts(BANNER);
            return 0;
        }
        if (strcmp(argv[index], "--provider-path") == 0 && index + 1 < argc) {
            provider_path = argv[++index];
            continue;
        }
        if (strcmp(argv[index], "--samples") == 0 && index + 1 < argc &&
            parse_count(argv[index + 1], &sample_count)) {
            index++;
            continue;
        }
        fprintf(stderr, "ERROR [KPQC-BM:9209] reason=ARGUMENT_INVALID\n");
        return 2;
    }
    if (provider_path == NULL) {
        fprintf(stderr,
                "ERROR [KPQC-BM:9201] reason=PROVIDER_PATH_REQUIRED\n");
        return 2;
    }

    library_context = OSSL_LIB_CTX_new();
    if (library_context == NULL ||
        !OSSL_PROVIDER_set_default_search_path(library_context, provider_path))
        goto cleanup;
    default_provider = OSSL_PROVIDER_load(library_context, "default");
    kpqc_provider = OSSL_PROVIDER_load(library_context, "autobricks-kpqc");
    if (default_provider == NULL || kpqc_provider == NULL)
        goto cleanup;

    puts(BANNER);
    printf("headers=%s runtime=%s\n", OPENSSL_VERSION_TEXT,
           OpenSSL_version(OPENSSL_VERSION));
    printf("samples=%zu\n", sample_count);
    {
        static const char *signature_profiles[] = {
            "AIMer-128f", "AIMer-128s", "AIMer-192f", "AIMer-192s",
            "AIMer-256f", "AIMer-256s", "HAETAE-2", "HAETAE-3", "HAETAE-5"
        };
        static const char *kem_profiles[] = {
            "NTRUplus-768", "NTRUplus-864", "NTRUplus-1152",
            "SMAUG-T-1", "SMAUG-T-3", "SMAUG-T-5", "SMAUG-T-T"
        };
        size_t profile_index;
        for (profile_index = 0;
             profile_index < sizeof(signature_profiles) / sizeof(signature_profiles[0]);
             profile_index++)
            if (!benchmark_signature(library_context,
                                     signature_profiles[profile_index], sample_count))
                goto cleanup;
        for (profile_index = 0;
             profile_index < sizeof(kem_profiles) / sizeof(kem_profiles[0]);
             profile_index++)
            if (!benchmark_kem(library_context, kem_profiles[profile_index],
                               sample_count))
                goto cleanup;
    }
    puts("result=PASS");
    result = 0;

cleanup:
    if (result != 0)
        ERR_print_errors_fp(stderr);
    if (result != 0)
        fprintf(stderr,
                "ERROR [KPQC-BM:9210] reason=BENCHMARK_FAILED\n");
    OSSL_PROVIDER_unload(kpqc_provider);
    OSSL_PROVIDER_unload(default_provider);
    OSSL_LIB_CTX_free(library_context);
    return result;
}
