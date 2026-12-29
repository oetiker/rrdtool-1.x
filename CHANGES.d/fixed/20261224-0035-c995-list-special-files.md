- `rrdtool list` and the rrdcached `LIST` command showed named pipes,
  sockets and device files whatever their name, also with `--recursive`
  and `LIST RECURSIVE`. They now show only directories and RRD files
  ending in `.rrd`. @oetiker
