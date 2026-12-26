/*****************************************************************************
 * RRDtool 1.11.0 Copyright by Tobi Oetiker, 1997-2026
 *****************************************************************************
 * rrd_cli_json.c  JSON output of the rrdtool command line client
 *****************************************************************************/

#include "rrd_tool.h"
#include "rrd_cli_json.h"

#include <ctype.h>
#include <locale.h>

/* A command with JSON output and its options that take a value. They are
 * needed to tell the option --json from an argument of another option, as in
 * "--daemon --json". Keep them in step with the library functions. */
struct json_command {
    const char *name;
    void      (*run) (int argc, const char **argv);
    const char *short_opts;
    const char *long_opts[5];
};

/* {{{ JSON values */

/* Length of the UTF-8 sequence at p (NUL terminated), 0 if it is not valid */
static size_t utf8_length(
    const unsigned char *p)
{
    size_t    length, i;

    if (*p >= 0xc2 && *p <= 0xdf)
        length = 2;
    else if (*p >= 0xe0 && *p <= 0xef)
        length = 3;
    else if (*p >= 0xf0 && *p <= 0xf4)
        length = 4;
    else
        return 0;
    for (i = 1; i < length; i++)
        if (p[i] < 0x80 || p[i] > 0xbf)
            return 0;
    /* overlong forms, surrogates, above U+10FFFF */
    if ((*p == 0xe0 && p[1] < 0xa0) ||
        (*p == 0xed && p[1] >= 0xa0) ||
        (*p == 0xf0 && p[1] < 0x90) || (*p == 0xf4 && p[1] >= 0x90))
        return 0;
    return length;
}

/* Print the first size bytes of value. File names can hold any byte; each
 * one that is not part of valid UTF-8 becomes U+FFFD. */
static void json_string_n(
    const char *value,
    size_t size)
{
    const unsigned char *p = (const unsigned char *) value;
    const unsigned char *end = p + size;

    putchar('"');
    while (p < end) {
        size_t    length = 1;

        if (*p == '"' || *p == '\\') {
            printf("\\%c", *p);
        } else if (*p < 0x20) {
            printf("\\u%04x", *p);
        } else if (*p < 0x80) {
            putchar(*p);
        } else if ((length = utf8_length(p)) != 0) {
            fwrite(p, 1, length, stdout);
        } else {
            fputs("\\ufffd", stdout);
            length = 1;
        }
        p += length;
    }
    putchar('"');
}

static void json_string(
    const char *value)
{
    json_string_n(value, strlen(value));
}

/* The last value given to update. The library takes everything that starts
 * with U for unknown; files of old versions have "UNKN". */
static void json_last_ds(
    const char *value)
{
    if (*value == 'U')
        fputs("null", stdout);
    else
        json_string(value);
}

static void json_number(
    double value)
{
    char      number[64];
    const char *radix;
    char     *point;
    int       digits;

    if (isnan(value)) {
        fputs("null", stdout);
        return;
    }
    if (isinf(value)) {
        fputs(value < 0 ? "\"-Infinity\"" : "\"Infinity\"", stdout);
        return;
    }
    /* the shortest form that reads back as the same number */
    for (digits = 15; digits <= 17; digits++) {
        snprintf(number, sizeof(number), "%.*g", digits, value);
        if (strtod(number, NULL) == value)
            break;
    }
    radix = localeconv()->decimal_point;
    point = *radix ? strstr(number, radix) : NULL;
    if (point)
        printf("%.*s.%s", (int) (point - number), number,
               point + strlen(radix));
    else
        fputs(number, stdout);
}

/* }}} */

/* {{{ info */

/* "ds[NAME].field": return the field and the length of NAME, which starts
 * at key + 3. Return NULL for any other key. */
static const char *ds_field(
    const char *key,
    size_t *name_len)
{
    const char *p, *end = NULL;

    if (strncmp(key, "ds[", 3) != 0)
        return NULL;
    /* a field name has no bracket, so the last one ends the name */
    for (p = key + 3; (p = strstr(p, "].")) != NULL; p++)
        end = p;
    if (end == NULL)
        return NULL;
    *name_len = (size_t) (end - (key + 3));
    return end + 2;
}

/* "PREFIX[INDEX].field": return the field and the index, or NULL */
static const char *indexed_field(
    const char *key,
    const char *prefix,
    unsigned long *index)
{
    size_t    len = strlen(prefix);
    char     *end;

    if (strncmp(key, prefix, len) != 0 || key[len] != '['
        || !isdigit((unsigned char) key[len + 1]))
        return NULL;
    *index = strtoul(key + len + 1, &end, 10);
    if (end[0] != ']' || end[1] != '.')
        return NULL;
    return end + 2;
}

static void json_member(
    const char *name,
    const rrd_info_t *info)
{
    json_string(name);
    putchar(':');
    switch (info->type) {
    case RD_I_VAL:
        json_number(info->value.u_val);
        break;
    case RD_I_CNT:
        printf("%lu", info->value.u_cnt);
        break;
    case RD_I_INT:
        printf("%d", info->value.u_int);
        break;
    case RD_I_STR:
        if (strcmp(name, "last_ds") == 0)
            json_last_ds(info->value.u_str);
        else
            json_string(info->value.u_str);
        break;
    default:           /* info has no binary data */
        fputs("null", stdout);
        break;
    }
}

static void json_info_ds(
    const rrd_info_t *info)
{
    const char *field, *name = NULL;
    size_t    len, name_len = 0;

    for (; info; info = info->next) {
        if ((field = ds_field(info->key, &len)) == NULL)
            continue;
        /* compare the names as well: an old rrdcached sends no index */
        if (name == NULL || strcmp(field, "index") == 0
            || len != name_len || strncmp(info->key + 3, name, len) != 0) {
            fputs(name ? "},{\"name\":" : "{\"name\":", stdout);
            name = info->key + 3;
            name_len = len;
            json_string_n(name, name_len);
        }
        putchar(',');
        json_member(field, info);
    }
    if (name)
        putchar('}');
}

static void json_info_rra(
    const rrd_info_t *info)
{
    const char *field, *cdp_field;
    unsigned long index, cdp_index, rra = 0, cdp = 0;
    int       in_rra = 0, in_cdp = 0;

    for (; info; info = info->next) {
        if ((field = indexed_field(info->key, "rra", &index)) == NULL)
            continue;
        cdp_field = indexed_field(field, "cdp_prep", &cdp_index);

        /* the cdp_prep entries are the last ones of an RRA */
        if (in_cdp && (cdp_field == NULL || index != rra)) {
            fputs("}]", stdout);
            in_cdp = 0;
        }
        if (!in_rra || index != rra) {
            printf("%s{\"index\":%lu", in_rra ? "}," : "", index);
            in_rra = 1;
            rra = index;
        }
        if (cdp_field == NULL) {
            putchar(',');
            json_member(field, info);
            continue;
        }
        if (!in_cdp)
            fputs(",\"cdp_prep\":[{", stdout);
        else
            fputs(cdp_index != cdp ? "},{" : ",", stdout);
        in_cdp = 1;
        cdp = cdp_index;
        json_member(cdp_field, info);
    }
    if (in_cdp)
        fputs("}]", stdout);
    if (in_rra)
        putchar('}');
}

static void json_info(
    int argc,
    const char **argv)
{
    rrd_info_t *info = rrd_info(argc, argv), *item;
    size_t    len;
    unsigned long index;

    if (info == NULL && !rrd_test_error())
        rrd_set_error("info returned no data");
    /* info can come with an error, for example when the daemon was not
     * reachable and the file was read without it */
    if (!rrd_test_error()) {
        putchar('{');
        for (item = info; item; item = item->next) {
            if (ds_field(item->key, &len)
                || indexed_field(item->key, "rra", &index))
                continue;
            json_member(item->key, item);
            putchar(',');
        }
        fputs("\"ds\":[", stdout);
        json_info_ds(info);
        fputs("],\"rra\":[", stdout);
        json_info_rra(info);
        fputs("]}\n", stdout);
    }
    rrd_info_free(info);
}

/* }}} */

static void json_fetch(
    int argc,
    const char **argv)
{
    time_t    start, end, ti;
    unsigned long step, ds_cnt, i;
    rrd_value_t *data, *value;
    char    **ds_namv;

    if (rrd_fetch(argc, argv, &start, &end, &step, &ds_cnt, &ds_namv,
                  &data) != 0)
        return;
    if (!rrd_test_error()) {
        printf("{\"start\":%lld,\"end\":%lld,\"step\":%lu,\"ds_names\":[",
               (long long) start, (long long) end, step);
        for (i = 0; i < ds_cnt; i++) {
            if (i)
                putchar(',');
            json_string(ds_namv[i]);
        }
        fputs("],\"data\":[", stdout);
        value = data;
        for (ti = start + step; ti <= end; ti += step) {
            printf("%s[%lld", value == data ? "" : ",", (long long) ti);
            for (i = 0; i < ds_cnt; i++) {
                putchar(',');
                json_number(*value++);
            }
            putchar(']');
        }
        fputs("]}\n", stdout);
    }
    for (i = 0; i < ds_cnt; i++)
        free(ds_namv[i]);
    free(ds_namv);
    free(data);
}

static void json_lastupdate(
    int argc,
    const char **argv)
{
    time_t    last_update;
    unsigned long ds_cnt, i;
    char    **ds_namv, **last_ds;

    if (rrd_lastupdate_v(argc, argv, &last_update, &ds_cnt, &ds_namv,
                         &last_ds) != 0)
        return;
    if (!rrd_test_error()) {
        printf("{\"last_update\":%lld,\"ds\":{", (long long) last_update);
        for (i = 0; i < ds_cnt; i++) {
            if (i)
                putchar(',');
            json_string(ds_namv[i]);
            putchar(':');
            json_last_ds(last_ds[i]);
        }
        fputs("}}\n", stdout);
    }
    for (i = 0; i < ds_cnt; i++) {
        free(ds_namv[i]);
        free(last_ds[i]);
    }
    free(ds_namv);
    free(last_ds);
}

static const struct json_command json_commands[] = {
    {"info", json_info, "d", {"daemon"}},
    {"fetch", json_fetch, "rsed", {"resolution", "start", "end", "daemon"}},
    {"lastupdate", json_lastupdate, "d", {"daemon"}},
    {NULL, NULL, NULL, {NULL}}
};

/* Is the argument after arg the value of the option arg? */
static int value_follows(
    const struct json_command *command,
    const char *arg)
{
    int       i;

    if (arg[0] != '-')
        return 0;
    if (arg[1] == '-') {
        for (i = 0; command->long_opts[i]; i++)
            if (strcmp(arg + 2, command->long_opts[i]) == 0)
                return 1;
        return 0;
    }
    /* "-Fd ADDRESS", but not "-dADDRESS" */
    for (arg++; *arg; arg++)
        if (strchr(command->short_opts, *arg))
            return arg[1] == '\0';
    return 0;
}

int rrd_cli_json(
    int argc,
    const char **argv)
{
    const struct json_command *command = json_commands;
    const char **args;
    int       i, count = 0, options = 1, json = 0;

    while (command->name && strcmp(command->name, argv[0]) != 0)
        command++;
    if (command->name == NULL)
        return 0;

    if ((args = malloc((argc + 1) * sizeof(*args))) == NULL) {
        rrd_set_error("allocating arguments");
        return 1;
    }
    /* the library does not know --json: hand over the other arguments */
    for (i = 0; i < argc; i++) {
        if (options && strcmp(argv[i], "--json") == 0) {
            json = 1;
            continue;
        }
        args[count++] = argv[i];
        if (options && strcmp(argv[i], "--") == 0)
            options = 0;
        else if (options && i + 1 < argc && value_follows(command, argv[i]))
            args[count++] = argv[++i];
    }
    args[count] = NULL;
    if (json)
        command->run(count, args);
    free(args);
    return json;
}
