/* Exercise delayed I/O errors without filling the filesystem. As in
 * test_modify_failures, compile the implementation with local test hooks. */
#include "rrd_tool.h"
#include "rrd_client.h"
#include <glib.h>
#include <fcntl.h>
#include <unistd.h>

enum fault {
    NONE, ALLOCATE, STREAM, FLUSH, MODE, STAT_FILE, SYNC_FILE, CLOSE_FILE,
    DIRECTORY_NAME, DIRECTORY_OPEN, DIRECTORY_ACCESS, DIRECTORY_SYNC,
    DIRECTORY_UNSUPPORTED, DIRECTORY_CLOSE, COMPETING_CREATE
};
static enum fault fault;
static int failed, stream_fd, forget_count;

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%d: %s (%s)\n", __LINE__, #c, rrd_get_error()); failed = 1; } } while (0)

static FILE *test_fdopen(int fd, const char *mode)
{
    stream_fd = fd;
    if (fault == STREAM) {
        errno = EMFILE;
        return NULL;
    }
    return fdopen(fd, mode);
}

static int test_fclose(FILE *fh)
{
    int rc = fclose(fh);

    if (fault == CLOSE_FILE) {
        errno = EIO;
        return -1;
    }
    if (fault == COMPETING_CREATE) {
        int fd = open("new.rrd", O_CREAT | O_EXCL | O_WRONLY, 0600);

        CHECK(fd >= 0 && close(fd) == 0);
    }
    return rc;
}

#ifdef HAVE_FSYNC
static int test_sync(int fd)
{
    struct stat st;

    CHECK(fstat(fd, &st) == 0);
    if (S_ISDIR(st.st_mode)) {
        if (fault == DIRECTORY_UNSUPPORTED) {
            errno = EINVAL;
            return -1;
        }
        if (fault != DIRECTORY_SYNC)
            return fsync(fd);
    } else if (fault != SYNC_FILE)
        return fsync(fd);
    errno = EIO;
    return -1;
}
#endif

static int test_close(int fd)
{
    int rc = close(fd);

    if (fault == DIRECTORY_CLOSE) {
        errno = EIO;
        return -1;
    }
    return rc;
}

static int test_open(const char *name, int flags, ...)
{
    if (flags & O_CREAT)
        return open(name, flags, 0666);
    if (fault == DIRECTORY_ACCESS || fault == DIRECTORY_OPEN) {
        errno = fault == DIRECTORY_ACCESS ? EACCES : EIO;
        return -1;
    }
    return open(name, flags);
}

/* Model the EEXIST result even on filesystems lacking exclusive rename. */
#if defined(__linux__) && defined(RENAME_NOREPLACE)
#define renameat2(d1, p1, d2, p2, f) (fault == COMPETING_CREATE ? \
    (errno = EEXIST, -1) : renameat2(d1, p1, d2, p2, f))
#elif defined(__APPLE__) && defined(RENAME_EXCL)
#define renamex_np(p1, p2, f) (fault == COMPETING_CREATE ? \
    (errno = EEXIST, -1) : renamex_np(p1, p2, f))
#endif
#define malloc(n) (fault == ALLOCATE ? NULL : malloc(n))
#define strdup(s) (fault == DIRECTORY_NAME && !strcmp(s, "new.rrd") ? NULL : strdup(s))
#define fflush(f) (fault == FLUSH ? (errno = EIO, -1) : fflush(f))
#define fchmod(fd, m) (fault == MODE ? (errno = EPERM, -1) : fchmod(fd, m))
#define fstat(fd, s) (fault == STAT_FILE ? (errno = EIO, -1) : fstat(fd, s))
#define fdopen test_fdopen
#define fclose test_fclose
#define fsync test_sync
#define close test_close
#define open test_open
#define rrdc_is_any_connected() 1
#define rrdc_forget(name) ((void) (name), ++forget_count)
#include "../src/rrd_create.c"
#undef renameat2
#undef renamex_np
#undef open
#undef close
#undef fstat
#undef fclose
#undef fdopen
#undef fsync
#undef fchmod
#undef malloc
#undef strdup
#undef fflush
#undef rrdc_is_any_connected
#undef rrdc_forget

static int create(const char *name, int exclusive)
{
    const char *args[] = { "DS:a:GAUGE:120:0:U", "RRA:AVERAGE:0.5:1:2" };

    return rrd_create_r2(name, 60, 1300000000, exclusive, NULL, NULL, 2, args);
}

int main(void)
{
    char dir[] = "write-failures-XXXXXX";
    struct stat before, after;
    rrd_t out;
    stat_head_t head = {0};

    if (!mkdtemp(dir) || chdir(dir) != 0)
        return 1;
    CHECK(create("old.rrd", 0) == 0 && forget_count == 2);
    CHECK(stat("old.rrd", &before) == 0);
    for (fault = STREAM; fault <= CLOSE_FILE; fault++) {
#ifndef HAVE_FSYNC
        if (fault == STAT_FILE || fault == SYNC_FILE)
            continue;
#endif
        CHECK(create("old.rrd", 0) == -1 && rrd_test_error());
        CHECK(fcntl(stream_fd, F_GETFD) == -1 && errno == EBADF);
        CHECK(stat("old.rrd", &after) == 0 && after.st_ino == before.st_ino);
    }
    fault = NONE;
    CHECK(create("missing/path", 0) == -1 && rrd_test_error());
    CHECK(mkdir("destination", 0700) == 0);
    CHECK(create("destination", 0) == -1 && rrd_test_error());
    CHECK(rmdir("destination") == 0);

    rrd_init(&out);
    out.stat_head = &head;
    CHECK(rrd_write_output("old.rrd", &out, RRD_CREATE_NEW) == -1);
    head.pdp_step = 60;
    fault = ALLOCATE;
    CHECK(write_rrd("old.rrd", &out) == -1 && errno == ENOMEM);
    fault = NONE;
    CHECK(rrd_write_output("old.rrd", &out, RRD_RESTORE_NEW) == -1 &&
          errno == EEXIST);
    fault = STREAM;
    CHECK(rrd_write_output("new.rrd", &out, RRD_RESTORE_NEW) == -1 &&
          errno == EMFILE && access("new.rrd", F_OK) != 0);

#if defined(HAVE_FSYNC) && defined(O_DIRECTORY)
    for (fault = DIRECTORY_NAME; fault <= DIRECTORY_CLOSE; fault++) {
        int rc = create("new.rrd", 0);

        if (fault == DIRECTORY_ACCESS || fault == DIRECTORY_UNSUPPORTED)
            CHECK(rc == 0 && !rrd_test_error());
        else
            CHECK(rc == -1 && rrd_test_error());
        /* A directory error is reported after publication. */
        CHECK(stat("new.rrd", &after) == 0 && after.st_size == before.st_size);
        CHECK(unlink("new.rrd") == 0);
    }
#endif
#if (defined(__linux__) && defined(RENAME_NOREPLACE)) || \
    (defined(__APPLE__) && defined(RENAME_EXCL))
    fault = COMPETING_CREATE;
    CHECK(create("new.rrd", 1) == -1 && rrd_test_error());
    CHECK(stat("new.rrd", &after) == 0 && after.st_size == 0);
    CHECK(unlink("new.rrd") == 0);
#endif
    CHECK(unlink("old.rrd") == 0);
    CHECK(chdir("..") == 0 && rmdir(dir) == 0);
    return failed;
}
