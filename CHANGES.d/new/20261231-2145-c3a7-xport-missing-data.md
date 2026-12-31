- `rrdtool xport` has the option `-Z` (`--use-nan-for-all-missing-data`), like
  `rrdtool graph`. A missing RRD file or data source gives unknown values
  instead of an error. (#1350) @Thomas-Gelf
