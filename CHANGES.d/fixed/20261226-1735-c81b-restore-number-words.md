- `rrdtool restore` took every text with "nan" or "inf" in it as a number, so
  `<v>banana</v>` became NaN. It now fails with "line 40: 'banana' is not a
  number", and other bad numbers give this message too. @oetiker
- `rrdtool restore` read `-1.#INF`, from dumps made on old Windows systems, as
  +infinity, and refused `-1.#IND`. They are now read as -infinity and
  NaN. @oetiker
