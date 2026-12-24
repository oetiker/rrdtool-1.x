- `rrdtool restore` of a dump with `<version>0003</version>` stored a
  smoothing window of 0 for the SEASONAL and DEVSEASONAL RRAs, so once the
  file was lifted to version 0004 `rrdtool info` showed
  `smoothing_window = 0.0000000000e+00` and smoothing was off. Restore now
  stores the window of 0.05 that version 0003 files always use. @oetiker
