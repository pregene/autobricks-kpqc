#include "../provider/profiles.h"
/* One blocking TLS endpoint. The runner owns the socket pair and test credentials. */
#include <openssl/core_names.h>
#include <openssl/err.h>
#include <openssl/provider.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "provider/pqc.h"
#include <unistd.h>

#define STR1(v) #v
#define STR(v) STR1(v)
#define REQUIRE(expr)                                                                          \
    do {                                                                                       \
        if (!(expr)) {                                                                         \
            fprintf(stderr, "[MTLS][FAIL] role=%s line=%d check=%s\n", role, __LINE__, #expr); \
            ERR_print_errors_fp(stderr);                                                       \
            goto done;                                                                         \
        }                                                                                      \
    } while (0)

static int password(char *buffer, int capacity, int writing, void *unused)
{
    (void)unused;
    if (writing)
        return 0;
    FILE *f = fopen("passphrase", "r");
    if (!f)
        return 0;
    int ok = fgets(buffer, capacity, f) != NULL;
    fclose(f);
    return ok ? (int)strcspn(buffer, "\n") : 0;
}

struct expected_identifiers {
    int key;
    int signature;
};

/* Keep stock verification mandatory. Apply the selected signature policy
 * to every certificate while OpenSSL is still authenticating the peer. */
static int verify_profile(int valid, X509_STORE_CTX *store)
{
    if (!valid)
        return 0;
    SSL *ssl = X509_STORE_CTX_get_ex_data(store, SSL_get_ex_data_X509_STORE_CTX_idx());
    const struct expected_identifiers *ids = ssl ? SSL_get_app_data(ssl) : NULL;
    X509 *cert = X509_STORE_CTX_get_current_cert(store);
    ASN1_OBJECT *key_oid = NULL;
    if (!ids || !cert ||
        !X509_PUBKEY_get0_param(&key_oid, NULL, NULL, NULL, X509_get_X509_PUBKEY(cert)) ||
        OBJ_obj2nid(key_oid) != ids->key || X509_get_signature_nid(cert) != ids->signature) {
        X509_STORE_CTX_set_error(store, X509_V_ERR_APPLICATION_VERIFICATION);
        return 0;
    }
    return 1;
}

static int receive(SSL *ssl, const void *message, size_t length)
{
    unsigned char data[4096];
    const unsigned char *expected = message;
    while (length > 0) {
        size_t n = 0, want = length < sizeof(data) ? length : sizeof(data);
        if (SSL_read_ex(ssl, data, want, &n) != 1 || !n || memcmp(data, expected, n))
            return 0;
        expected += n;
        length -= n;
    }
    return 1;
}

/* Each endpoint independently derives the exact bytes for both directions.
 * The largest payload crosses a TLS record boundary. */
#define ROUNDS 1000
static int exchange_binary(SSL *ssl, int server, size_t *bytes)
{
    static const size_t lengths[] = {16, 256, 1024, 4096, 16385};
    unsigned char payload[16385];
    *bytes = 0;
    for (unsigned int round = 0; round < ROUNDS; ++round) {
        size_t length = lengths[round % (sizeof(lengths) / sizeof(*lengths))];
        for (int reply = 0; reply <= 1; ++reply) {
            payload[0] = (unsigned char)reply;
            payload[1] = (unsigned char)(round >> 8);
            payload[2] = (unsigned char)round;
            for (size_t i = 3; i < length; ++i)
                payload[i] = (unsigned char)(i + round + 127 * reply);
            if (server == reply) {
                size_t written = 0;
                if (SSL_write_ex(ssl, payload, length, &written) != 1 || written != length)
                    return 0;
            } else if (!receive(ssl, payload, length)) {
                return 0;
            }
        }
        *bytes += length;
    }
    return 1;
}

/* Check the rejecting side's actual TLS reason, never a generic nonzero exit. */
static const char *rejection(SSL *ssl)
{
    unsigned long error = ERR_peek_last_error();
    if (ERR_GET_LIB(error) != ERR_LIB_SSL)
        return NULL;
    switch (ERR_GET_REASON(error)) {
    case SSL_R_PEER_DID_NOT_RETURN_A_CERTIFICATE:
        return "missing-client";
    case SSL_R_NO_SUITABLE_KEY_SHARE:
    case SSL_R_NO_SHARED_GROUPS:
        return "classical-only";
    case SSL_R_CERTIFICATE_VERIFY_FAILED:
        switch (SSL_get_verify_result(ssl)) {
        case X509_V_ERR_HOSTNAME_MISMATCH:
            return "wrong-name";
        case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY:
            return "wrong-root";
        case X509_V_ERR_APPLICATION_VERIFICATION:
            return "wrong-oid";
        }
    }
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc != 9)
        return 2;
    const char *role = argv[1], *scenario = argv[7];
    int server = strcmp(role, "server") == 0;
    int ml_dsa = strncmp(argv[4], "mldsa", 5) == 0;
    int code = 1;
#if OPENSSL_VERSION_MINOR < 5
    OSSL_PROVIDER *pqc = NULL;
#endif
    SSL_CTX *ctx = NULL;
    SSL *ssl = NULL;
    OSSL_PROVIDER *base = NULL, *kpqc = NULL;
    char *version = NULL, *provider_name = NULL;
    OSSL_PARAM info[] = {OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_NAME, &provider_name, 0),
                         OSSL_PARAM_utf8_ptr(OSSL_PROV_PARAM_VERSION, &version, 0),
                         OSSL_PARAM_END};
    OSSL_PARAM options[] = {OSSL_PARAM_utf8_string("kpqc-test-mtls", "yes", 0), OSSL_PARAM_END};
    signal(SIGPIPE, SIG_IGN);
    alarm(30);
    REQUIRE(!strcmp(OPENSSL_VERSION_STR, argv[3]) &&
            !strcmp(OpenSSL_version(OPENSSL_VERSION_STRING), argv[3]));
    REQUIRE(OSSL_PROVIDER_set_default_search_path(NULL, argv[2]));
    base = OSSL_PROVIDER_load(NULL, "default");
#if OPENSSL_VERSION_MINOR < 5
    pqc = load_pqc(NULL);
    REQUIRE(pqc);
#endif
    kpqc = ml_dsa ? OSSL_PROVIDER_load(NULL, "autobricks-kpqc")
                  : OSSL_PROVIDER_load_ex(NULL, "autobricks-kpqc", options);
    REQUIRE(base && kpqc && OSSL_PROVIDER_get_params(kpqc, info) && version &&
            !strcmp(version, STR(AUTOBRICKS_KPQC_VERSION)) && provider_name &&
            !strcmp(provider_name, ml_dsa ? "Autobricks KpqC" :
                                           "Autobricks KpqC [TEST ONLY]"));
    ctx = SSL_CTX_new(TLS_method());
    REQUIRE(ctx && SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION) &&
            SSL_CTX_set_max_proto_version(ctx, TLS1_3_VERSION));
    REQUIRE(SSL_CTX_set_num_tickets(ctx, 0));
    const char *group =
        !server && !strcmp(scenario, "classical-only") ? "X25519" : "X25519MLKEM768";
    REQUIRE(SSL_CTX_set1_groups_list(ctx, group));
    REQUIRE(SSL_CTX_set1_sigalgs_list(ctx, argv[4]));
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER | (server ? SSL_VERIFY_FAIL_IF_NO_PEER_CERT : 0),
                       verify_profile);
    REQUIRE(X509_VERIFY_PARAM_set_flags(
        SSL_CTX_get0_param(ctx), X509_V_FLAG_X509_STRICT | X509_V_FLAG_CHECK_SS_SIGNATURE));
    int wrong = !strcmp(scenario, server ? "untrusted-client" : "untrusted-server");
    REQUIRE(SSL_CTX_load_verify_file(ctx, wrong ? "other.pem" : "root.pem"));
    SSL_CTX_set_default_passwd_cb(ctx, password);
    if (server || strcmp(scenario, "missing-client")) {
        REQUIRE(SSL_CTX_use_certificate_chain_file(ctx, server ? "server.pem" : "client.pem"));
        REQUIRE(SSL_CTX_use_PrivateKey_file(ctx, server ? "server.key" : "client.key",
                                            SSL_FILETYPE_PEM));
        REQUIRE(SSL_CTX_check_private_key(ctx));
    }
    ssl = SSL_new(ctx);
    REQUIRE(ssl && SSL_set_fd(ssl, atoi(argv[8])));
    int nid = OBJ_txt2nid(server && !strcmp(scenario, "wrong-oid") ? argv[6] : argv[5]);
    struct expected_identifiers ids = {nid, nid};
    if (!strcmp(argv[4], "HAETAE-2"))
        ids.signature = OBJ_txt2nid(HAETAE_SIGNATURE_2);
    else if (!strcmp(argv[4], "HAETAE-3"))
        ids.signature = OBJ_txt2nid(HAETAE_SIGNATURE_3);
    else if (!strcmp(argv[4], "HAETAE-5"))
        ids.signature = OBJ_txt2nid(HAETAE_SIGNATURE_5);
    REQUIRE(ids.key != NID_undef && ids.signature != NID_undef && SSL_set_app_data(ssl, &ids));
    const char *expected =
        server ? "client" : (!strcmp(scenario, "wrong-name") ? "other" : "server");
    SSL_set_hostflags(ssl, X509_CHECK_FLAG_NEVER_CHECK_SUBJECT);
    REQUIRE(SSL_set1_host(ssl, expected));
    ERR_clear_error();
    int result = server ? SSL_accept(ssl) : SSL_connect(ssl);
    if (result != 1) {
        const char *why = rejection(ssl);
        if (!strcmp(scenario, "ok")) {
            ERR_print_errors_fp(stderr);
            goto done;
        }
        puts(why ? why : "peer-abort");
        code = 0;
        goto done;
    }
    const char *negotiated = SSL_get0_group_name(ssl);
    const char *scheme = NULL;
    REQUIRE(SSL_version(ssl) == TLS1_3_VERSION && !SSL_session_reused(ssl));
    REQUIRE(SSL_get_verify_result(ssl) == X509_V_OK && SSL_get0_peer_certificate(ssl));
    REQUIRE(negotiated && !strcmp(negotiated, "X25519MLKEM768"));
#ifdef SSL_get0_peer_signature_name
    REQUIRE(SSL_get0_peer_signature_name(ssl, &scheme));
#else
    int peer_nid = NID_undef;
    REQUIRE(SSL_get_peer_signature_type_nid(ssl, &peer_nid) == 1);
    scheme = OBJ_nid2sn(peer_nid);
#endif
    REQUIRE(scheme && !strcmp(scheme, argv[4]));
    REQUIRE(sk_X509_num(SSL_get0_verified_chain(ssl)) == 3);
    if (strcmp(scenario, "ok")) {
        /* TLS 1.3 clients can finish locally before receiving the server alert. */
        unsigned char unexpected;
        REQUIRE(!server && SSL_read(ssl, &unexpected, 1) <= 0);
        puts("peer-abort");
    } else {
        if (server) {
            REQUIRE(receive(ssl, "ping", 4) && SSL_write(ssl, "pong", 4) == 4);
        } else {
            REQUIRE(SSL_write(ssl, "ping", 4) == 4 && receive(ssl, "pong", 4));
        }
        size_t bytes = 0;
        if (ml_dsa)
            REQUIRE(exchange_binary(ssl, server, &bytes));
        int shutdown = SSL_shutdown(ssl);
        REQUIRE(shutdown == 1 || (shutdown == 0 && SSL_shutdown(ssl) == 1));
        printf("TLSv1.3 %s %s %s", negotiated, scheme, SSL_get_cipher_name(ssl));
        if (ml_dsa) {
            X509 *peer = SSL_get0_peer_certificate(ssl);
            const ASN1_BIT_STRING *sig = NULL;
            X509_get0_signature(&sig, NULL, peer);
            REQUIRE(sig && X509_get0_pubkey_bitstr(peer) && X509_get0_pubkey(peer));
            printf(" security_bits=%d public_bytes=%d signature_bytes=%d"
                   " messages_each_way=%d bytes_each_way=%zu",
                   EVP_PKEY_get_security_bits(X509_get0_pubkey(peer)),
                   ASN1_STRING_length(X509_get0_pubkey_bitstr(peer)),
                   ASN1_STRING_length(sig), ROUNDS, bytes);
        }
        putchar('\n');
    }
    code = 0;
done:
    SSL_free(ssl);
    SSL_CTX_free(ctx);
    OSSL_PROVIDER_unload(kpqc);
#if OPENSSL_VERSION_MINOR < 5
    OSSL_PROVIDER_unload(pqc);
#endif
    OSSL_PROVIDER_unload(base);
    return code;
}
