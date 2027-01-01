/* rrd_resize() ignored failed reads and writes and left a wrong resize.rrd.
 * With mmap they hardly ever fail, so compile the implementation with
 * functions that fail on demand. */
#include "rrd_tool.h"
#include <unistd.h>

enum fault { NONE, READ_ERROR, SHORT_READ, WRITE_ERROR, SEEK_ERROR, CLOSE_ERROR };
static enum fault fault;
static int failed, calls, fail_at;

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%d: %s (%s)\n", __LINE__, #c, rrd_get_error()); failed = 1; } } while (0)

static int hit(enum fault f)
{
    return fault == f && ++calls == fail_at;
}

static ssize_t test_read(rrd_file_t *file, void *buf, size_t count)
{
    if (hit(READ_ERROR)) {
        errno = EIO;
        return -1;
    }
    if (hit(SHORT_READ))
        return 0;
    return rrd_read(file, buf, count);
}

static ssize_t test_write(rrd_file_t *file, const void *buf, size_t count)
{
    if (hit(WRITE_ERROR)) {
        errno = ENOSPC;
        return -1;
    }
    return rrd_write(file, buf, count);
}

static off_t test_seek(rrd_file_t *file, off_t off, int whence)
{
    if (hit(SEEK_ERROR)) {
        rrd_set_error("lseek: test");
        return 1;
    }
    return rrd_seek(file, off, whence);
}

static int test_close(rrd_file_t *file)
{
    int rc = rrd_close(file);

    if (hit(CLOSE_ERROR)) {
        rrd_set_error("close: test");
        return -1;
    }
    return rc;
}

#define rrd_read test_read
#define rrd_write test_write
#define rrd_seek test_seek
#define rrd_close test_close
#include "../src/rrd_resize.c"
#undef rrd_read
#undef rrd_write
#undef rrd_seek
#undef rrd_close

/* make call number AT of the kind F fail; 0: none */
static int resize(const char *how, const char *rows, enum fault f, int at)
{
    const char *argv[] = { "resize", "in.rrd", "1", how, rows };

    fault = f;
    fail_at = at;
    calls = 0;
    rrd_clear_error();
    return rrd_resize(5, argv);
}

/* every call of the kind F must matter, the first as well as the last */
static void all_calls(const char *how, const char *rows, enum fault f,
                      const char *text)
{
    int       at, count;

    CHECK(resize(how, rows, f, 0) == 0 && !rrd_test_error());
    CHECK(access("resize.rrd", F_OK) == 0 && unlink("resize.rrd") == 0);
    count = calls;
    CHECK(count > 0);
    for (at = 1; at <= count; at++) {
        int       rc = resize(how, rows, f, at);

        if (rc != -1 || strstr(rrd_get_error(), text) == NULL
            || access("resize.rrd", F_OK) == 0) {
            fprintf(stderr, "%s, fault %d in call %d of %d: rc %d, '%s'\n",
                    how, (int) f, at, count, rc, rrd_get_error());
            failed = 1;
            unlink("resize.rrd");
        }
    }
}

int main(void)
{
    char      dir[] = "resize-io-error-XXXXXX";
    const char *args[] = { "DS:a:GAUGE:120:0:U", "RRA:LAST:0.5:1:3",
        "RRA:LAST:0.5:1:6", "RRA:LAST:0.5:1:4" };
    const char *values[] = { "1300000060:1", "1300000120:2", "1300000180:3" };
    const char *how[] = { "GROW", "SHRINK" };
    int       i;

    if (!mkdtemp(dir) || chdir(dir) != 0)
        return 1;
    CHECK(rrd_create_r("in.rrd", 60, 1300000000, 4, args) == 0);
    CHECK(rrd_update_r("in.rrd", NULL, 3, values) == 0);

    for (i = 0; i < 2; i++) {
        all_calls(how[i], "2", READ_ERROR, strerror(EIO));
        all_calls(how[i], "2", WRITE_ERROR, strerror(ENOSPC));
        all_calls(how[i], "2", SEEK_ERROR, "lseek: test");
    }
    /* a value that is missing in the RRAs up to the changed one */
    CHECK(resize("GROW", "2", SHORT_READ, 1) == -1
          && strstr(rrd_get_error(), "unexpected end of file"));
    CHECK(access("resize.rrd", F_OK) != 0);
    unlink("resize.rrd");
    all_calls("GROW", "2", CLOSE_ERROR, "close: test");

    CHECK(unlink("in.rrd") == 0);
    CHECK(chdir("..") == 0 && rmdir(dir) == 0);
    return failed;
}
