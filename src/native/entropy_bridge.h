#ifndef AUTOBRICKS_KPQC_ENTROPY_BRIDGE_H
#define AUTOBRICKS_KPQC_ENTROPY_BRIDGE_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef int (*kpqc_entropy_callback)(void *context, uint8_t *output,
                                     size_t output_length);

typedef struct {
    kpqc_entropy_callback callback;
    void *context;
    int failed;
} kpqc_entropy_state;

#define KPQC_ENTROPY_BRIDGE(NAME)                                               \
    static _Thread_local kpqc_entropy_state NAME##_entropy;                     \
    static void NAME##_entropy_begin(kpqc_entropy_callback callback,            \
                                     void *context)                             \
    {                                                                           \
        NAME##_entropy.callback = callback;                                     \
        NAME##_entropy.context = context;                                       \
        NAME##_entropy.failed = callback == NULL;                               \
    }                                                                           \
    static int NAME##_entropy_fill(uint8_t *output, size_t output_length)       \
    {                                                                           \
        if (output == NULL || NAME##_entropy.callback == NULL ||                \
            NAME##_entropy.callback(NAME##_entropy.context, output,             \
                                    output_length) != 1) {                       \
            if (output != NULL)                                                 \
                memset(output, 0, output_length);                               \
            NAME##_entropy.failed = 1;                                          \
            return -1;                                                          \
        }                                                                       \
        return 0;                                                               \
    }                                                                           \
    static int NAME##_entropy_end(void)                                         \
    {                                                                           \
        int failed = NAME##_entropy.failed;                                     \
        NAME##_entropy.callback = NULL;                                         \
        NAME##_entropy.context = NULL;                                          \
        NAME##_entropy.failed = 0;                                              \
        return failed ? -1 : 0;                                                 \
    }

#endif
