- Reads through rrdcached (`graph`, `xport`, `fetch` with `--daemon` or
  `RRDCACHED_ADDRESS`) are now about as fast as reads of the file itself.
  They were 15 to 50 times slower, because every fetch returned all data
  sources of the file at the finest resolution, as text. The client now
  asks only for the data sources the graph uses, asks for the graph's
  resolution so the daemon reads a coarser RRA where there is one, and
  reads the reply in binary (`FETCHBIN`). `FETCH` and `FETCHBIN` take a
  new `step=<seconds>` argument for this, and `rrdtool fetch -r` now works
  through the daemon. With an older daemon the client leaves out what it
  refuses, so it still works there. librrd has the new functions
  `rrd_client_fetch_r2()` and `rrdc_fetch_r2()`. (#1062)
