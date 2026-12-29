- `rrdtool graph --use-nan-for-all-missing-data` failed with "fetch step is
  zero" when an RRD file was missing and the graph covered less than 100
  seconds. It now draws the graph without that data. @oetiker
