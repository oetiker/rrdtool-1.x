- A program using the rrdcached client library whose connection broke
  could not send any more file names after connecting again, when the
  daemon's host name has several addresses and an early one refused the
  connection: the client forgot the daemon address on the way. It now
  keeps the address. @oetiker
