- `rrdtool list --recursive` and the rrdcached `LIST RECURSIVE` command
  returned an incomplete list without any error when they ran out of
  memory while listing a subdirectory. They now fail with "Cannot allocate
  memory"; subdirectories that cannot be read are still skipped. @oetiker
