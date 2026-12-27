- `rrdtool create` now refuses `nan` for the xff, `alpha`, `beta`, `gamma`
  and `smoothing-window=` of an RRA.
  @somethingwithproof
- A restored file with a smoothing window outside 0 to 1 could crash
  `rrdtool update`. Smoothing now fails with "smoothing window ... is not
  between 0 and 1".
  @somethingwithproof
- `rrdtool update` crashed on a Holt-Winters RRA with a seasonal period of 1
  when an update skipped more than two steps.
  @somethingwithproof
