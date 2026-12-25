- `make check` in the rrdcached test styles created its socket
  directories (`rrdtest.XXXXXX`) in /tmp whenever TMPDIR was longer than
  40 characters. They now go into TMPDIR whenever the socket paths fit
  there, and /tmp is used only after a message saying TMPDIR is too long.
  `make clean` also removes `graph-incomplete-file.err` and
  `cached/first-last-error.out`. @oetiker
