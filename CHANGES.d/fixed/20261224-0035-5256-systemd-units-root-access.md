- With the shipped systemd units, every local user could create and overwrite
  any file as root through `/tmp/rrdcached.sock`. The socket is now
  `/run/rrdcached/rrdcached.sock`, open to root only, and rrdcached refuses
  files outside `/var/lib/rrdcached/db`. Before you upgrade a system that uses
  these units, read "Systemd units" in the rrdcached manual page: clients need
  the new address, and RRD files in another directory need a setting.
  @somethingwithproof
- Starting `rrdcached.service` now also starts `rrdcached.socket`, without
  which it had no socket to listen on. (#1143) @somethingwithproof
- `make install` puts the systemd units below `--prefix` instead of always into
  `/usr/lib/systemd/system`. Use `--prefix=/usr` or
  `--with-systemdsystemunitdir=` for the old place. @somethingwithproof
