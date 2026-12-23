/* Earlier pkeyutl versions stream -rawin via DigestSignUpdate. AIMer and
 * HAETAE sign the entire message, so retain the original bytes until final. */
static void reset_message(struct operation_context *op)
{
    OPENSSL_clear_free(op->message, op->capacity);
    op->message = NULL;
    op->length = op->capacity = 0;
}

static int update_message(void *ctx, const unsigned char *data, size_t length)
{
    struct operation_context *op = ctx;
    if (!op || !op->key || (!data && length) || length > SIZE_MAX - op->length)
        return 0;
    if (!length)
        return 1;
    size_t need = op->length + length;
    if (need > op->capacity) {
        size_t next = op->capacity <= SIZE_MAX / 2 ? op->capacity * 2 : need;
        if (next < need)
            next = need;
        unsigned char *p = OPENSSL_clear_realloc(op->message, op->capacity, next);
        if (!p)
            return 0;
        op->message = p;
        op->capacity = next;
    }
    memcpy(op->message + op->length, data, length);
    op->length = need;
    return 1;
}

static void *duplicate_operation(void *ctx)
{
    struct operation_context *op = ctx;
    if (!op)
        return NULL;
    struct operation_context *copy = new_operation(op->provider, NULL);
    if (!copy)
        return NULL;
    copy->key = op->key;
    if (op->length && !update_message(copy, op->message, op->length)) {
        free(copy);
        return NULL;
    }
    return copy;
}

static int finish_sign(void *ctx, unsigned char *sig, size_t *length, size_t capacity)
{
    struct operation_context *op = ctx;
    return op && sign_message(op, sig, length, capacity,
                              op->length ? op->message : (const unsigned char *)"", op->length);
}

static int finish_verify(void *ctx, const unsigned char *sig, size_t length)
{
    struct operation_context *op = ctx;
    return op && verify_message(op, sig, length,
                                op->length ? op->message : (const unsigned char *)"", op->length);
}

