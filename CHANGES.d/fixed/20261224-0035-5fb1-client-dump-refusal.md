- A program that dumped an RRD through rrdcached with the client library
  got the daemon's refusal, such as "-1 ...: failed to stat: No such file
  or directory", written into its dump output as well as reported as the
  error. The refusal is now only reported as the error. @oetiker
