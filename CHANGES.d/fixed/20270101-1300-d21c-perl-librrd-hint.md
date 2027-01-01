- Building the Perl module RRDs without the RRDtool source tree stopped with
  only "pkg-config --cflags librrd failed" when librrd was not installed. The
  message names the missing package again: "Try: brew install rrdtool (macOS)
  or apt install librrd-dev (Debian/Ubuntu)". @oetiker
