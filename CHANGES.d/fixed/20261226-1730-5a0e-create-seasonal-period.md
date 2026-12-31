- `rrdtool create` crashed with "Floating point exception" when the seasonal
  period of an `RRA:HWPREDICT` or `RRA:MHWPREDICT` was 0 or not a number. It
  now fails with "Invalid seasonal period 0: must be at least 1". @oetiker
- A seasonal period above 65535 made seasonal RRAs of the wrong length, for
  example 4464 rows for a period of 70000, or crashed `rrdtool create`. Such
  periods now work. @oetiker
