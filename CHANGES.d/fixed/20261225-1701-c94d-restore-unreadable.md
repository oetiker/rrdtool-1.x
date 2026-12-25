- `rrdtool restore` wrote an RRD that no command could open from a dump with
  a `<step>` or `<pdp_per_row>` of 0 or an unknown `<version>`. It now fails
  with the error that opening the file would give, such as "header pdp_step
  is zero", writes nothing, and with `-f` leaves the existing file alone.
  `restore`, `create` and `tune` also refuse an RRA whose time span is too
  large, with "time span is too large". @somethingwithproof
