- `rrdtool graph`, `xport` and `fetch` through rrdcached are now about as
  fast as reading the file directly; they were 15 to 50 times slower. Both the
  client and rrdcached must be updated to get the full speed, older versions
  still work together. (#1062) @Jellyfrog
- `rrdtool fetch -r` now also works through rrdcached, which always returned
  the finest resolution before. In the rrdcached protocol, `FETCH` and
  `FETCHBIN` take `step=<seconds>` after the start and end time. (#1062)
  @Jellyfrog
- librrd has the new functions `rrd_client_fetch_r2()` and `rrdc_fetch_r2()`,
  which ask rrdcached for selected data sources and a resolution. (#1062)
  @Jellyfrog
