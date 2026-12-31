#include "rrd_tool.h"
#include "rrd_checked_size.h"
#include "rrd_strtod.h"
#include "rrd_snprintf.h"
#include <limits.h>

/* One line per assertion so failure-only code adds no uncovered lines. */
#define CHECK(c, msg) do { if (!(c)) { fprintf(stderr, "%s\n", msg); failed = 1; } } while (0)

int main(void)
{
    const char *numbers[] = {
        "1e99999999999999999999999", "1e-2147483647",
        "1.00e-2147483647", "1e2147483647", "1e4294967297"
    };
    char formatted[64];
    int failed = 0;
    const size_t limit = (size_t) -1;
    size_t rows = limit - 1;
    size_t bytes = limit / 2;

    CHECK(!rrd_add_overflow(rows, 1, &rows) && rows == limit,
          "last representable row count");
    CHECK(rrd_add_overflow(rows, 1, &rows) && rows == limit,
          "failed addition changed the accumulated row count");
    CHECK(!rrd_mul_overflow(bytes, 2, &bytes) && bytes == limit - 1,
          "last representable even byte count");
    CHECK(rrd_mul_overflow(bytes, 2, &bytes) && bytes == limit - 1,
          "failed multiplication changed the byte count");
    CHECK(!rrd_mul_overflow(limit, 0, &bytes) && bytes == 0,
          "zero-length array");

    for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++) {
        errno = 0;
        CHECK(rrd_strtod(numbers[i], NULL) == HUGE_VAL && errno == ERANGE, numbers[i]);
    }
    CHECK(rrd_snprintf(formatted, sizeof(formatted), "%lld", LLONG_MIN) == 20, "LLONG_MIN length");
    CHECK(strcmp(formatted, "-9223372036854775808") == 0, "LLONG_MIN text");
    return failed;
}
