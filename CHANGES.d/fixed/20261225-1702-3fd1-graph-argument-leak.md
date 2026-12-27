- Programs that draw many graphs through librrd, such as a long-running
  `rrdtool -`, lost some memory each time a graph argument failed with "is
  not a valid function name" or "too many positional arguments".
  @somethingwithproof
