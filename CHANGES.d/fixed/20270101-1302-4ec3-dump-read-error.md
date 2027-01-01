- `rrdtool dump` printed wrong values and exited with status 0 when it could not
  read the data of the RRD file, for example after a disk error, if RRDtool was
  built with `--disable-mmap`. It now fails with "error reading '...':
  Input/output error" and does not leave an output file. @oetiker
