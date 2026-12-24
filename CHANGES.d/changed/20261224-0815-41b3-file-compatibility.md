- `rrdtool create` accepted `PREV(<name>)` in a COMPUTE data source, but
  every `update` of the file then failed with "VDEF made it into
  rpn_calc... aborting". create now refuses it, like the plain PREV that
  COMPUTE already rejects. @somethingwithproof
- `rrdtool create` accepted a SEASONAL, DEVSEASONAL, DEVPREDICT or
  FAILURES RRA whose RRA number pointed past the last RRA or at an RRA of
  the wrong kind, and the next `update` crashed; `restore` and crafted
  files had the same effect. create and restore now refuse such a
  definition, and `update` of such a file fails with "RRA 1 (SEASONAL)
  refers to RRA 99, ...". Earlier releases left such links behind when
  `tune` deleted an RRA in front of the Holt-Winters RRAs; `info`, `fetch`
  and `dump` still read those files, and the links can be repaired in the
  dump and restored. @somethingwithproof
- `rrdtool tune --step` of earlier releases could leave more unknown
  seconds in the current step than the new step is long. `update` now
  clamps the count to the step before using it, and `tune --step` no
  longer leaves such a count. A step change now works on its own,
  without an accompanying archive or data source edit. @somethingwithproof
- `rrdtool tune -d <ds>:COMPUTE` turned a data source into COMPUTE without
  a program, after which `info` and `dump` crashed; changing a COMPUTE data
  source to another type broke it the same way. tune now refuses both
  changes, and refuses to set heartbeat or limits on COMPUTE data sources.
  Opening a file whose COMPUTE program is unterminated, uses an
  unknown operator or names a missing data source fails with an error
  instead of crashing `info`, `dump` and `update`. A program that uses an
  operator `create` refuses in COMPUTE (TIME, LTIME, STEPWIDTH, PREV,
  NEW*, COUNT, TREND, TRENDNAN, PREDICT, PREDICTSIGMA, PREDICTPERC) is
  refused the same way; `PREV(<name>)`, which earlier releases of create
  accepted, still opens and round-trips through dump and restore. @somethingwithproof
- `rrdtool tune DEL:<ds>` left COMPUTE data sources that use a later data
  source reading the wrong one, and `tune DELRRA` left the Holt-Winters
  RRAs behind it linked to the wrong RRAs. tune now renumbers both, and
  refuses to delete a data source or RRA that a remaining one needs.
  Refusing a structural change also discards other edits in the command.
  @somethingwithproof
- Opening an RRD now checks more of its header: the product of an RRA's
  steps and the file's step must not overflow (`rrdtool first` divided by
  zero), the current row must lie inside the RRA, the last update time
  must not be negative, and data source names, types, consolidation
  functions, last values and the version must be terminated.
  @somethingwithproof
- Running out of memory while `info` or `dump` printed a COMPUTE program
  lost the part already printed. @somethingwithproof
- Compatibility: these are refused now and were accepted before.
  - Every command (`info`, `dump`, `fetch`, `graph`, `update`, `tune`, ...)
    refuses a file with an unterminated DS name, type, CF name, last value
    or version ("... has an unterminated name or type", "... has an
    invalid version field"); version 0 ("can't handle RRD file version
    0000"); a current row past the end of its RRA ("RRA 0 cur_row 5 is
    past its 5 rows"); a pdp count whose product with the step overflows
    ("RRA 0 pdp_cnt ... is too large for step 300") or an RRA spanning
    more than 2^63 seconds ("RRA 0 time span is too large"); a last update
    before 1970 or with microseconds outside 0 to 999999 ("has an invalid
    last update time"); and a COMPUTE program as described above
    ("COMPUTE program refers to DS 1 of 1"). The last one includes files
    in which `tune DEL` of an earlier release removed the data sources a
    COMPUTE DS used.
  - `update` refuses Holt-Winters links past the last RRA or at an RRA of
    the wrong kind, also in files from `tune DELRRA` of earlier releases
    and from `create` with an explicit RRA number of the wrong kind.
    `info`, `fetch` and `dump` still read them.
  - `create`, `restore` and `tune` refuse to write such links; `tune`
    also refuses every change that rewrites a file that has them.
  - `restore` refuses a dump whose `<lastupdate>` is negative ("lastupdate
    -100 is negative"); it used to write a file that no command opens.
  - `tune` refuses `-d` to or from COMPUTE ("cannot change data source c
    from COMPUTE to GAUGE"), deleting a data source a COMPUTE DS uses
    ("cannot delete DS a: COMPUTE DS c uses it"), deleting every data
    source or RRA, and deleting an RRA a remaining Holt-Winters RRA needs
    ("cannot delete RRA 2: the HWPREDICT RRA that is left depends on it").
  @somethingwithproof
