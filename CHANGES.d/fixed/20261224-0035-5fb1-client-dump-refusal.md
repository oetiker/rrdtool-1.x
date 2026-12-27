- A program that dumped an RRD through rrdcached with the client library
  got the daemon's refusal, such as "-1 ...: failed to stat: No such file
  or directory", written into its dump output as well as reported as the
  error. The refusal is now only reported as the error. @oetiker
- `rrdtool dump --daemon` ended without an error and with an empty dump
  when rrdcached closed the connection before it sent a reply. It now
  reports "rrdcached closed the connection without a reply". @oetiker
