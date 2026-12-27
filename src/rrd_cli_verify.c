/*****************************************************************************
 * RRDtool 1.11.0 Copyright by Tobi Oetiker, 1997-2026
 * rrd_cli_verify.c  Read-only integrity checks and UNKNOWN diagnostics
 *****************************************************************************/

#include "rrd_tool.h"
#include "rrd_cli.h"
#include "rrd_rpncalc.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>

typedef struct {
    unsigned long errors;
    const char *filename;
} verify_output_t;

typedef struct {
    unsigned long known;
    unsigned long unknown;
    unsigned long infinite;
} value_counts_t;

/* Text from a file can hold any byte. A line feed in it would start a new
 * output line, which a remote mode client could take for the OK or ERROR
 * line that ends a command. */
static void print_text(const char *text)
{
    const unsigned char *p;

    for (p = (const unsigned char *) text; *p; p++) {
        if (*p < 0x20 || *p == 0x7f)
            printf("\\x%02x", *p);
        else
            putchar(*p);
    }
}

/* The quotes keep a file named ERROR.rrd from looking like an error line. */
static void print_filename(const verify_output_t *out)
{
    putchar('\'');
    print_text(out->filename);
    fputs("': ", stdout);
}

/* the same number format as rrdtool info */
static void print_number(double value)
{
    if (isnan(value))
        fputs("NaN", stdout);
    else
        printf("%0.10e", value);
}

#ifdef __GNUC__
__attribute__((format(printf, 3, 4)))
#endif
static void issue(verify_output_t *out, const char *code,
                  const char *format, ...)
{
    char message[512];
    va_list args;

    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    print_filename(out);
    printf("%s: ", code);
    print_text(message);
    putchar('\n');
    out->errors++;
}

static int name_compare(const void *left, const void *right)
{
    return strcmp(*(const char *const *) left, *(const char *const *) right);
}

static int ds_type(const char *name)
{
    static const char *types[] = {
        "COUNTER", "ABSOLUTE", "GAUGE", "DERIVE", "COMPUTE",
        "DCOUNTER", "DDERIVE"
    };
    size_t i;

    for (i = 0; i < sizeof(types) / sizeof(types[0]); i++)
        if (strcmp(name, types[i]) == 0)
            return (int) i;
    return -1;
}

static int cf_type(const rra_def_t *rra)
{
    int cf;

    if (memchr(rra->cf_nam, '\0', CF_NAM_SIZE) == NULL)
        return -1;
    cf = (int) rrd_cf_conv(rra->cf_nam);
    if (cf == -1)
        rrd_clear_error();
    return cf;
}

/* Whether create accepts operator op in a COMPUTE DS; parseCDEF_DS() has
 * the same list. librrd does not export a function for this. */
static int compute_op_allowed(unsigned int op)
{
    switch (op) {
    case OP_TIME:
    case OP_LTIME:
    case OP_PREV:
    case OP_COUNT:
    case OP_TREND:
    case OP_TRENDNAN:
    case OP_PREDICT:
    case OP_PREDICTSIGMA:
    case OP_PREDICTPERC:
    case OP_STEPWIDTH:
    case OP_NEWDAY:
    case OP_NEWWEEK:
    case OP_NEWMONTH:
    case OP_NEWYEAR:
        return 0;
    default:
        return op <= OP_ROUND;
    }
}

static void check_compute(verify_output_t *out, const ds_def_t *ds,
                          unsigned long index)
{
    int i;

    for (i = 0; i < DS_CDEF_MAX_RPN_NODES; i++) {
        rpn_cdefds_t node;
        unsigned int op;

        memcpy(&node, (const char *) &ds->par[DS_cdef] + i * sizeof(node),
               sizeof(node));
        op = (unsigned char) node.op;
        if (op == OP_END) {
            if (i == 0)
                issue(out, "compute_program", "DS %lu has an empty COMPUTE program", index);
            return;
        }
        if (!compute_op_allowed(op)) {
            issue(out, "compute_program", "DS %lu has an invalid COMPUTE operator %u",
                  index, op);
            return;
        }
        if ((op == OP_VARIABLE || op == OP_PREV_OTHER) &&
            (node.val < 0 || (unsigned long) node.val >= index)) {
            issue(out, "compute_reference", "DS %lu refers to a non-preceding DS %d",
                  index, node.val);
            return;
        }
    }
    issue(out, "compute_program", "DS %lu COMPUTE program has no end marker", index);
}

/* rrd_open reads the version with atoi and does not look at the times. */
static void check_header(verify_output_t *out, const rrd_t *rrd)
{
    const char *version = rrd->stat_head->version;
    const live_head_t *live = rrd->live_head;
    size_t i = 0;

    while (i < sizeof(rrd->stat_head->version) &&
           isdigit((unsigned char) version[i]))
        i++;
    if (i == 0 || i == sizeof(rrd->stat_head->version) ||
        version[i] != '\0' || atoi(version) < 1)
        issue(out, "version", "the format version is not a number from 1 to %d",
              atoi(RRD_VERSION5));
    if (live->last_up < 0 || live->last_up_usec < 0 ||
        live->last_up_usec >= 1000000)
        issue(out, "last_update", "the last update time %lld.%06ld is invalid",
              (long long) live->last_up, live->last_up_usec);
}

static void check_sources(verify_output_t *out, const rrd_t *rrd)
{
    unsigned long i, count = 0;
    const char **names = malloc(rrd->stat_head->ds_cnt * sizeof(*names));

    if (names == NULL) {
        issue(out, "allocation_failed", "could not allocate the DS name index");
        return;
    }
    for (i = 0; i < rrd->stat_head->ds_cnt; i++) {
        const ds_def_t *ds = &rrd->ds_def[i];
        const unsigned char *p = (const unsigned char *) ds->ds_nam;
        int type;

        if (memchr(ds->ds_nam, '\0', DS_NAM_SIZE) == NULL) {
            issue(out, "ds_name", "DS %lu name is not terminated", i);
        } else {
            names[count++] = ds->ds_nam;
            if (*p == '\0')
                issue(out, "ds_name", "DS %lu name is empty", i);
            for (; *p; p++) {
                if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                      (*p >= '0' && *p <= '9') || *p == '_' || *p == '-')) {
                    issue(out, "ds_name", "DS %lu name contains an invalid character", i);
                    break;
                }
            }
        }
        if (memchr(ds->dst, '\0', DST_SIZE) == NULL ||
            (type = ds_type(ds->dst)) == -1) {
            issue(out, "ds_type", "DS %lu has an invalid type", i);
        } else if (type == DST_CDEF) {
            check_compute(out, ds, i);
        } else if (!isnan(ds->par[DS_min_val].u_val) &&
                   !isnan(ds->par[DS_max_val].u_val) &&
                   ds->par[DS_min_val].u_val > ds->par[DS_max_val].u_val) {
            issue(out, "ds_range", "DS %lu minimum exceeds its maximum", i);
        }
        if (memchr(rrd->pdp_prep[i].last_ds, '\0', LAST_DS_LEN) == NULL)
            issue(out, "last_input", "DS %lu last input is not terminated", i);
        /* tune --step of released versions left such counts behind */
        if (rrd->pdp_prep[i].scratch[PDP_unkn_sec_cnt].u_cnt >
            rrd->stat_head->pdp_step)
            issue(out, "unknown_seconds",
                  "DS %lu has %lu unknown seconds, more than the %lu second step",
                  i, rrd->pdp_prep[i].scratch[PDP_unkn_sec_cnt].u_cnt,
                  rrd->stat_head->pdp_step);
    }
    if (count > 1)
        qsort(names, count, sizeof(*names), name_compare);
    for (i = 1; i < count; i++)
        if (strcmp(names[i - 1], names[i]) == 0)
            issue(out, "duplicate_ds", "DS name '%s' is repeated", names[i]);
    free(names);
}

static void check_archives(verify_output_t *out, const rrd_t *rrd,
                           const rrd_file_t *file)
{
    unsigned long i;
    size_t rows = 0, data_len;

    /* rrd_open has rejected a length that overflows or exceeds file_len. */
    for (i = 0; i < rrd->stat_head->rra_cnt; i++)
        rows += rrd->rra_def[i].row_cnt;
    data_len = rows * rrd->stat_head->ds_cnt * sizeof(rrd_value_t);
    for (i = 0; i < rrd->stat_head->rra_cnt; i++) {
        const rra_def_t *rra = &rrd->rra_def[i];
        int cf = cf_type(rra);

        if (rrd->rra_ptr[i].cur_row >= rra->row_cnt)
            issue(out, "rra_pointer", "RRA %lu current row %lu is outside its %lu rows",
                  i, rrd->rra_ptr[i].cur_row, rra->row_cnt);
        /* The time of the oldest row is a signed 64-bit offset from the
         * last update; rrd_open has rejected zero counts and steps. */
        if (rra->pdp_cnt > (uint64_t) INT64_MAX / rrd->stat_head->pdp_step ||
            rra->row_cnt - 1 > (uint64_t) INT64_MAX /
            ((uint64_t) rra->pdp_cnt * rrd->stat_head->pdp_step))
            issue(out, "rra_span", "RRA %lu covers an impossibly long time", i);
        if (cf == -1) {
            issue(out, "rra_type", "RRA %lu has an invalid consolidation function", i);
            continue;
        }
        if (cf <= CF_LAST) {
            double xff = rra->par[RRA_cdp_xff_val].u_val;

            if (!(xff >= 0.0 && xff < 1.0))
                issue(out, "rra_xff", "RRA %lu xff is outside [0, 1)", i);
        } else {
            unsigned long dep = rra->par[RRA_dependent_rra_idx].u_cnt;
            int partner = dep < rrd->stat_head->rra_cnt ? cf_type(&rrd->rra_def[dep]) : -1;
            int match;

            if (cf == CF_HWPREDICT || cf == CF_MHWPREDICT)
                match = partner == CF_SEASONAL;
            else if (cf == CF_SEASONAL || cf == CF_DEVSEASONAL)
                match = partner == CF_HWPREDICT || partner == CF_MHWPREDICT;
            else
                match = partner == CF_DEVSEASONAL;
            if (!match)
                issue(out, "hw_dependency", "RRA %lu has an invalid Holt-Winters partner %lu",
                      i, dep);
            if (cf == CF_HWPREDICT || cf == CF_MHWPREDICT) {
                double alpha = rra->par[RRA_hw_alpha].u_val;
                double beta = rra->par[RRA_hw_beta].u_val;

                if (!(alpha > 0.0 && alpha < 1.0 && beta >= 0.0 && beta <= 1.0))
                    issue(out, "hw_parameters", "RRA %lu has an invalid alpha or beta", i);
            } else if (cf == CF_SEASONAL || cf == CF_DEVSEASONAL) {
                double gamma = rra->par[RRA_seasonal_gamma].u_val;
                double window = rra->par[RRA_seasonal_smoothing_window].u_val;

                if (!(gamma > 0.0 && gamma < 1.0))
                    issue(out, "hw_parameters", "RRA %lu has an invalid gamma", i);
                if (atoi(rrd->stat_head->version) >= 4 &&
                    !(window >= 0.0 && window <= 1.0))
                    issue(out, "hw_parameters", "RRA %lu has an invalid smoothing window", i);
            }
        }
    }
    if (file->header_len + data_len != file->file_len)
        issue(out, "file_size", "file has %llu trailing bytes",
              (unsigned long long) (file->file_len - file->header_len - data_len));
}

static value_counts_t *count_values(verify_output_t *out, rrd_t *rrd,
                                    rrd_file_t *file)
{
    rrd_value_t values[1024];
    unsigned long rra, ds_count = rrd->stat_head->ds_cnt;
    size_t count = (size_t) rrd->stat_head->rra_cnt * ds_count;
    value_counts_t *counts;

    /* The cdp_prep count is checked by rrd_open, but our element size
     * differs, so check this allocation independently. */
    if (count > (size_t) -1 / sizeof(*counts)) {
        issue(out, "allocation_failed", "UNKNOWN counter array is too large");
        return NULL;
    }
    counts = calloc(count, sizeof(*counts));
    if (counts == NULL) {
        issue(out, "allocation_failed", "could not allocate UNKNOWN counters");
        return NULL;
    }
    if (rrd_seek(file, file->header_len, SEEK_SET) != 0)
        goto read_error;
    for (rra = 0; rra < rrd->stat_head->rra_cnt; rra++) {
        size_t total = (size_t) rrd->rra_def[rra].row_cnt * ds_count;
        size_t offset = 0;

        while (offset < total) {
            size_t chunk = total - offset;
            size_t i;

            if (chunk > sizeof(values) / sizeof(values[0]))
                chunk = sizeof(values) / sizeof(values[0]);
            if (rrd_read(file, values, chunk * sizeof(*values)) !=
                (ssize_t) (chunk * sizeof(*values)))
                goto read_error;
            for (i = 0; i < chunk; i++) {
                value_counts_t *cell = &counts[rra * ds_count + (offset + i) % ds_count];

                if (isnan(values[i]))
                    cell->unknown++;
                else if (isinf(values[i]))
                    cell->infinite++;
                else
                    cell->known++;
            }
            offset += chunk;
        }
    }
    return counts;
read_error:
    issue(out, "read_failed", "could not read archive values: %s",
          rrd_test_error() ? rrd_get_error() : "short read");
    rrd_clear_error();
    free(counts);
    return NULL;
}

static void print_unknown(const rrd_t *rrd, const value_counts_t *counts)
{
    unsigned long i, j, ds_count = rrd->stat_head->ds_cnt;

    puts("UNKNOWN diagnostics: historical causes are not recorded in the RRD.");
    for (i = 0; i < ds_count; i++) {
        const ds_def_t *ds = &rrd->ds_def[i];
        const pdp_prep_t *pdp = &rrd->pdp_prep[i];

        printf("DS %s: last input '", ds->ds_nam);
        print_text(pdp->last_ds);
        printf("', current PDP unknown seconds %lu",
               pdp->scratch[PDP_unkn_sec_cnt].u_cnt);
        /* a COMPUTE DS keeps its program where the limits would be */
        if (strcmp(ds->dst, "COMPUTE") != 0) {
            printf(", heartbeat %lu, minimum ", ds->par[DS_mrhb_cnt].u_cnt);
            print_number(ds->par[DS_min_val].u_val);
            fputs(", maximum ", stdout);
            print_number(ds->par[DS_max_val].u_val);
        }
        putchar('\n');
    }
    for (i = 0; i < rrd->stat_head->rra_cnt; i++) {
        int cf = cf_type(&rrd->rra_def[i]);

        for (j = 0; j < ds_count; j++) {
            const value_counts_t *cell = &counts[i * ds_count + j];

            printf("RRA %lu (%s), DS %s: %lu known, %lu UNKNOWN, %lu infinite",
                   i, rrd->rra_def[i].cf_nam, rrd->ds_def[j].ds_nam,
                   cell->known, cell->unknown, cell->infinite);
            if (cf <= CF_LAST) {
                printf(", current CDP unknown PDPs %lu, xff ",
                       rrd->cdp_prep[i * ds_count + j].scratch[CDP_unkn_pdp_cnt].u_cnt);
                print_number(rrd->rra_def[i].par[RRA_cdp_xff_val].u_val);
            }
            putchar('\n');
        }
    }
    puts("Possible causes include explicit U input, heartbeat gaps, range limits, "
         "insufficient known PDPs (xff), or undefined COMPUTE/Holt-Winters results. "
         "These are possibilities, not reconstructed sample histories.");
}

int rrd_cli_verify(int argc, const char **argv)
{
    verify_output_t out = {0, NULL};
    int diagnose = 0, options = 1, i;
    rrd_t rrd;
    rrd_file_t *file;
    value_counts_t *counts = NULL;

    for (i = 1; i < argc; i++) {
        if (options && strcmp(argv[i], "--") == 0) {
            options = 0;
        } else if (options && strcmp(argv[i], "--diagnose-unknown") == 0) {
            diagnose = 1;
        } else if ((options && argv[i][0] == '-') || out.filename != NULL) {
            out.filename = NULL;
            break;
        } else {
            out.filename = argv[i];
        }
    }
    if (out.filename == NULL) {
        rrd_set_error("usage: rrdtool verify [--diagnose-unknown] [--] file.rrd");
        return -1;
    }
    rrd_init(&rrd);
    file = rrd_open(out.filename, &rrd, RRD_READONLY | RRD_LOCK_BLOCK);
    if (file == NULL) {
        rrd_free(&rrd);
        return -1;
    }
    check_header(&out, &rrd);
    check_sources(&out, &rrd);
    check_archives(&out, &rrd, file);
    if (diagnose && out.errors == 0)
        counts = count_values(&out, &rrd, file);
    if (counts)
        print_unknown(&rrd, counts);
    free(counts);
    rrd_close(file);
    rrd_free(&rrd);
    if (out.errors) {
        rrd_set_error("'%s' is not a valid RRD: %lu problem%s found",
                      out.filename, out.errors, out.errors == 1 ? "" : "s");
        return -1;
    }
    print_filename(&out);
    puts("OK");
    return 0;
}
