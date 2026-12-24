- `rrdtool tune --aberrant-reset` together with `DS:`, `DEL:` or `RRA:`
  arguments kept the learnt seasonal values of the reset data source
  (the SEASONAL and DEVSEASONAL rows in `rrdtool dump`) on builds without
  mmap, such as the Windows (MinGW) build. These rows are now unknown
  after the reset, as on other builds. @oetiker
