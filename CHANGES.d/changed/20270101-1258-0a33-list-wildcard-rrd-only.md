- `rrdtool list '/dir/*'` showed every matching name, also files such as
  `notes.txt`. A path with `*` or `?` now lists only directories and RRD files
  (names that end in `.rrd`), as `rrdtool list /dir` does. @oetiker
