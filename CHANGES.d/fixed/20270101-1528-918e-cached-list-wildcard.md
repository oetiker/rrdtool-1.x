- `rrdtool list` through rrdcached failed for every path with `*` or `?`, with
  "stat .../*/a.rrd: No such file or directory". The last part of the path can
  now contain wildcards, as without a daemon. Listing a single file below a
  directory with `.rrd` in its name works now too. @oetiker
