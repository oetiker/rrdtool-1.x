## Process this file with automake to produce Makefile.in

SUFFIXES = .pod .pl .1 .3 .man .html .txt .pm .pdf .inc

AUTOMAKE_OPTIONS        =  foreign

#ACLOCAL_M4 = $(top_srcdir)/config/aclocal.m4

POD_BASE = bin_dec_hex.pod        rrddump.pod            rrdgraph_examples.pod  rrdrestore.pod         rrdupdate.pod  \
      cdeftutorial.pod       rrdfetch.pod           rrdgraph_graph.pod     rrdthreads.pod         rrdxport.pod   \
      rpntutorial.pod        rrdfirst.pod           rrdgraph_rpn.pod       rrdtool.pod            rrdcached.pod  \
      rrd-beginners.pod      rrdinfo.pod            rrdtune.pod            rrdbuild.pod           rrdflushcached.pod   \
      rrdcgi.pod             rrdgraph.pod           rrdlast.pod            rrdlastupdate.pod      rrdcreate.pod  \
      rrdgraph_data.pod      rrdresize.pod          rrdtutorial.pod        rrd_pdpcalc.pod        rrdlist.pod \
      rrdverify.pod

# pages for optional features: installed when the feature is built, but
# always in the tarball, so its contents do not depend on configure options
POD_OPTIONAL = rrdgraph_libdbi.pod rrdrados.pod rrdlua.pod rrdpython.pod rrdruby.pod

POD = $(POD_BASE)

if BUILD_LIBDBI
  POD += rrdgraph_libdbi.pod
endif

if BUILD_LIBRADOS
  POD += rrdrados.pod
endif

if BUILD_LUA
  POD += rrdlua.pod
endif

if BUILD_PYTHON
  POD += rrdpython.pod
endif

if BUILD_RUBY
  POD += rrdruby.pod
endif

POD3 = librrd.pod

PMP = RRDs.pod RRDp.pod

MAN = $(POD:.pod=.1)
MAN3 = $(POD3:.pod=.3)
TXT = $(MAN:.1=.txt) $(MAN3:.3=.txt)
HTML = $(POD:.pod=.html) $(POD3:.pod=.html) $(PMP:.pod=.html)
PDF = $(MAN:.1=.pdf) $(MAN3:.3=.pdf)

DIST_POD = $(POD_BASE) $(POD_OPTIONAL)
DIST_MAN = $(DIST_POD:.pod=.1)
GENERATED_EXTRADIST = $(DIST_POD:.pod=.html) $(POD3:.pod=.html) $(PMP:.pod=.html) \
	$(DIST_MAN) $(MAN3) $(DIST_MAN:.1=.txt) $(MAN3:.3=.txt) $(PMP) \
	$(DIST_MAN:.1=.pdf) $(MAN3:.3=.pdf)
CLEANFILES = $(GENERATED_EXTRADIST) pod2htm*.tmp

# what should go into the distribution
EXTRA_DIST= $(GENERATED_EXTRADIST) $(DIST_POD) $(POD3) rrdtool-dump.dtd rrdtool-dump.xsd rrdtool-xport.dtd mkpdf.sh

idocdir = $(RRDTXTDIR)
idoc_DATA = $(POD) $(TXT)
ihtmldir = $(RRDHTMLDIR)
ihtml_DATA = $(HTML)
imandir = $(mandir)/man1
iman_DATA = $(MAN)
iman3dir = $(mandir)/man3
iman3_DATA = $(MAN3)

all-local: link man txt html-local

.src.pod:
	perl -n -e 'if (/^=include\s+(\S+)/){open F,"$$1.inc" || die $$?;print <F>; close F} else {print}'  $<  > $@

.pod.1 .pm.1 .pl.1:
	$(AM_V_GEN)@POD2MAN@ --release=$(VERSION) --center=rrdtool $<  > $@

.pod.3:
	$(AM_V_GEN)@POD2MAN@ --release=$(VERSION) --center=rrdtool --section=3 $< > $@

.1.txt .3.txt:
	$(AM_V_GEN)GROFF_NO_SGR=1 @NROFF@ -man -Tlp @NROFF_WBREAK@ $< > $@

.1.pdf .3.pdf:
	$(AM_V_GEN)$(SHELL) $(srcdir)/mkpdf.sh '@TROFF@' '@PS2PDF@' $< $@

.pm.html .pod.html .pl.html:
	$(AM_V_GEN)@POD2HTML@ --infile=$< --outfile=$@ --noindex --htmlroot=. --podpath=. --title=$*

RRDs.pod:
	$(AM_V_GEN)$(LN_S) $(top_srcdir)/bindings/perl-shared/RRDs.pm RRDs.pod

RRDp.pod:
	$(AM_V_GEN)$(LN_S) $(top_srcdir)/bindings/perl-piped/RRDp.pm RRDp.pod

link: RRDp.pod RRDs.pod

man: $(MAN) $(MAN3)

html-local: $(HTML)

txt: $(TXT)

pdf-local: $(PDF)

pod: $(POD) $(POD3)

install-data-hook:
	$(AM_V_GEN)cd $(DESTDIR)$(ihtmldir) && rm -f index.html && $(LN_S) rrdtool.html index.html

uninstall-hook:
	rm -f $(DESTDIR)$(ihtmldir)/index.html
