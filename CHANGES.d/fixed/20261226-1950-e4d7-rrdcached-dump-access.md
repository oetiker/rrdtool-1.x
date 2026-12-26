- `rrdcached -B` limits clients to files in the base directory, but a client
  that sent the `DUMP` command directly got RRD files from anywhere on the
  system. rrdcached now answers "Permission denied", as it does for `FETCH`
  and `INFO`; without `-B` nothing changes. @oetiker
