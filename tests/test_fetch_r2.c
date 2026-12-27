/*
 * Check rrd_client_fetch_r2() against a running rrdcached:
 *  - it gives the same result as rrd_client_fetch() and as a local
 *    rrd_fetch_r() (the text reply is checked by cached-fetch-legacy);
 *  - requested columns come back alone and in the requested order;
 *  - a requested step selects the same coarser RRA as a local fetch;
 *  - an unknown column is an error, and the connection stays usable;
 *  - a column list too long for one request line falls back to all columns.
 *
 * usage: rrd-fetch-r2 DAEMON-ADDRESS RRD-FILE START END
 * RRD-FILE must have the data sources a, b and c, an AVERAGE RRA of step
 * 300 and one of step 1800, both covering START..END.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rrd.h"
#include "rrd_client.h"

static int failures = 0;

static void check(
    int ok,
    const char *what)
{
    if (ok) {
        printf("OK: %s\n", what);
    } else {
        printf("FAILED: %s%s%s\n", what,
               rrd_test_error()? ": " : "",
               rrd_test_error()? rrd_get_error() : "");
        failures++;
    }
    rrd_clear_error();
}

struct result {
    time_t    start, end;
    unsigned long step, ds_cnt;
    char    **names;
    rrd_value_t *data;
};

static void result_free(
    struct result *r)
{
    unsigned long i;

    for (i = 0; r->names != NULL && i < r->ds_cnt; i++)
        free(r->names[i]);
    free(r->names);
    free(r->data);
    memset(r, 0, sizeof(*r));
}

static unsigned long rows(
    const struct result *r)
{
    return (unsigned long) ((r->end - r->start) / (time_t) r->step);
}

static int same_value(
    rrd_value_t x,
    rrd_value_t y)
{
    return (isnan(x) && isnan(y)) || x == y;
}

/* Column `col_a' of `a' equals column `col_b' of `b', on the same grid. */
static int same_column(
    const struct result *a,
    unsigned long col_a,
    const struct result *b,
    unsigned long col_b)
{
    unsigned long r;

    if (a->start != b->start || a->end != b->end || a->step != b->step)
        return 0;
    for (r = 0; r < rows(a); r++)
        if (!same_value(a->data[r * a->ds_cnt + col_a],
                        b->data[r * b->ds_cnt + col_b]))
            return 0;
    return 1;
}

static int same_result(
    const struct result *a,
    const struct result *b)
{
    unsigned long c;

    if (a->ds_cnt != b->ds_cnt)
        return 0;
    for (c = 0; c < a->ds_cnt; c++)
        if (strcmp(a->names[c], b->names[c]) != 0
            || !same_column(a, c, b, c))
            return 0;
    return 1;
}

/* how many known (not NaN) values the result holds */
static unsigned long known(
    const struct result *r)
{
    unsigned long i, n = 0;

    for (i = 0; i < rows(r) * r->ds_cnt; i++)
        if (!isnan(r->data[i]))
            n++;
    return n;
}

static int fetch_local(
    const char *file,
    time_t start,
    time_t end,
    unsigned long step,
    struct result *r)
{
    memset(r, 0, sizeof(*r));
    r->start = start;
    r->end = end;
    r->step = step;
    return rrd_fetch_r(file, "AVERAGE", &r->start, &r->end, &r->step,
                       &r->ds_cnt, &r->names, &r->data);
}

static int fetch_r2(
    rrd_client_t *client,
    const char *file,
    time_t start,
    time_t end,
    unsigned long step,
    unsigned long cols_cnt,
    const char *const *cols,
    struct result *r)
{
    memset(r, 0, sizeof(*r));
    r->start = start;
    r->end = end;
    r->step = step;
    return rrd_client_fetch_r2(client, file, "AVERAGE", &r->start, &r->end,
                               &r->step, cols_cnt, cols, &r->ds_cnt,
                               &r->names, &r->data);
}

int main(
    int argc,
    char **argv)
{
    rrd_client_t *client;
    const char *file;
    time_t    start, end;
    struct result local = { 0 }, local6 = { 0 }, text = { 0 }, bin = { 0 },
        sub = { 0 }, coarse = { 0 }, r = { 0 };
    const char *cols_ca[] = { "c", "a" };
    const char *cols_bad[] = { "a", "nosuch" };
    const char **cols_many;
    int       i;

    if (argc != 5) {
        fprintf(stderr, "usage: %s DAEMON-ADDRESS RRD-FILE START END\n",
                argv[0]);
        return 2;
    }
    file = argv[2];
    start = (time_t) atol(argv[3]);
    end = (time_t) atol(argv[4]);

    client = rrd_client_new(argv[1]);
    check(client != NULL && rrd_client_is_connected(client),
          "connect to rrdcached");
    if (client == NULL)
        return 1;

    /* reference: local reads at the finest and at the 1800 s RRA */
    check(fetch_local(file, start, end, 1, &local) == 0
          && local.step == 300 && local.ds_cnt == 3 && known(&local) > 0,
          "local fetch at 300 s");
    check(fetch_local(file, start, end, 1800, &local6) == 0
          && local6.step == 1800 && known(&local6) > 0,
          "local fetch at 1800 s");

    /* the old interface: all columns, finest RRA */
    text.start = start;
    text.end = end;
    check(rrd_client_fetch(client, file, "AVERAGE", &text.start, &text.end,
                           &text.step, &text.ds_cnt, &text.names,
                           &text.data) == 0
          && same_result(&text, &local),
          "rrd_client_fetch equals local fetch");

    /* all columns, no step: the same */
    check(fetch_r2(client, file, start, end, 0, 0, NULL, &bin) == 0
          && same_result(&bin, &text),
          "fetch_r2 equals rrd_client_fetch");

    /* a subset, in the order asked for */
    check(fetch_r2(client, file, start, end, 0, 2, cols_ca, &sub) == 0
          && sub.ds_cnt == 2
          && strcmp(sub.names[0], "c") == 0 && strcmp(sub.names[1], "a") == 0
          && same_column(&sub, 0, &local, 2)
          && same_column(&sub, 1, &local, 0), "fetch_r2 returns columns c a");

    /* a step selects the coarser RRA, like a local fetch with that step */
    check(fetch_r2(client, file, start, end, 1800, 1, cols_ca + 1, &coarse) == 0
          && coarse.step == 1800 && coarse.ds_cnt == 1
          && strcmp(coarse.names[0], "a") == 0
          && same_column(&coarse, 0, &local6, 0),
          "fetch_r2 with step 1800 reads the 1800 s RRA");

    /* a step above LONG_MAX means "finest", as for rrd_fetch_r() */
    check(fetch_r2(client, file, start, end, (unsigned long) -1, 2, cols_ca,
                   &r) == 0 && r.step == 300 && same_result(&r, &sub),
          "fetch_r2 with step (unsigned long) -1 reads the finest RRA");
    result_free(&r);

    /* an unknown column is an error ... */
    check(fetch_r2(client, file, start, end, 0, 2, cols_bad, &r) != 0
          && rrd_test_error()
          && strstr(rrd_get_error(), "nosuch") != NULL,
          "fetch_r2 with an unknown column fails and names it");
    result_free(&r);
    /* ... and the connection is still in step */
    check(fetch_r2(client, file, start, end, 0, 2, cols_ca, &r) == 0
          && same_result(&r, &sub), "fetch_r2 after an error");
    result_free(&r);

    /* more names than fit in one request line (2 bytes each, the line has
     * RRD_CMD_MAX = 4096): all columns instead */
    cols_many = malloc(sizeof(*cols_many) * 5000);
    for (i = 0; cols_many != NULL && i < 5000; i++)
        cols_many[i] = "a";
    check(cols_many != NULL
          && fetch_r2(client, file, start, end, 0, 5000, cols_many, &r) == 0
          && same_result(&r, &local), "fetch_r2 with an over-long column list");
    result_free(&r);
    free(cols_many);

    /* the rrdc_* wrapper on the default connection */
    check(rrdc_connect(argv[1]) == 0, "rrdc_connect");
    memset(&r, 0, sizeof(r));
    r.start = start;
    r.end = end;
    r.step = 1800;
    check(rrdc_fetch_r2(file, "AVERAGE", &r.start, &r.end, &r.step,
                        1, cols_ca + 1, &r.ds_cnt, &r.names, &r.data) == 0
          && same_result(&r, &coarse), "rrdc_fetch_r2");
    result_free(&r);
    rrdc_disconnect();

    result_free(&local);
    result_free(&local6);
    result_free(&text);
    result_free(&bin);
    result_free(&sub);
    result_free(&coarse);
    rrd_client_destroy(client);

    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}
