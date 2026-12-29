- `rrdtool list --recursive` and the rrdcached `LIST RECURSIVE` command
  never finished, and used ever more memory, on a tree containing a
  symbolic link to its own or a parent directory. They no longer descend
  into symlinked directories, so rrdcached also no longer lists files
  outside its base directory through such a link; symlinked RRD files are
  still listed. @oetiker
