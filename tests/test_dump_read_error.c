/* A failed read of the stored values made rrd_dump print the previous value
 * again. With mmap a read hardly ever fails, so compile the implementation
 * with a rrd_read() and a rrd_seek() that fail on demand. */
#include "rrd_tool.h"
#include "rrd_client.h"
#include <unistd.h>

enum fault { NONE, READ_ERROR, SHORT_READ, SEEK_ERROR };
static enum fault fault;
static int failed, calls;

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%d: %s (%s)\n", __LINE__, #c, rrd_get_error()); failed = 1; } } while (0)

static ssize_t test_read(rrd_file_t *file, void *buf, size_t count)
{
    /* let the first value pass */
    if (fault == READ_ERROR && ++calls > 1) {
        errno = EIO;
        return -1;
    }
    if (fault == SHORT_READ && ++calls > 1)
        return 0;
    return rrd_read(file, buf, count);
}

static off_t test_seek(rrd_file_t *file, off_t off, int whence)
{
    if (fault == SEEK_ERROR) {
        rrd_set_error("lseek: test");
        return 1;
    }
    return rrd_seek(file, off, whence);
}

#define rrd_read test_read
#define rrd_seek test_seek
#include "../src/rrd_dump.c"
#undef rrd_read
#undef rrd_seek

static int dump(enum fault f)
{
    fault = f;
    calls = 0;
    rrd_clear_error();
    return rrd_dump_opt_r("in.rrd", "out.xml", 0);
}

int main(void)
{
    char dir[] = "dump-read-error-XXXXXX";
    const char *args[] = { "DS:a:GAUGE:120:0:U", "RRA:LAST:0.5:1:3" };
    const char *values[] = { "1300000060:1", "1300000120:2" };

    if (!mkdtemp(dir) || chdir(dir) != 0)
        return 1;
    CHECK(rrd_create_r("in.rrd", 60, 1300000000, 2, args) == 0);
    CHECK(rrd_update_r("in.rrd", NULL, 2, values) == 0);

    CHECK(dump(NONE) == 0 && access("out.xml", F_OK) == 0);
    CHECK(unlink("out.xml") == 0);

    CHECK(dump(READ_ERROR) == -1 && strstr(rrd_get_error(), strerror(EIO)));
    CHECK(access("out.xml", F_OK) != 0);
    CHECK(dump(SHORT_READ) == -1
          && strstr(rrd_get_error(), "unexpected end of file"));
    CHECK(access("out.xml", F_OK) != 0);
    CHECK(dump(SEEK_ERROR) == -1 && strstr(rrd_get_error(), "lseek: test"));
    CHECK(access("out.xml", F_OK) != 0);

    unlink("out.xml");
    CHECK(unlink("in.rrd") == 0);
    CHECK(chdir("..") == 0 && rmdir(dir) == 0);
    return failed;
}
