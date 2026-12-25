- A C++ program that used the rrdcached client calls of `rrd_client.h`
  compiled but failed to link, with errors such as "undefined reference
  to `rrd_client_new(char const*)'". The header now declares them as C
  functions for C++ as well, as `rrd.h` already does. @oetiker
