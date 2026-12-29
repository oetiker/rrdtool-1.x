- `rrdtool graph out.csv --imgformat CSV` (also TSV, SSV, XML, XMLENUM,
  JSON and JSONTIME) exited with status 0 and left a cut-short file
  when the disk filled up or the file size limit was reached. It now
  fails with "Could not write 'out.csv': No space left on device" (or
  the matching reason) and removes the incomplete file, as it already
  did for images. @oetiker
