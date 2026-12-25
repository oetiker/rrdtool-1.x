- A command talking to rrdcached, such as `rrdtool last --daemon`, hung
  forever when the daemon closed the connection in the middle of a reply
  line. It now fails with an error. @Jellyfrog
