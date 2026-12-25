/*****************************************************************************
 * RRDtool 1.11.0 Copyright by Tobi Oetiker, 1997-2026
 *****************************************************************************
 * rrd_cli_json.h  JSON output of the rrdtool command line client
 *****************************************************************************/

#ifndef RRD_CLI_JSON_H
#define RRD_CLI_JSON_H

/* argv[0] is the command. When it is one with JSON output and --json is
 * among its options, run it, print the result as one line of JSON and
 * return 1. On failure nothing is printed and the rrd error is set.
 * Otherwise return 0 and leave argv alone. */
int       rrd_cli_json(
    int argc,
    const char **argv);

#endif
