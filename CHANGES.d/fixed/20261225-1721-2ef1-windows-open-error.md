- Windows: "ERROR: opening 'x.rrd': The system cannot find the file
  specified." was followed by an extra line break. In remote mode
  (`rrdtool -`) a program then read an empty line as the answer to its next
  command; the message is now a single line. @oetiker
