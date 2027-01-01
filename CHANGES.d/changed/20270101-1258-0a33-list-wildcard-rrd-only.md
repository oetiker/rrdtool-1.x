- `rrdtool list '/dir/*'` showed every matching name, also directories and
  files such as `notes.txt`. A path with `*` or `?` now lists only RRD files:
  regular files, or links to them, whose name ends in `.rrd`. @oetiker
