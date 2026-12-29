# osx/Makefile sets these two and includes this file
XT_OS?= linux
XT_LIBS?= libbsd

LIBS= gtk+-3.0 webkit2gtk-4.1 libsoup-3.0 gnutls $(XT_LIBS) x11
EXT_LIBS= webkit2gtk-web-extension-4.1 libsoup-3.0

CFLAGS+= -O2 -Wall -ggdb3
# the build needs these, so CFLAGS on the command line must not replace them
XT_CFLAGS= -D_GNU_SOURCE -I. -I.. $(shell pkg-config --cflags $(LIBS))
LDADD+= $(shell pkg-config --libs $(LIBS)) -ldl

PREFIX?= /usr/local
BINDIR?= $(PREFIX)/bin
APPDIR?= $(PREFIX)/share/applications
ICONDIR?= $(PREFIX)/share/icons/hicolor
ICONSIZES= 16 32 48 64 128 256
MANDIR?= $(PREFIX)/share/man
RESDIR?= $(PREFIX)/share/xombrero
EXTDIR?= $(PREFIX)/lib/xombrero
XT_CFLAGS+= -DXT_DS_RESOURCE_DIR=\"$(RESDIR)\" -DXT_EXT_DIR=\"$(EXTDIR)\"

SRCS= $(shell ls ../*.c)
SRCS+= $(XT_OS).c
OBJS= $(SRCS:.c=.o)
DEPS= $(addsuffix .depend, $(OBJS))

CC?= gcc
MANFMT?= $(shell command -v nroff > /dev/null && \
	echo nroff -c -Tascii -mandoc || echo mandoc -Tascii)

BUILDVERSION= $(shell sh $(CURDIR)/../buildver.sh)
ifneq ("${BUILDVERSION}", "")
XT_CFLAGS+= -DXOMBRERO_BUILDSTR=\"$(BUILDVERSION)\"
endif

all: xombrero ext/xombrero-ext.so

# the generated headers must exist before the first compile
$(OBJS): javascript.h tooltip.h help.h

ext/xombrero-ext.so: ../ext/xombrero-ext.c
	mkdir -p ext
	$(CC) $(shell pkg-config --cflags $(EXT_LIBS)) $(CPPFLAGS) $(CFLAGS) \
	$(LDFLAGS) -fPIC -shared -o $@ $< $(shell pkg-config --libs $(EXT_LIBS))

javascript.h: ../js-merge-helper.pl ../hinting.js ../input-focus.js \
    ../autoscroll.js ../xt.js ../hosts.js ../consent.js ../mcp.js
	perl ../js-merge-helper.pl ../hinting.js ../input-focus.js \
	../autoscroll.js ../xt.js ../hosts.js ../consent.js ../mcp.js > \
	javascript.h

tooltip.h: ../ascii2txt.pl ../txt2tooltip.pl ../xombrero.1
	$(MANFMT) ../xombrero.1 | \
	perl ../ascii2txt.pl | \
	perl ../txt2tooltip.pl > tooltip.h

help.h: ../man2help.pl ../xombrero.1
	$(MANFMT) ../xombrero.1 | \
	perl ../man2help.pl > help.h

xombrero: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $+ $(LDADD)

%.o: %.c
	@echo "Generating $@.depend"
	@$(CC) -MM $(XT_CFLAGS) $(CPPFLAGS) $(CFLAGS) $< | \
	sed 's,^.*\.o[ :]*,$@ $@.depend : ,g' > $@.depend
	$(CC) $(XT_CFLAGS) $(CPPFLAGS) $(CFLAGS) -o $@ -c $<

install: all
	install -m 755 -d $(DESTDIR)$(BINDIR)
	install -m 755 -d $(DESTDIR)$(MANDIR)/man1
	install -m 755 -d $(DESTDIR)$(RESDIR)
	install -m 755 -d $(DESTDIR)$(APPDIR)
	install -m 755 -d $(DESTDIR)$(EXTDIR)
	install -m 755 xombrero $(DESTDIR)$(BINDIR)
	install -m 755 ext/xombrero-ext.so $(DESTDIR)$(EXTDIR)
	install -m 644 ../xombrero.1 $(DESTDIR)$(MANDIR)/man1/xombrero.1
	install -m 644 ../xombrero.css $(DESTDIR)$(RESDIR)
	install -m 644 ../xombrero.desktop $(DESTDIR)$(APPDIR)
	install -m 644 ../xombreroicon16.png $(DESTDIR)$(RESDIR)
	install -m 644 ../xombreroicon32.png $(DESTDIR)$(RESDIR)
	install -m 644 ../xombreroicon48.png $(DESTDIR)$(RESDIR)
	install -m 644 ../xombreroicon64.png $(DESTDIR)$(RESDIR)
	install -m 644 ../xombreroicon128.png $(DESTDIR)$(RESDIR)
	install -m 644 ../xombreroicon256.png $(DESTDIR)$(RESDIR)
	for i in $(ICONSIZES); do \
		d=$(DESTDIR)$(ICONDIR)/$${i}x$$i/apps; \
		install -m 755 -d $$d && \
		install -m 644 ../xombreroicon$$i.png $$d/xombrero.png || \
		exit 1; \
	done
	install -m 644 ../favicon.ico $(DESTDIR)$(RESDIR)
	install -m 644 ../tld-rules $(DESTDIR)$(RESDIR)
	install -m 644 ../style.css $(DESTDIR)$(RESDIR)
	install -m 644 ../hsts-preload $(DESTDIR)$(RESDIR)
	install -m 644 ../user-agent-headers ${DESTDIR}$(RESDIR)
	install -m 644 ../http-accept-headers ${DESTDIR}$(RESDIR)
	install -m 644 ../torenabled.ico $(DESTDIR)$(RESDIR)
	install -m 644 ../tordisabled.ico $(DESTDIR)$(RESDIR)

# TESTFLAGS: options for the runner, for example TESTFLAGS="-k cookies"
test: all
	python3 ../test/run.py --browser ./xombrero $(TESTFLAGS)

MCP_LIBS= libsoup-3.0 javascriptcoregtk-4.1 x11

mcp-test: ../test/mcp.c
	$(CC) $(shell pkg-config --cflags $(MCP_LIBS)) $(CPPFLAGS) $(CFLAGS) \
	$(LDFLAGS) -o $@ $< $(shell pkg-config --libs $(MCP_LIBS))

# TESTFLAGS: names of tests, for example TESTFLAGS="input look"
test-mcp: all mcp-test
	./mcp-test $(CURDIR)/xombrero $(TESTFLAGS)

uninstall:
	rm -f $(DESTDIR)$(EXTDIR)/xombrero-ext.so
	rm -f $(DESTDIR)$(BINDIR)/xombrero
	rm -f $(DESTDIR)$(MANDIR)/man1/xombrero.1
	rm -f $(DESTDIR)$(APPDIR)/xombrero.desktop
	for i in $(ICONSIZES); do \
		rm -f $(DESTDIR)$(ICONDIR)/$${i}x$$i/apps/xombrero.png; \
	done
	rm -f $(DESTDIR)$(RESDIR)/xombreroicon16.png
	rm -f $(DESTDIR)$(RESDIR)/xombreroicon32.png
	rm -f $(DESTDIR)$(RESDIR)/xombreroicon48.png
	rm -f $(DESTDIR)$(RESDIR)/xombreroicon64.png
	rm -f $(DESTDIR)$(RESDIR)/xombreroicon128.png
	rm -f $(DESTDIR)$(RESDIR)/xombreroicon256.png
	rm -f $(DESTDIR)$(RESDIR)/xombrero.css
	rm -f $(DESTDIR)$(RESDIR)/favicon.ico
	rm -f $(DESTDIR)$(RESDIR)/tordisabled.ico
	rm -f $(DESTDIR)$(RESDIR)/torenabled.ico
	rm -f $(DESTDIR)$(RESDIR)/tld-rules
	rm -f $(DESTDIR)$(RESDIR)/style.css
	rm -f $(DESTDIR)$(RESDIR)/hsts-preload
	rm -f ${DESTDIR}$(RESDIR)/user-agent-headers
	rm -f ${DESTDIR}$(RESDIR)/http-accept-headers
	if [ -d $(DESTDIR)$(RESDIR) ]; then rmdir $(DESTDIR)$(RESDIR); fi
clean:
	rm -f xombrero mcp-test ext/xombrero-ext.so $(OBJS) $(DEPS)
	rm -f javascript.h
	rm -f tooltip.h
	rm -f help.h


-include $(DEPS)

# do not keep a header that is not complete
.DELETE_ON_ERROR:

.PHONY: all install test test-mcp clean
