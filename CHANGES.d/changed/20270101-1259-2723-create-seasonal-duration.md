- `rrdtool create` read only the number at the start of the seasonal period of
  HWPREDICT and MHWPREDICT, so `1d` and `1abc` both became a period of 1. A
  duration such as `1d` now gives the length of a day in steps, as it does for
  the rows, and other text is refused with "Invalid seasonal period 1abc: value
  has trailing garbage"; the same holds for RRAs added with `rrdtool tune`.
  @oetiker
