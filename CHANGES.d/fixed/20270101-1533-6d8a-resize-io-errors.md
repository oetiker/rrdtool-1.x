- `rrdtool resize` exited with status 0 and left a wrong `resize.rrd` when it
  could not read the RRD file or write the new one, for example after a disk
  error, if RRDtool was built with `--disable-mmap`. It now fails with "error
  reading '...'" or "error writing 'resize.rrd'" and the reason, and removes
  the incomplete file. @oetiker
