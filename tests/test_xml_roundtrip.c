/* A second dump can round the same way as the first. Compare stored
 * values and the next update with an RRD that never went through XML. */
#include "rrd_tool.h"
#include <float.h>
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const rrd_value_t samples[] = {
    1.0 + DBL_EPSILON, -0.0, DBL_MAX, DBL_MIN, DBL_MIN * DBL_EPSILON,
    INFINITY, -INFINITY, NAN,
    /* ten decimals are enough, or not, at small and large exponents */
    0.1, 1.0 / 3, -2.5e30, 1e30 / 3, 1e40, 1e-20, 999999.99999995, 42.0
};

/* The same values as dump has to write them, in sample order. */
static const char *const spelling[] = {
    "<v>1.0000000000e-01</v>", "<v>3.3333333333333331e-01</v>",
    "<v>-2.5000000000e+30</v>", "<v>3.3333333333333332e+29</v>",
    "<v>1.0000000000e+40</v>", "<v>1.0000000000e-20</v>",
    "<v>9.9999999999995006e+05</v>", "<v>4.2000000000e+01</v>"
};

#define ROWS (sizeof(samples) / sizeof(samples[0]))

/* Seed the archive in binary so update's input parser and averaging do
 * not change the test values. The ring can start at any physical row. */
static int seed_archive(const char *path)
{
    rrd_value_t rows[ROWS];
    rrd_t rrd;
    rrd_file_t *file;
    int ok = 0;

    rrd_init(&rrd);
    file = rrd_open(path, &rrd, RRD_READWRITE | RRD_LOCK);
    if (file) {
        for (size_t i = 0; i < ROWS; i++)
            rows[(rrd.rra_ptr[0].cur_row + 1 + i) % ROWS] = samples[i];
        ok = rrd_write(file, rows, sizeof(rows)) == sizeof(rows);
        ok = rrd_close(file) == 0 && ok;
    }
    rrd_free(&rrd);
    return ok;
}

static int read_archive(const char *path, time_t seconds, long usec,
                        rrd_value_t *rows)
{
    rrd_t rrd;
    rrd_file_t *file;
    int ok = 0;

    rrd_init(&rrd);
    file = rrd_open(path, &rrd, RRD_READONLY | RRD_LOCK | RRD_READVALUES);
    if (file) {
        ok = rrd.stat_head->ds_cnt == 1 && rrd.stat_head->rra_cnt == 1 &&
            rrd.rra_def[0].row_cnt == ROWS &&
            rrd.live_head->last_up == seconds &&
            rrd.live_head->last_up_usec == usec;
        if (ok) {
            for (size_t i = 0; i < ROWS; i++)
                rows[i] = rrd.rrd_value[(rrd.rra_ptr[0].cur_row + 1 + i)
                                       % ROWS];
        }
        ok = rrd_close(file) == 0 && ok;
    }
    rrd_free(&rrd);
    return ok;
}

/* Extra digits appear only where ten decimals would lose the value. */
static int dump_spells(const char *path)
{
    char line[256];
    size_t found = 0;
    FILE *file = fopen(path, "r");

    if (!file)
        return 0;
    while (found < sizeof(spelling) / sizeof(spelling[0]) &&
           fgets(line, sizeof(line), file)) {
        if (strstr(line, spelling[found]))
            found++;
    }
    fclose(file);
    return found == sizeof(spelling) / sizeof(spelling[0]);
}

static char *numeric_locale(void)
{
    const char *names[] = {
        "", "de_DE.UTF-8", "fr_FR.UTF-8", "de_DE", "fr_FR", "German"
    };

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (setlocale(LC_NUMERIC, names[i]) &&
            strcmp(localeconv()->decimal_point, ",") == 0)
            return strdup(setlocale(LC_NUMERIC, NULL));
    }
    return strdup(setlocale(LC_NUMERIC, "C"));
}

/* Fail while writing escaped element text, including a COMPUTE expression
 * whose buffer belongs to the dumper. */
static size_t reject_text(const void *data, size_t len, void *user)
{
    const char *target = user;

    if (len == strlen(target) && !memcmp(data, target, len)) {
        errno = EIO;
        return 0;
    }
    return len;
}

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "header %d, line %d: %s (%s)\n", header, __LINE__, #c, rrd_get_error()); goto done; } } while (0)

int main(void)
{
    const char *args[] = { "DS:a:GAUGE:60:U:U", "RRA:AVERAGE:0.5:1:16" };
    const char *computed[] = {
        "DS:a:GAUGE:60:U:U", "DS:b:COMPUTE:a,2,*", "RRA:AVERAGE:0.5:1:16"
    };
    const char *targets[] = { "a", "U", "a,2,*" };
    const char *first[] = { "1700000005.5:10" };
    const char *next[] = { "1700000010:20" };
    char src[] = "xml-roundtrip-XXXXXX";
    char xml[sizeof(src) + 4], dst[sizeof(src) + 4];
    const char *restore[] = { "restore", xml, dst };
    rrd_value_t rows[ROWS], continued[3];
    char *locale = NULL;
    int header = 0, result = 1;
    int fd = mkstemp(src);

    if (fd < 0)
        return 1;
    snprintf(xml, sizeof(xml), "%s.xml", src);
    snprintf(dst, sizeof(dst), "%s.rrd", src);
    CHECK(close(fd) == 0);
    CHECK(rrd_create_r(src, 10, 1700000000, 2, args) == 0);
    CHECK(rrd_update_r(src, NULL, 1, first) == 0);
    CHECK(seed_archive(src));
    locale = numeric_locale();
    CHECK(locale != NULL);

    /* The legacy API writes no header. Options 1 and 2 add DTD and XSD. */
    for (header = 0; header < 3; header++) {
        if (header == 0)
            CHECK(rrd_dump_r(src, xml) == 0);
        else
            CHECK(rrd_dump_opt_r(src, xml, header) == 0);
        CHECK(strcmp(setlocale(LC_NUMERIC, NULL), locale) == 0);
        CHECK(dump_spells(xml));
        CHECK(rrd_restore(3, restore) == 0);
        CHECK(strcmp(setlocale(LC_NUMERIC, NULL), locale) == 0);
        CHECK(read_archive(dst, 1700000005, 500000, rows));
        for (size_t i = 0; i < ROWS; i++) {
            if (isnan(samples[i]))
                CHECK(isnan(rows[i]));
            else
                CHECK(memcmp(&rows[i], &samples[i], sizeof(rows[i])) == 0);
        }
        CHECK(rrd_update_r(dst, NULL, 1, next) == 0);
        CHECK(read_archive(dst, 1700000010, 0, rows));
        continued[header] = rows[ROWS - 1];
        CHECK(unlink(dst) == 0);
    }

    CHECK(rrd_update_r(src, NULL, 1, next) == 0);
    CHECK(read_archive(src, 1700000010, 0, rows));
    CHECK(rows[ROWS - 1] == 14.5);
    for (header = 0; header < 3; header++)
        CHECK(continued[header] == rows[ROWS - 1]);
    CHECK(strcmp(setlocale(LC_NUMERIC, NULL), locale) == 0);
    CHECK(rrd_create_r(src, 10, 1700000000, 3, computed) == 0);
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); i++) {
        rrd_clear_error();
        CHECK(rrd_dump_cb_r(src, 0, reject_text, (void *) targets[i]) == -1);
        CHECK(rrd_test_error());
    }
    result = 0;

  done:
    free(locale);
    unlink(src);
    unlink(xml);
    unlink(dst);
    return result;
}
