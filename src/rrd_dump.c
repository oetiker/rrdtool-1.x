/*****************************************************************************
 * RRDtool 1.11.0 Copyright by Tobi Oetiker, 1997-2026
 *****************************************************************************
 * rrd_dump  Display a RRD
 *****************************************************************************
 * $Id$
 * $Log$
 * Revision 1.7  2004/05/25 20:53:21  oetiker
 * prevent small leak when resources are exhausted -- Mike Slifcak
 *
 * Revision 1.6  2004/05/25 20:51:49  oetiker
 * Update displayed copyright messages to be consistent. -- Mike Slifcak
 *
 * Revision 1.5  2003/02/13 07:05:27  oetiker
 * Find attached the patch I promised to send to you. Please note that there
 * are three new source files (src/rrd_is_thread_safe.h, src/rrd_thread_safe.c
 * and src/rrd_not_thread_safe.c) and the introduction of librrd_th. This
 * library is identical to librrd, but it contains support code for per-thread
 * global variables currently used for error information only. This is similar
 * to how errno per-thread variables are implemented.  librrd_th must be linked
 * alongside of libpthread
 *
 * There is also a new file "THREADS", holding some documentation.
 *
 * -- Peter Stamfest <peter@stamfest.at>
 *
 * Revision 1.4  2002/02/01 20:34:49  oetiker
 * fixed version number and date/time
 *
 * Revision 1.3  2001/03/10 23:54:39  oetiker
 * Support for COMPUTE data sources (CDEF data sources). Removes the RPN
 * parser and calculator from rrd_graph and puts then in a new file,
 * rrd_rpncalc.c. Changes to core files rrd_create and rrd_update. Some
 * clean-up of aberrant behavior stuff, including a bug fix.
 * Documentation update (rrdcreate.pod, rrdupdate.pod). Change xml format.
 * -- Jake Brutlag <jakeb@corp.webtv.net>
 *
 * Revision 1.2  2001/03/04 13:01:55  oetiker
 *
 * Revision 1.1.1.1  2001/02/25 22:25:05  oetiker
 * checkin
 *
 *****************************************************************************/
#include "rrd_tool.h"
#include <glib.h>
#include "rrd_rpncalc.h"
#include "rrd_client.h"

#include "compat-cloexec.h"


#if !(defined(NETWARE) || defined(_WIN32))
extern char *tzname[2];
#endif

/* Whether "%.10e" identifies the value: 1 if it does, 0 if it does not,
 * -1 if this test cannot tell and the text has to be parsed.
 *
 * Only the 11-digit decimal nearest to the value can read back as the
 * value. Its digits are the value scaled by a power of ten and rounded to
 * an integer. Digits below 2^53 and powers up to 10^22 are exact doubles,
 * so scaling the digits back rounds once, as a correct parser does. */
static int ten_decimals_suffice(
    double value)
{
#if defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 0
    static const double power[] = {
        1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
        1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
    };
    double    magnitude = fabs(value);
    double    shift, digits;

    if (magnitude == 0)
        return 1;
    shift = 10 - floor(log10(magnitude));
    if (shift < -22 || shift > 22)
        return -1;
    digits = round(shift < 0 ? magnitude / power[(int) -shift]
                   : magnitude * power[(int) shift]);
    /* log10() may be one off next to a power of ten. */
    if (digits < 1e10 || digits >= 1e11)
        return -1;
    return (shift < 0 ? digits * power[(int) -shift]
            : digits / power[(int) shift]) == magnitude;
#else
    /* Intermediate results may carry extra precision here. */
    (void) value;
    return -1;
#endif
}

/* Keep the traditional spelling when it represents the stored value.
 * Binary64 needs at most 17 significant decimal digits to round-trip. */
static const char *xml_number(
    char *buffer,
    double value)
{
    int       enough;

    if (isnan(value))
        return "NaN";
    /* Convert once where the answer is known, as a dump is mostly numbers. */
    enough = isfinite(value) ? ten_decimals_suffice(value) : 1;
    if (enough != 0) {
        g_ascii_formatd(buffer, G_ASCII_DTOSTR_BUF_SIZE, "%.10e", value);
        if (enough > 0 || g_ascii_strtod(buffer, NULL) == value)
            return buffer;
    }
    g_ascii_formatd(buffer, G_ASCII_DTOSTR_BUF_SIZE, "%.16e", value);
    return buffer;
}

/* Escape element contents separately from the surrounding markup. A
 * COMPUTE expression need not fit the fixed-size formatting buffer. */
static int xml_text(
    rrd_output_callback_t cb,
    void *user,
    const char *text)
{
    char     *escaped = g_markup_escape_text(text, -1);
    size_t    length = strlen(escaped);
    size_t    written = cb(escaped, length, user);

    g_free(escaped);
    return written == length ? 0 : -1;
}

static const char *xml_date(
    char *buffer,
    size_t size,
    time_t when)
{
    struct tm tm;

    /* A timestamp may be outside the local calendar's supported range.
     * The numeric timestamp is authoritative, the comment is optional. */
#ifdef _MSC_VER
    if (when < 0 || localtime_s(&tm, &when) != 0)
#else
    if (!localtime_r(&when, &tm))
#endif
        return "";
    return strftime(buffer, size, "%Y-%m-%d %H:%M:%S %z", &tm) ? buffer : "";
}

int rrd_dump_cb_r(
    const char *filename,
    int opt_header,
    rrd_output_callback_t cb,
    void *user)
{
    unsigned int i, ii, ix, iii = 0;
    time_t    now;
    char      date[128];
    char      number[G_ASCII_DTOSTR_BUF_SIZE];
    char     *cdef = NULL;
    rrd_value_t my_cdp;
    off_t     rra_base, rra_start, rra_next;
    rrd_file_t *rrd_file;
    rrd_t     rrd;
    rrd_value_t value;

//These two macros are local defines to clean up visible code from its redundancy
//and make it easier to read.
#define CB_PUTS(str)                                            \
    do {							\
        size_t len = strlen(str);				\
								\
        if (cb((str), len, user) != len)                        \
            goto err_out;                                       \
    } while (0);
#define CB_FMTS(...) do {                                       \
    char buffer[256];                                           \
    int len = g_snprintf(buffer, sizeof(buffer), __VA_ARGS__);  \
    if (len < 0 || (size_t) len >= sizeof(buffer) ||            \
        cb(buffer, (size_t) len, user) != (size_t) len)         \
        goto err_out;                                           \
    } while (0)
//These macros are to be undefined at the end of this function

    //Check if we got a (valid) callback method
    if (!cb) {
        return (-1);
    }

    rrd_init(&rrd);

    rrd_file = rrd_open(filename, &rrd, RRD_READONLY | RRD_LOCK |
                                        RRD_READAHEAD);
    if (rrd_file == NULL) {
        rrd_free(&rrd);
        return (-1);
    }

    if (opt_header == 1) {
        CB_PUTS("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n");
        CB_PUTS("<!DOCTYPE rrd SYSTEM \"https://oss.oetiker.ch/rrdtool/rrdtool.dtd\">\n");
        CB_PUTS("<!-- Round Robin Database Dump -->\n");
        CB_PUTS("<rrd>\n");
    } else if (opt_header == 2) {
        CB_PUTS("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n");
        CB_PUTS("<!-- Round Robin Database Dump -->\n");
        CB_PUTS("<rrd xmlns=\"https://oss.oetiker.ch/rrdtool/rrdtool-dump.xml\" "
                "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n");
        CB_PUTS("\txsi:schemaLocation=\"https://oss.oetiker.ch/rrdtool/rrdtool-dump.xml "
                "https://oss.oetiker.ch/rrdtool/rrdtool-dump.xsd\">\n");
    } else {
        CB_PUTS("<!-- Round Robin Database Dump -->\n");
        CB_PUTS("<rrd>\n");
    }

    if (atoi(rrd.stat_head->version) <= 3) {
        CB_FMTS("\t<version>%s</version>\n", RRD_VERSION3);
    } else {
        CB_FMTS("\t<version>%s</version>\n", rrd.stat_head->version);
    }
    
    CB_FMTS("\t<step>%lu</step> <!-- Seconds -->\n",
        rrd.stat_head->pdp_step);

    /* Keep the integer element intact for older readers and scripts. */
    if (rrd.live_head->last_up_usec)
        CB_FMTS("\t<!--rrdtool:last_up_usec=%06ld-->\n",
                rrd.live_head->last_up_usec);
    CB_FMTS("\t<lastupdate>%" G_GINT64_FORMAT "</lastupdate> <!-- %s -->\n\n",
            (gint64) rrd.live_head->last_up,
            xml_date(date, sizeof(date), rrd.live_head->last_up));
    for (i = 0; i < rrd.stat_head->ds_cnt; i++) {
        CB_PUTS("\t<ds>\n");

        CB_PUTS("\t\t<name> ");
        if (xml_text(cb, user, rrd.ds_def[i].ds_nam) != 0)
            goto err_out;
        CB_PUTS(" </name>\n");

        CB_FMTS("\t\t<type> %s </type>\n", rrd.ds_def[i].dst);

        if (dst_conv(rrd.ds_def[i].dst) != DST_CDEF) {
            CB_FMTS("\t\t<minimal_heartbeat>%lu</minimal_heartbeat>\n",
                    rrd.ds_def[i].par[DS_mrhb_cnt].u_cnt);

            CB_FMTS("\t\t<min>%s</min>\n",
                    xml_number(number, rrd.ds_def[i].par[DS_min_val].u_val));
            
            CB_FMTS("\t\t<max>%s</max>\n",
                    xml_number(number, rrd.ds_def[i].par[DS_max_val].u_val));
        } else {        /* DST_CDEF */
            rpn_compact2str((rpn_cdefds_t *) &rrd.ds_def[i].par[DS_cdef],
                            rrd.ds_def, rrd.stat_head->ds_cnt, &cdef);
            CB_PUTS("\t\t<cdef> ");
            if (!cdef || xml_text(cb, user, cdef) != 0)
                goto err_out;
            free(cdef);
            cdef = NULL;
            CB_PUTS(" </cdef>\n");
        }

        CB_PUTS("\n\t\t<!-- PDP Status -->\n");
        CB_PUTS("\t\t<last_ds>");
        if (xml_text(cb, user, rrd.pdp_prep[i].last_ds) != 0)
            goto err_out;
        CB_PUTS("</last_ds>\n");

        CB_FMTS("\t\t<value>%s</value>\n",
                xml_number(number, rrd.pdp_prep[i].scratch[PDP_val].u_val));

        CB_FMTS("\t\t<unknown_sec> %lu </unknown_sec>\n",
            rrd.pdp_prep[i].scratch[PDP_unkn_sec_cnt].u_cnt);

        CB_PUTS("\t</ds>\n\n");
    }

    CB_PUTS("\t<!-- Round Robin Archives -->\n");

    rra_base = rrd_file->header_len;
    rra_next = rra_base;

    for (i = 0; i < rrd.stat_head->rra_cnt; i++) {

        long long timer = 0;

        rra_start = rra_next;
        rra_next += (rrd.stat_head->ds_cnt
                     * rrd.rra_def[i].row_cnt * sizeof(rrd_value_t));

        if (rrd.rra_def[i].pdp_cnt == 0 || rrd.stat_head->pdp_step == 0) {
            rrd_set_error("invalid RRA %u: pdp_cnt or pdp_step is zero", i);
            rrd_free(&rrd);
            rrd_close(rrd_file);
            return (-1);
        }

        CB_PUTS("\t<rra>\n");

        CB_FMTS("\t\t<cf>%s</cf>\n", rrd.rra_def[i].cf_nam);

        CB_FMTS("\t\t<pdp_per_row>%lu</pdp_per_row> <!-- %lu seconds -->\n\n",
            rrd.rra_def[i].pdp_cnt,
            rrd.rra_def[i].pdp_cnt * rrd.stat_head->pdp_step);

        /* support for RRA parameters */
        CB_PUTS("\t\t<params>\n");

        switch (rrd_cf_conv(rrd.rra_def[i].cf_nam)) {
        case CF_HWPREDICT:
        case CF_MHWPREDICT:
            CB_FMTS("\t\t<hw_alpha>%s</hw_alpha>\n",
                    xml_number(number, rrd.rra_def[i].par[RRA_hw_alpha].u_val));

            CB_FMTS("\t\t<hw_beta>%s</hw_beta>\n",
                    xml_number(number, rrd.rra_def[i].par[RRA_hw_beta].u_val));

            CB_FMTS("\t\t<dependent_rra_idx>%lu</dependent_rra_idx>\n",
                rrd.rra_def[i].par[RRA_dependent_rra_idx].u_cnt);
            break;
        case CF_SEASONAL:
        case CF_DEVSEASONAL:
            CB_FMTS("\t\t<seasonal_gamma>%s</seasonal_gamma>\n",
                    xml_number(number, rrd.rra_def[i].par[RRA_seasonal_gamma].u_val));

            CB_FMTS("\t\t<seasonal_smooth_idx>%lu</seasonal_smooth_idx>\n",
                rrd.rra_def[i].par[RRA_seasonal_smooth_idx].u_cnt);

            if (atoi(rrd.stat_head->version) >= 4) {
                CB_FMTS("\t\t<smoothing_window>%s</smoothing_window>\n",
                        xml_number(number, rrd.rra_def[i].par[RRA_seasonal_smoothing_window].u_val));
            }

            CB_FMTS("\t\t<dependent_rra_idx>%lu</dependent_rra_idx>\n",
                rrd.rra_def[i].par[RRA_dependent_rra_idx].u_cnt);
            break;
        case CF_FAILURES:
            CB_FMTS("\t\t<delta_pos>%s</delta_pos>\n",
                    xml_number(number, rrd.rra_def[i].par[RRA_delta_pos].u_val));

            CB_FMTS("\t\t<delta_neg>%s</delta_neg>\n",
                    xml_number(number, rrd.rra_def[i].par[RRA_delta_neg].u_val));

            CB_FMTS("\t\t<window_len>%lu</window_len>\n",
                rrd.rra_def[i].par[RRA_window_len].u_cnt);

            CB_FMTS("\t\t<failure_threshold>%lu</failure_threshold>\n",
                rrd.rra_def[i].par[RRA_failure_threshold].u_cnt);

            /* fall thru */
        case CF_DEVPREDICT:
            CB_FMTS("\t\t<dependent_rra_idx>%lu</dependent_rra_idx>\n",
                rrd.rra_def[i].par[RRA_dependent_rra_idx].u_cnt);
            break;
        case CF_AVERAGE:
        case CF_MAXIMUM:
        case CF_MINIMUM:
        case CF_LAST:
        default:
            CB_FMTS("\t\t<xff>%s</xff>\n",
                    xml_number(number, rrd.rra_def[i].par[RRA_cdp_xff_val].u_val));
            break;
        }

        CB_PUTS("\t\t</params>\n");
        CB_PUTS("\t\t<cdp_prep>\n");

        for (ii = 0; ii < rrd.stat_head->ds_cnt; ii++) {
            unsigned long ivalue;

            CB_PUTS("\t\t\t<ds>\n");
            /* support for exporting all CDP parameters */
            /* parameters common to all CFs */
            /* primary_val and secondary_val do not need to be saved between updates
             * so strictly speaking they could be omitted.
             * However, they can be useful for diagnostic purposes, so are included here. */
            value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                scratch[CDP_primary_val].u_val;
            CB_FMTS("\t\t\t<primary_value>%s</primary_value>\n",
                    xml_number(number, value));

            value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                scratch[CDP_secondary_val].u_val;
            CB_FMTS("\t\t\t<secondary_value>%s</secondary_value>\n",
                    xml_number(number, value));

            switch (rrd_cf_conv(rrd.rra_def[i].cf_nam)) {
            case CF_HWPREDICT:
            case CF_MHWPREDICT:
                value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_hw_intercept].u_val;
                CB_FMTS("\t\t\t<intercept>%s</intercept>\n",
                        xml_number(number, value));

                value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_hw_last_intercept].u_val;
                CB_FMTS("\t\t\t<last_intercept>%s</last_intercept>\n",
                        xml_number(number, value));

                value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_hw_slope].u_val;
                CB_FMTS("\t\t\t<slope>%s</slope>\n",
                        xml_number(number, value));

                value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_hw_last_slope].u_val;
                CB_FMTS("\t\t\t<last_slope>%s</last_slope>\n",
                        xml_number(number, value));

                ivalue = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_null_count].u_cnt;
                CB_FMTS("\t\t\t<nan_count>%lu</nan_count>\n", ivalue);

                ivalue = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_last_null_count].u_cnt;
                CB_FMTS("\t\t\t<last_nan_count>%lu</last_nan_count>\n", ivalue);
                break;
            case CF_SEASONAL:
            case CF_DEVSEASONAL:
                value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_hw_seasonal].u_val;
                CB_FMTS("\t\t\t<seasonal>%s</seasonal>\n",
                        xml_number(number, value));

                value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_hw_last_seasonal].u_val;
                CB_FMTS("\t\t\t<last_seasonal>%s</last_seasonal>\n",
                        xml_number(number, value));

                ivalue = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                    scratch[CDP_init_seasonal].u_cnt;
                CB_FMTS("\t\t\t<init_flag>%lu</init_flag>\n", ivalue);
                break;
            case CF_DEVPREDICT:
                break;
            case CF_FAILURES:
            {
                unsigned short vidx;
                unsigned long window_len =
                    rrd.rra_def[i].par[RRA_window_len].u_cnt;
                char *violations_array = (char *) ((void *)
                    rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].scratch);

                /* window_len is read straight from the file and is only
                 * bounded to MAX_FAILURES_WINDOW_LEN when it is set via
                 * rrd_create/rrd_tune; a hand-crafted file can carry an
                 * arbitrary value here, which would otherwise walk
                 * violations_array (a fixed MAX_CDP_PAR_EN-element buffer)
                 * out of bounds. */
                if (window_len > MAX_FAILURES_WINDOW_LEN) {
                    rrd_set_error("invalid RRA %u: window_len %lu out of range",
                                  i, window_len);
                    rrd_free(&rrd);
                    rrd_close(rrd_file);
                    return (-1);
                }

                CB_PUTS("\t\t\t<history>");
                for (vidx = 0; vidx < window_len; ++vidx) {
                    CB_FMTS("%d", violations_array[vidx]);
                }
                CB_PUTS("</history>\n");
            }
                break;
            case CF_AVERAGE:
            case CF_MAXIMUM:
            case CF_MINIMUM:
            case CF_LAST:
            default:
                value = rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].scratch[CDP_val].u_val;
                CB_FMTS("\t\t\t<value>%s</value>\n",
                        xml_number(number, value));

                CB_FMTS("\t\t\t<unknown_datapoints>%lu</unknown_datapoints>\n",
                    rrd.cdp_prep[i * rrd.stat_head->ds_cnt + ii].
                        scratch[CDP_unkn_pdp_cnt].u_cnt);
                break;
            }
            CB_PUTS("\t\t\t</ds>\n");
        }
        CB_PUTS("\t\t</cdp_prep>\n");

        CB_PUTS("\t\t<database>\n");
        if (rrd_seek(rrd_file, (rra_start + (rrd.rra_ptr[i].cur_row + 1)
                                * rrd.stat_head->ds_cnt
                                * sizeof(rrd_value_t)), SEEK_SET) != 0)
            goto cleanup;   /* rrd_seek has set the error */
        /* rrd_open keeps (row_cnt - 1) * pdp_cnt * pdp_step within int64_t */
        timer = -(long long) (rrd.rra_def[i].row_cnt - 1);
        ii = rrd.rra_ptr[i].cur_row;
        for (ix = 0; ix < rrd.rra_def[i].row_cnt; ix++) {
            ii++;
            if (ii >= rrd.rra_def[i].row_cnt) {
                if (rrd_seek(rrd_file, rra_start, SEEK_SET) != 0)
                    goto cleanup;
                ii = 0; /* wrap if max row cnt is reached */
            }
            now = (rrd.live_head->last_up
                   - rrd.live_head->last_up
                   % (rrd.rra_def[i].pdp_cnt * rrd.stat_head->pdp_step))
                + (time_t) (timer * (long long) rrd.rra_def[i].pdp_cnt
                            * (long long) rrd.stat_head->pdp_step);

            timer++;
            CB_FMTS("\t\t\t<!-- %s / %" G_GINT64_FORMAT " --> <row>",
                    xml_date(date, sizeof(date), now), (gint64) now);
            for (iii = 0; iii < rrd.stat_head->ds_cnt; iii++) {
                ssize_t   got = rrd_read(rrd_file, &my_cdp, sizeof(my_cdp));

                if (got != (ssize_t) sizeof(my_cdp)) {
                    rrd_set_error("error reading '%s': %s", filename,
                                  got < 0 ? rrd_strerror(errno)
                                  : "unexpected end of file");
                    goto cleanup;
                }
                CB_FMTS("<v>%s</v>",
                        xml_number(number, my_cdp));
            }
            CB_PUTS("</row>\n");
        }
        CB_PUTS("\t\t</database>\n\t</rra>\n");
    }

    CB_PUTS("</rrd>\n");

    rrd_free(&rrd);

    return rrd_close(rrd_file);

err_out:
    rrd_set_error("error writing output file: %s", rrd_strerror(errno));
cleanup:
    free(cdef);
    rrd_free(&rrd);
    rrd_close(rrd_file);
    return (-1);

//Undefining the previously defined shortcuts
//See start of this function
#undef CB_PUTS
#undef CB_FMTS
//End of macro undefining

}

static char *str_opt_xmlheader(int header) {
    switch (header) {
        case 1:
            return "dtd";
        case 2:
            return "xsd";
        default:
            return "none";
    }
}

static int parse_opt_xmlheader(const char *header) {
    if (strcmp(header, "dtd") == 0) {
        return 1;
    } else if (strcmp(header, "xsd") == 0) {
        return 2;
    } else if (strcmp(header, "none") == 0) {
        return 0;
    }
    return -1;
}


static size_t rrd_dump_opt_cb_fileout(
    const void *data,
    size_t len,
    void *user)
{
    return fwrite(data, 1, len, (FILE *)user);
}

int rrd_dump_opt_r(
    const char *filename,
    const char *outname,
    int opt_noheader)
{
    FILE     *out_file;
    int       res;

    out_file = NULL;
    if (outname) {
        if (!(out_file = rrd_fopen(outname, "we"))) {
            return (-1);
        }
    } else {
        out_file = stdout;
    }

    if (rrdc_is_any_connected()) {
        res = rrdc_dump(filename, str_opt_xmlheader(opt_noheader),
                rrd_dump_opt_cb_fileout, (void *)out_file);
    } else {
        res = rrd_dump_cb_r(filename, opt_noheader,
                rrd_dump_opt_cb_fileout, (void *)out_file);
    }

    if (fflush(out_file) != 0) {
        rrd_set_error("error flushing output: %s", rrd_strerror(errno));
        res = -1;
    }
    if (out_file != stdout) {
        fclose(out_file);
        if (res != 0)
            unlink(outname);
    }

    return res;
}

/* backward compatibility with 1.2.x */
int rrd_dump_r(
    const char *filename,
    char *outname)
{
    return rrd_dump_opt_r(filename, outname, 0);
}

int rrd_dump(
    int argc,
    const char **argv)
{
    int       opt;
    struct optparse_long longopts[] = {
        {"daemon",    'd', OPTPARSE_REQUIRED},
        {"header",    'h', OPTPARSE_REQUIRED},
        {"no-header", 'n', OPTPARSE_NONE},
        {0},
    };
    struct optparse options;
    int       rc;
    /** 
     * 0 = no header
     * 1 = dtd header
     * 2 = xsd header
     */
    int       opt_header = 1;
    char     *opt_daemon = NULL;

    /* init rrd clean */

    optparse_init(&options, argc, argv);
    while ((opt = optparse_long(&options, longopts, NULL)) != -1) {
        switch (opt) {
        case 'd':
            if (opt_daemon != NULL) {
                    free (opt_daemon);
            }
            opt_daemon = strdup(options.optarg);
            if (opt_daemon == NULL) {
                rrd_set_error ("strdup failed.");
                return (-1);
            }
            break;

        case 'n':
           opt_header = 0;
           break;

        case 'h':
           opt_header = parse_opt_xmlheader(options.optarg);
           break;

        default:
            rrd_set_error("usage rrdtool %s [--header|-h {none,xsd,dtd}]\n"
                          "[--no-header|-n]\n"
                          "[--daemon|-d address]\n"
                          "file.rrd [file.xml]", options.argv[0]);
            if (opt_daemon != NULL) {
            	free(opt_daemon);
            }
            return (-1);
            break;
        }
    } /* while (opt != -1) */

    if ((options.argc - options.optind) < 1 || (options.argc - options.optind) > 2) {
        rrd_set_error("usage rrdtool %s [--header|-h {none,xsd,dtd}]\n"
                      "[--no-header|-n]\n"
                      "[--daemon|-d address]\n"
                       "file.rrd [file.xml]", options.argv[0]);
        if (opt_daemon != NULL) {
            free(opt_daemon);
        }
        return (-1);
    }

    /* a daemon was named but cannot be reached: do not dump a local file */
    if (rrdc_connect(opt_daemon) != 0)
        rc = -1;
    else
        rc = rrdc_flush_if_daemon(opt_daemon, options.argv[options.optind]);
    if (opt_daemon != NULL) {
    	free(opt_daemon);
    }
    if (rc) return (rc);

    if ((options.argc - options.optind) == 2) {
        rc = rrd_dump_opt_r(options.argv[options.optind], options.argv[options.optind + 1], opt_header);
    } else {
        rc = rrd_dump_opt_r(options.argv[options.optind], NULL, opt_header);
    }

    return rc;
}
/*
 * vim: set sw=4 sts=4 ts=4 et fdm=marker :
 */
