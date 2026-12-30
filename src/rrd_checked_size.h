/* Checked arithmetic for RRD file offsets and allocation sizes. */
#ifndef RRD_CHECKED_SIZE_H
#define RRD_CHECKED_SIZE_H

#include <stddef.h>

#ifndef RRD_HAVE_OVERFLOW_BUILTINS
#if defined(__has_builtin)
#define RRD_HAVE_OVERFLOW_BUILTINS (__has_builtin(__builtin_mul_overflow) && \
                                    __has_builtin(__builtin_add_overflow))
#elif defined(__GNUC__) && __GNUC__ >= 5
#define RRD_HAVE_OVERFLOW_BUILTINS 1
#else
#define RRD_HAVE_OVERFLOW_BUILTINS 0
#endif
#endif

#if defined(__GNUC__)
#define RRD_CHECK_SIZE_RESULT __attribute__((warn_unused_result))
#else
#define RRD_CHECK_SIZE_RESULT
#endif

/* Return nonzero on overflow and leave *out unchanged. Callers can update
 * an accumulator in place. The builtins write a result even on failure. */
static inline RRD_CHECK_SIZE_RESULT int rrd_mul_overflow(
    size_t a,
    size_t b,
    size_t *out)
{
    size_t result;

#if RRD_HAVE_OVERFLOW_BUILTINS
    if (__builtin_mul_overflow(a, b, &result))
        return 1;
#else
    if (b != 0 && a > (size_t) -1 / b)
        return 1;
    result = a * b;
#endif
    *out = result;
    return 0;
}

static inline RRD_CHECK_SIZE_RESULT int rrd_add_overflow(
    size_t a,
    size_t b,
    size_t *out)
{
    size_t result;

#if RRD_HAVE_OVERFLOW_BUILTINS
    if (__builtin_add_overflow(a, b, &result))
        return 1;
#else
    if (a > (size_t) -1 - b)
        return 1;
    result = a + b;
#endif
    *out = result;
    return 0;
}

#undef RRD_CHECK_SIZE_RESULT
#endif
