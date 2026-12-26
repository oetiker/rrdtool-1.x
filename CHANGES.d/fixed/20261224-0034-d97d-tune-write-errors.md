- `rrdtool tune` reported success when it could not write its changes
  back to the RRD, for example on a full disk, leaving the file only
  partly updated. It now fails with "writing header of '...' failed:
  No space left on device". @oetiker
- `rrdtool tune --window-length` and `--failure-threshold` did not clear
  the recorded failures (`<history>` in `rrdtool dump`) on builds without
  mmap, such as the Windows (MinGW) build, so old violations counted
  against the new window. @oetiker
- When one option of `rrdtool tune` was wrong, for example
  `--minimum nosuchds:0` ("unknown data source name 'nosuchds'"), tune
  failed but kept the changes of the options before it. tune now changes
  nothing unless all its options are valid. @oetiker
