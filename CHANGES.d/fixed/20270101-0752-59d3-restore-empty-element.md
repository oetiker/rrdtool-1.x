- `rrdtool restore` printed nothing and exited with status 0, without writing
  a file, when the dump had an empty `<params>` element or an empty `<ds>`
  element inside `<cdp_prep>`. It now fails with "<params> is empty" or
  "<ds> in <cdp_prep> is empty". @somethingwithproof
- `rrdtool restore` named the two elements the wrong way round in
  "expected <x> element but found <y>". @somethingwithproof
