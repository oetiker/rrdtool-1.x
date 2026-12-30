/* Late failures must reach rrd_update_r callers with the original error. */
#include "rrd_tool.h"
#include <unistd.h>

static int failed;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%d: %s (%s)\n", __LINE__, #c, rrd_get_error()); failed = 1; } } while (0)

static int test_close(rrd_file_t *file)
{
    int rc = rrd_close(file);

    if (rc == 0 && !rrd_test_error()) {
        rrd_set_error("simulated close failure");
        return -1;
    }
    return rc;
}

static int test_smoother(rrd_t *rrd, unsigned long index,
                         unsigned long start, rrd_file_t *file)
{
    (void) rrd;
    (void) index;
    (void) start;
    (void) file;
    rrd_set_error("simulated smoothing failure");
    return -1;
}

#ifndef HAVE_MMAP
static int fail_header;
#define rrd_write(file, data, size) \
    (fail_header && (const void *) (data) == (file)->rrd->live_head ? \
     (ssize_t) -1 : rrd_write(file, data, size))
#endif
#define rrd_close test_close
#define apply_smoother test_smoother
#include "../src/rrd_update.c"
#undef rrd_write
#undef rrd_close
#undef apply_smoother

int main(void)
{
    const char *create_args[] = {
        "DS:a:GAUGE:120:0:U", "RRA:AVERAGE:0.5:1:2",
        "RRA:HWPREDICT:20:0.1:0.0035:5"
    };
    const char *updates[] = { "1300000060:42", "1300000120:43",
        "1300000180:44", "1300000240:45", "1300000300:46" };
    char path[] = "update-close-XXXXXX";
    int fd = mkstemp(path);

    if (fd < 0)
        return 1;
    CHECK(close(fd) == 0);
    CHECK(rrd_create_r(path, 60, 1300000000, 2, create_args) == 0);
    CHECK(rrd_update_r(path, NULL, 1, updates) == -1);
    CHECK(strcmp(rrd_get_error(), "simulated close failure") == 0);

#ifndef HAVE_MMAP
    rrd_clear_error();
    fail_header = 1;
    CHECK(rrd_update_r(path, NULL, 1, updates + 1) == -1);
    CHECK(strcmp(rrd_get_error(), "rrd_write live_head to rrd") == 0);
    fail_header = 0;
#endif

    /* Updating a full season schedules smoothing regardless of initial row. */
    CHECK(rrd_create_r(path, 60, 1300000000, 3, create_args) == 0);
    CHECK(rrd_update_r(path, NULL, 5, updates) == -1);
    CHECK(strcmp(rrd_get_error(), "simulated smoothing failure") == 0);
    CHECK(unlink(path) == 0);
    return failed;
}
