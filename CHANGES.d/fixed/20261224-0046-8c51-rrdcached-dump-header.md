- `rrdtool dump --daemon` ignored `--header xsd`, `--header none` and
  `--no-header` and always wrote the `<!DOCTYPE rrd SYSTEM ...>` header.
  rrdcached now honours the header type the client sends with `DUMP`;
  older daemons still send the DTD header. @oetiker
