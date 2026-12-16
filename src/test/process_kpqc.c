#include "evp_fixture.h"
static int io(int fd, void *p, size_t n, int writing)
{
    unsigned char *b = p;
    while (n) {
        ssize_t r = writing ? write(fd, b, n) : read(fd, b, n);
        if (r <= 0)
            return 0;
        b += (size_t)r;
        n -= (size_t)r;
    }
    return 1;
}
static int send_blob(int fd, const unsigned char *p, size_t n)
{
    uint64_t s = n;
    return io(fd, &s, sizeof(s), 1) && io(fd, (void *)p, n, 1);
}
static unsigned char *recv_blob(int fd, size_t *n)
{
    uint64_t s;
    unsigned char *p;
    if (!io(fd, &s, sizeof(s), 0) || !s || s > 1048576)
        return NULL;
    *n = (size_t)s;
    p = OPENSSL_malloc(*n);
    if (!p || !io(fd, p, *n, 0)) {
        OPENSSL_free(p);
        return NULL;
    }
    return p;
}

static int send_key(int fd, const char *name, const unsigned char *pk, size_t n)
{
    return send_blob(fd, (const unsigned char *)name, strlen(name)) && send_blob(fd, pk, n);
}
static int matches(const char *expected, const unsigned char *data, size_t n)
{
    return strlen(expected) == n && !memcmp(expected, data, n);
}

static EVP_PKEY *recv_key(OSSL_LIB_CTX *ctx, int fd, const char *name)
{
    size_t n = 0, len = 0;
    unsigned char *declared = recv_blob(fd, &len), *pk = recv_blob(fd, &n);
    EVP_PKEY *key = NULL;
    if (declared && pk && matches(name, declared, len))
        key = import_pub(ctx, name, pk, n);
    OPENSSL_free(pk);
    OPENSSL_free(declared);
    return key;
}

static int signature(struct state *s, const char *name, int fd, int sender)
{
    size_t n = 0, sn = 0;
    EVP_PKEY *key = sender ? keygen(s->ctx, name) : recv_key(s->ctx, fd, name);
    if (!key)
        return 0;
    int ok = 0;
    if (sender) {
        unsigned char *pk = export_pub(key, &n), *sig = sign_transcript(s->ctx, key, msg, &sn);
        ok = pk && sig;
        if (ok && !strcmp(name, "AIMer-128f")) {
            int pipefd[2];
            ok = pipe(pipefd) == 0;
            if (ok) {
                ok = send_key(pipefd[1], "AIMer-128s", pk, n);
                close(pipefd[1]);
                EVP_PKEY *wrong = recv_key(s->ctx, pipefd[0], name);
                close(pipefd[0]);
                ok = ok && !wrong;
                EVP_PKEY_free(wrong);
            }
        }
        ok = ok && send_key(fd, name, pk, n) && send_blob(fd, sig, sn);
        OPENSSL_free(pk);
        OPENSSL_free(sig);
    } else {
        unsigned char altered[32], *sig = recv_blob(fd, &sn);
        memcpy(altered, msg, 32);
        altered[0] ^= 1;
        EVP_PKEY *other = keygen(s->ctx, name);
        if (sig && other && verify_transcript(s->ctx, key, msg, sig, sn) == 1 &&
            verify_transcript(s->ctx, key, altered, sig, sn) == 0 &&
            verify_transcript(s->ctx, other, msg, sig, sn) == 0) {
            sig[0] ^= 1;
            ok = verify_transcript(s->ctx, key, msg, sig, sn) == 0;
        }
        EVP_PKEY_free(other);
        OPENSSL_free(sig);
    }
    EVP_PKEY_free(key);
    return ok;
}
static int derive(const unsigned char *ss, size_t ssn, const unsigned char *ct, size_t ctn,
                  unsigned char out[32])
{
    EVP_MD_CTX *m = EVP_MD_CTX_new();
    unsigned int n = 0;
    int ok =
        m && EVP_DigestInit_ex(m, EVP_sha256(), NULL) > 0 &&
        EVP_DigestUpdate(m, "Autobricks-KpqC-1.0.3", sizeof("Autobricks-KpqC-1.0.3")) > 0 &&
        EVP_DigestUpdate(m, ss, ssn) > 0 && EVP_DigestUpdate(m, ct, ctn) > 0 &&
        EVP_DigestFinal_ex(m, out, &n) > 0 && n == 32;
    EVP_MD_CTX_free(m);
    return ok;
}
static int seal(const unsigned char key[32], unsigned char iv[12], unsigned char **out,
                size_t *outn, unsigned char tag[16])
{
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    int n = 0, total = 0;
    *out = OPENSSL_malloc(sizeof(msg) - 1);
    int ok = c && *out && RAND_bytes(iv, 12) > 0 &&
             EVP_EncryptInit_ex(c, EVP_aes_256_gcm(), NULL, NULL, NULL) > 0 &&
             EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_SET_IVLEN, 12, NULL) > 0 &&
             EVP_EncryptInit_ex(c, NULL, NULL, key, iv) > 0 &&
             EVP_EncryptUpdate(c, *out, &n, msg, sizeof(msg) - 1) > 0;
    if (ok) {
        total = n;
        ok = EVP_EncryptFinal_ex(c, *out + total, &n) > 0;
        total += n;
    }
    if (ok)
        ok = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_GET_TAG, 16, tag) > 0;
    *outn = (size_t)total;
    EVP_CIPHER_CTX_free(c);
    if (!ok) {
        OPENSSL_free(*out);
        *out = NULL;
    }
    return ok;
}
static int open_message(const unsigned char key[32], const unsigned char iv[12],
                        const unsigned char *in, size_t inn, const unsigned char tag[16],
                        int reject)
{
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    unsigned char *out = OPENSSL_malloc(inn + 1);
    int n = 0, total = 0;
    int ok = c && out && EVP_DecryptInit_ex(c, EVP_aes_256_gcm(), NULL, NULL, NULL) > 0 &&
             EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_SET_IVLEN, 12, NULL) > 0 &&
             EVP_DecryptInit_ex(c, NULL, NULL, key, iv) > 0 &&
             EVP_DecryptUpdate(c, out, &n, in, (int)inn) > 0;
    if (ok && EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_SET_TAG, 16, (void *)tag) > 0) {
        total = n;
        int verified = EVP_DecryptFinal_ex(c, out + total, &n);
        total += n;
        ok = reject ? verified == 0
                    : verified == 1 && (size_t)total == sizeof(msg) - 1 &&
                          !CRYPTO_memcmp(out, msg, sizeof(msg) - 1);
    } else
        ok = 0;
    OPENSSL_clear_free(out, inn + 1);
    EVP_CIPHER_CTX_free(c);
    return ok;
}
static int transcript(const unsigned char *ct, size_t ctn, const unsigned char *encrypted,
                      size_t en, const unsigned char iv[12], const unsigned char tag[16],
                      unsigned char out[32])
{
    EVP_MD_CTX *m = EVP_MD_CTX_new();
    unsigned int n = 0;
    int ok = m && EVP_DigestInit_ex(m, EVP_sha256(), NULL) > 0 &&
             EVP_DigestUpdate(m, ct, ctn) > 0 && EVP_DigestUpdate(m, encrypted, en) > 0 &&
             EVP_DigestUpdate(m, iv, 12) > 0 && EVP_DigestUpdate(m, tag, 16) > 0 &&
             EVP_DigestFinal_ex(m, out, &n) > 0 && n == 32;
    EVP_MD_CTX_free(m);
    return ok;
}

static int reject_ciphertexts(EVP_PKEY_CTX *c, const char *name, unsigned char *ct, size_t n,
                              const unsigned char *expected, size_t len)
{
    unsigned char *other = OPENSSL_malloc(len);
    if (!other)
        return 0;
    size_t used = len;
    ct[0] ^= 1;
    int result = EVP_PKEY_decapsulate(c, other, &used, ct, n);
    ct[0] ^= 1;
    int ok = !strncmp(name, "NTRUplus", 8)
                 ? result == 0
                 : result == 1 && used == len && CRYPTO_memcmp(other, expected, len) != 0;
    used = len;
    ok = ok && EVP_PKEY_decapsulate(c, other, &used, ct, n - 1) == 0;
    OPENSSL_clear_free(other, len);
    return ok;
}
static int kem_a(struct state s, const char *alg, const char *name, int outfd, int infd)
{
    EVP_PKEY *k = NULL, *signer = NULL;
    EVP_PKEY_CTX *c = NULL;
    unsigned char *pk = NULL, *ct = NULL, *ss = NULL, *encrypted = NULL, *sig = NULL;
    unsigned char key[32], iv[12], tag[16], td[32];
    size_t pkn = 0, ctn = 0, ssn = 0, en = 0, sn = 0;
    int ok = 0;
    k = keygen(s.ctx, name);
    pk = k ? export_pub(k, &pkn) : NULL;
    if (!pk || !send_key(outfd, name, pk, pkn))
        goto out;
    ct = recv_blob(infd, &ctn);
    encrypted = recv_blob(infd, &en);
    if (!ct || !encrypted || !io(infd, iv, 12, 0) || !io(infd, tag, 16, 0))
        goto out;
    signer = recv_key(s.ctx, infd, alg);
    sig = recv_blob(infd, &sn);
    if (!sig || !signer || !transcript(ct, ctn, encrypted, en, iv, tag, td) ||
        verify_transcript(s.ctx, signer, td, sig, sn) != 1)
        goto out;
    sig[0] ^= 1;
    if (verify_transcript(s.ctx, signer, td, sig, sn) != 0)
        goto out;
    c = EVP_PKEY_CTX_new_from_pkey(s.ctx, k, PROP);
    if (!c || EVP_PKEY_decapsulate_init(c, NULL) <= 0 ||
        EVP_PKEY_decapsulate(c, NULL, &ssn, ct, ctn) <= 0)
        goto out;
    ss = OPENSSL_malloc(ssn);
    if (!ss || EVP_PKEY_decapsulate(c, ss, &ssn, ct, ctn) <= 0 ||
        !reject_ciphertexts(c, name, ct, ctn, ss, ssn) || !derive(ss, ssn, ct, ctn, key) ||
        !open_message(key, iv, encrypted, en, tag, 0))
        goto out;
    tag[0] ^= 1;
    if (!open_message(key, iv, encrypted, en, tag, 1))
        goto out;
    ok = 1;
out:
    OPENSSL_cleanse(key, 32);
    OPENSSL_cleanse(td, 32);
    OPENSSL_clear_free(ss, ssn);
    OPENSSL_free(sig);
    OPENSSL_free(encrypted);
    OPENSSL_free(ct);
    OPENSSL_free(pk);
    EVP_PKEY_CTX_free(c);
    EVP_PKEY_free(signer);
    EVP_PKEY_free(k);
    return ok;
}
static int kem_b(struct state s, const char *alg, const char *name, int infd, int outfd)
{
    EVP_PKEY *k = NULL, *signer = NULL;
    EVP_PKEY_CTX *c = NULL;
    unsigned char *ct = NULL, *ss = NULL, *encrypted = NULL, *sigpk = NULL,
                  *sig = NULL;
    unsigned char key[32], iv[12], tag[16], td[32];
    size_t ctn = 0, ssn = 0, en = 0, sigpkn = 0, sn = 0;
    int ok = 0;
    k = recv_key(s.ctx, infd, name);
    c = k ? EVP_PKEY_CTX_new_from_pkey(s.ctx, k, PROP) : NULL;
    if (!c || EVP_PKEY_encapsulate_init(c, NULL) <= 0 ||
        EVP_PKEY_encapsulate(c, NULL, &ctn, NULL, &ssn) <= 0)
        goto out;
    ct = OPENSSL_malloc(ctn);
    ss = OPENSSL_malloc(ssn);
    signer = keygen(s.ctx, alg);
    sigpk = signer ? export_pub(signer, &sigpkn) : NULL;
    if (!ct || !ss || !signer || !sigpk || EVP_PKEY_encapsulate(c, ct, &ctn, ss, &ssn) <= 0 ||
        !derive(ss, ssn, ct, ctn, key) || !seal(key, iv, &encrypted, &en, tag) ||
        !transcript(ct, ctn, encrypted, en, iv, tag, td) ||
        (sig = sign_transcript(s.ctx, signer, td, &sn)) == NULL || !send_blob(outfd, ct, ctn) ||
        !send_blob(outfd, encrypted, en) || !io(outfd, iv, 12, 1) || !io(outfd, tag, 16, 1) ||
        !send_key(outfd, alg, sigpk, sigpkn) || !send_blob(outfd, sig, sn))
        goto out;
    ok = 1;
out:
    OPENSSL_cleanse(key, 32);
    OPENSSL_cleanse(td, 32);
    OPENSSL_clear_free(ss, ssn);
    OPENSSL_clear_free(sig, sn);
    OPENSSL_free(sigpk);
    OPENSSL_free(encrypted);
    OPENSSL_free(ct);
    EVP_PKEY_CTX_free(c);
    EVP_PKEY_free(signer);
    EVP_PKEY_free(k);
    return ok;
}

#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)
int main(int argc, char **argv)
{
    if (argc != 7)
        return 2;
    int sender = !strcmp(argv[1], "sender"), fd = atoi(argv[6]);
    const char *runtime = OpenSSL_version(OPENSSL_VERSION);
    char version[64];
    if (sscanf(runtime, "OpenSSL %63s", version) != 1)
        return 1;
    printf("%s=%s\n", argv[1], version);
    if (strcmp(version, argv[3]) || strcmp(runtime, OPENSSL_VERSION_TEXT))
        return 1;
    struct state s;
    if (!load(&s, argv[2]))
        return 1;
    char *module = NULL;
    OSSL_PARAM params[] = {OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_VERSION, &module, 0),
                           OSSL_PARAM_END};
    int ok = OSSL_PROVIDER_get_params(s.kpqc, params) && module &&
             !strcmp(module, STRINGIFY(AUTOBRICKS_KPQC_VERSION));
    if (ok) {
        if (!strcmp(argv[5], "-"))
            ok = signature(&s, argv[4], fd, sender);
        else
            ok = sender ? kem_b(s, argv[4], argv[5], fd, fd)
                        : kem_a(s, argv[4], argv[5], fd, fd);
    }
    unload(&s);
    return !ok;
}
