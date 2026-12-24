- `rrdtool create` accepted `nan` for the xff, `alpha`, `beta`, `gamma`
  and `smoothing-window=` of an RRA. A smoothing window outside 0 to 1,
  which `restore` accepts, made `update` read past the SEASONAL RRA;
  update now fails with "smoothing window ... is not between 0 and 1".
  Running out of memory while smoothing no longer leads to a
  use-after-free. @somethingwithproof
- A Holt-Winters RRA with a seasonal period of 1 crashed `update` as soon
  as an update skipped more than two steps. @somethingwithproof
