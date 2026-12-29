- `rrdtool create` now fails when the rrdcached named with `--daemon` or
  `RRDCACHED_ADDRESS` cannot be reached. Before, it created the file on the
  local machine and reported success. @oetiker
- `dump`, `fetch`, `first`, `last`, `lastupdate`, `info`, `list`, `graph`
  and `graphv` no longer show the data of a local file before the error
  "Unable to connect to rrdcached". `graph` with
  `--use-nan-for-all-missing-data` leaves the data of that daemon empty.
  @oetiker
- On Windows, the message "Unable to connect to rrdcached" now gives the
  Winsock error number as the reason. @oetiker
