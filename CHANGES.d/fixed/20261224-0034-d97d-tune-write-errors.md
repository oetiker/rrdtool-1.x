- `rrdtool tune` reported success when it could not write its changes
  back to the RRD, for example on a full disk, leaving the file only
  partly updated. It now fails with "writing header of '...' failed:
  No space left on device". @oetiker
