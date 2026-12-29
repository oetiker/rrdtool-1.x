- `rrdtool update` of a file that has only COMPUTE data sources now works with
  `N:`. A value, as in `N:1`, is refused with "found extra data on update
  argument"; before, it could crash.
  @somethingwithproof
