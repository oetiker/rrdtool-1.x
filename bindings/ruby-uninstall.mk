# Included after the Makefile mkmf generated, so the module is removed from
# the directory the install used, whatever options were passed to it.
.PHONY: rrdtool-uninstall
rrdtool-uninstall:
	rm -f "$(RUBYARCHDIR)/$(DLLIB)"
