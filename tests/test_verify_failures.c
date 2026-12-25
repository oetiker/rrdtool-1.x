/* Exercise rrdtool verify when memory runs out or the file cannot be read. */
#include "rrd_tool.h"

static int fail_allocation, fail_seek, read_error;
static int failed;

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); failed = 1; } } while (0)

static void *test_malloc(size_t size)
{
    return fail_allocation ? NULL : malloc(size);
}

static void *test_calloc(size_t count, size_t size)
{
    return fail_allocation ? NULL : calloc(count, size);
}

static int test_seek(rrd_file_t *file, off_t offset, int whence)
{
    (void) file;
    (void) offset;
    (void) whence;
    return fail_seek;
}

static ssize_t test_read(rrd_file_t *file, void *buffer, size_t count)
{
    (void) file;
    (void) buffer;
    (void) count;
    if (read_error)
        rrd_set_error("injected archive read failure");
    return -1;
}

#define malloc test_malloc
#define calloc test_calloc
#define rrd_read test_read
#define rrd_seek test_seek
#include "../src/rrd_cli_verify.c"
#undef malloc
#undef calloc
#undef rrd_read
#undef rrd_seek

int main(void)
{
    verify_output_t out = {0, "fixture"};
    stat_head_t header = {0};
    rra_def_t archive = {0};
    rrd_file_t file = {0};
    rrd_t rrd;

    rrd_init(&rrd);
    rrd.stat_head = &header;
    rrd.rra_def = &archive;
    header.ds_cnt = header.rra_cnt = archive.row_cnt = 1;
    rrd_clear_error();
    fail_allocation = 1;
    check_sources(&out, &rrd);
    CHECK(out.errors == 1, "check_sources allocation failure: %lu errors\n", out.errors);
    CHECK(count_values(&out, &rrd, &file) == NULL && out.errors == 2, "count_values allocation failure: %lu errors\n", out.errors);
    fail_allocation = 0;
    if (sizeof(unsigned long) == sizeof(size_t)) {
        header.ds_cnt = (size_t) -1 / sizeof(value_counts_t) + 1;
        CHECK(count_values(&out, &rrd, &file) == NULL && out.errors == 3, "count_values size overflow: %lu errors\n", out.errors);
        header.ds_cnt = 1;
    }
    for (int mode = 0; mode < 3; mode++) {
        fail_seek = mode == 0;
        read_error = mode == 2;
        out.errors = 0;
        rrd_clear_error();
        CHECK(count_values(&out, &rrd, &file) == NULL && out.errors == 1 && !rrd_test_error(), "count_values I/O failure mode %d: %lu errors, '%s'\n", mode, out.errors, rrd_get_error());
    }
    return failed;
}
