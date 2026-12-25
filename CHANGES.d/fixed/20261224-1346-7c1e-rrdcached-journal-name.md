- rrdcached with a journal (`-j`) stopped at every start, for example with
  "*** buffer overflow detected ***", when the journal directory held a file
  with a long name starting with `rrd.journal`, which a client could create
  there with `CREATE`. It now reads only files named like its own journals,
  such as `rrd.journal.1798113509.123456`, and ignores a renamed copy such
  as `rrd.journal.1798113509.123456.bak`. Reported by Weicheng Lin, Laile Xi
  and Kejin Xu. @oetiker
