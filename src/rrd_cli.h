/*****************************************************************************
 * RRDtool 1.11.0 Copyright by Tobi Oetiker, 1997-2026
 *****************************************************************************
 * rrd_cli.h  Commands implemented in the rrdtool program, not in librrd
 *****************************************************************************/
#ifndef RRD_CLI_H
#define RRD_CLI_H

/* argv[0] is the command name. Sets the rrd error and returns -1 when the
 * file is not valid or cannot be checked. */
int       rrd_cli_verify(
    int argc,
    const char **argv);

#endif
