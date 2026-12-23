/* TC-039: pkeyutl lacks -encap and -decap before OpenSSL 3.5. */
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/provider.h>
#include <stdio.h>
#include <string.h>

static int password(char *buf, int size, int writing, void *unused)
{
    (void)unused;
    if (writing)
        return 0;
    FILE *f = fopen("passphrase", "r");
    if (!f)
        return 0;
    int ok = fgets(buf, size, f) != NULL;
    fclose(f);
    return ok ? (int)strcspn(buf, "\n") : 0;
}

int main(int argc, char **argv)
{
    if (argc != 3 || !OSSL_PROVIDER_set_default_search_path(NULL, argv[1]))
        return 2;
    OSSL_PROVIDER *base = OSSL_PROVIDER_load(NULL, "default");
    OSSL_PROVIDER *kpqc = OSSL_PROVIDER_load(NULL, "autobricks-kpqc");
    BIO *pubfile = BIO_new_file("from-cert.pub", "r");
    BIO *keyfile = BIO_new_file(argv[2], "r");
    EVP_PKEY *pub = pubfile ? PEM_read_bio_PUBKEY(pubfile, NULL, NULL, NULL) : NULL;
    EVP_PKEY *key = keyfile ? PEM_read_bio_PrivateKey(keyfile, NULL, password, NULL) : NULL;
    EVP_PKEY_CTX *enc = pub ? EVP_PKEY_CTX_new_from_pkey(NULL, pub, NULL) : NULL;
    EVP_PKEY_CTX *dec = key ? EVP_PKEY_CTX_new_from_pkey(NULL, key, NULL) : NULL;
    unsigned char *ct = NULL, a[32], b[32];
    size_t n = 0, m = 0, len = sizeof(b);
    int ok = base && kpqc && enc && dec && EVP_PKEY_get0_provider(pub) == kpqc &&
             EVP_PKEY_get0_provider(key) == kpqc &&
             EVP_PKEY_encapsulate_init(enc, NULL) > 0 &&
             EVP_PKEY_decapsulate_init(dec, NULL) > 0 &&
             EVP_PKEY_encapsulate(enc, NULL, &n, NULL, &m) > 0 && n && m == sizeof(a) &&
             (ct = OPENSSL_malloc(n)) && EVP_PKEY_encapsulate(enc, ct, &n, a, &m) > 0 &&
             EVP_PKEY_decapsulate(dec, b, &len, ct, n) > 0 &&
             m == sizeof(a) && len == m && !CRYPTO_memcmp(a, b, m);
    if (!ok)
        ERR_print_errors_fp(stderr);
    OPENSSL_cleanse(a, sizeof(a));
    OPENSSL_cleanse(b, sizeof(b));
    OPENSSL_free(ct);
    EVP_PKEY_CTX_free(enc);
    EVP_PKEY_CTX_free(dec);
    EVP_PKEY_free(pub);
    EVP_PKEY_free(key);
    BIO_free(pubfile);
    BIO_free(keyfile);
    OSSL_PROVIDER_unload(kpqc);
    OSSL_PROVIDER_unload(base);
    return ok ? 0 : 1;
}

