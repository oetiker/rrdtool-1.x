- `rrdtool dump --daemon` reported success for half a dump when rrdcached
  stopped or the connection broke during the dump. It now fails with "the
  connection to rrdcached ended before the dump was complete". @oetiker
