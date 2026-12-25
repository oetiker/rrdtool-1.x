- `rrdtool tune --window-length` and `--failure-threshold` did not clear
  the recorded failures (`<history>` in `rrdtool dump`) on builds without
  mmap, such as the Windows (MinGW) build, so old violations counted
  against the new window. @oetiker
