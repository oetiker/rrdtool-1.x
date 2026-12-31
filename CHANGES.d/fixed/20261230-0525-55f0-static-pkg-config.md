- On native builds, `pkg-config --static --libs librrd` now includes
  library search paths supplied by pkg-config for dependencies installed
  outside the default directories. Running configure again with a cache
  keeps the dependency flags. @somethingwithproof
