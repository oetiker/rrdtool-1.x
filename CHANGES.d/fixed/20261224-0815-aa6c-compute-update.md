- `rrdtool update` of a file whose data sources are all COMPUTE wrote the
  first value through an uninitialized index; it now refuses the value
  with "found extra data on update argument". An update with no value,
  such as `N:`, still works. @somethingwithproof
