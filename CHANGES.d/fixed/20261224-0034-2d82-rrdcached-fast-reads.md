- `rrdtool graph` and `xport` fetched a file again for every DEF on it
  when the file's RRA step was coarser than the graph's step, instead of
  once per file and consolidation function. A graph of AVERAGE, MIN and
  MAX of two data sources read the file six times instead of three. @Jellyfrog
