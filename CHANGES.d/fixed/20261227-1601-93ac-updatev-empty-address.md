- `rrdtool updatev` refused to run with "The "RRDCACHED_ADDRESS" environment
  variable is defined" when that variable was empty. It now updates the file,
  as it always did when the variable holds an address. @oetiker
