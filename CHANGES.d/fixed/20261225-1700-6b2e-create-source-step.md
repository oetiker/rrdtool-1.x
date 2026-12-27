- `rrdtool create --source` with a `--step` different from that of the
  source RRD stored a wrong first value: a constant input of 5 could show up
  as 25 when going from 300 to 60 seconds, as 1 when going from 60 to 300
  seconds, or as unknown. The first value is now correct. @somethingwithproof
