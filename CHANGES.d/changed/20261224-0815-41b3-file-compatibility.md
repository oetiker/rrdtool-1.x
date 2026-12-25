- After `rrdtool tune DEL:<ds>`, a COMPUTE data source could read the wrong
  data source, and after `tune DELRRA:<index>` the Holt-Winters RRAs could use
  the wrong partner RRAs. `tune` now corrects these references, and refuses to
  delete a data source or RRA that a remaining one needs. A refused command
  leaves the file unchanged. @somethingwithproof
- `rrdtool info`, `dump` and `update` could crash on a file with a damaged
  COMPUTE expression. Such a file now opens: `update` stores unknown for that
  data source, and `info` and `dump` show the broken part as
  `MISSING_DS(<index>)` or `UNKNOWN_OP(<number>)`. @somethingwithproof
- `rrdtool create` accepted `PREV(<name>)` in a COMPUTE data source, and then
  every `update` failed with "VDEF made it into rpn_calc... aborting". `create`
  now refuses it, and `update` works again on existing files and stores unknown
  for that data source. @somethingwithproof
- `rrdtool tune` destroyed the expression of a COMPUTE data source when it set
  the heartbeat, minimum or maximum, and damaged a data source when it changed
  the type to COMPUTE. It now refuses both. A change from COMPUTE to another
  type needs `-h`, `-i` and `-a` in the same command. @somethingwithproof
- `rrdtool update` could crash on a Holt-Winters RRA whose RRA number is past
  the last RRA. `create`, `restore`, `tune` and `update` now report "refers to
  RRA 99, but there are only 5 RRAs". The example in the rrdcreate manual had a
  wrong RRA number; files made from it keep working. @somethingwithproof
- `rrdtool tune --step` did nothing without another structural change, and now
  works alone. A step such as `60s`, `5m` or `0` is an error; before, the unit
  or the option was ignored. @somethingwithproof
- All commands now refuse a file with a damaged header, for example with "cur_row
  5 is past its 5 rows" or "has an invalid last update time"; `rrdtool first`
  could crash on such a file. `restore` refuses a dump with a negative
  `<lastupdate>`. @somethingwithproof
- rrdtool could stop with "*** %n in writable segment detected ***" or print a
  garbled error when it refused a damaged file whose name or content has a `%`.
  It now prints the error text as it is. @somethingwithproof
