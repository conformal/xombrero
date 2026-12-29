PREFIX?=/usr/local
BINDIR=${PREFIX}/bin
EXTDIR=${PREFIX}/lib/xombrero
CFLAGS+= -DXT_DS_RESOURCE_DIR=\"$(PREFIX)/share/xombrero/\"
CFLAGS+= -DXT_EXT_DIR=\"${EXTDIR}\"

PROG=xombrero
MAN=xombrero.1

DEBUG= -g

SRCS= cookie.c inspector.c marco.c about.c whitelist.c settings.c inputfocus.c
SRCS+= history.c completion.c tldlist.c externaleditor.c unix.c xombrero.c
SRCS+= wk2.c mcp.c adblock.c adlist.c
CFLAGS+= -O2 -Wall -Wno-format-extra-args -Wunused -Wextra -Wno-unused-parameter
CFLAGS+= -Wno-missing-field-initializers -Wno-sign-compare
CFLAGS+= -Wno-deprecated-declarations -Wfloat-equal ${DEBUG}
CFLAGS+= -I. -I${.CURDIR}
LDADD= -lutil
LIBS+= gtk+-3.0
LIBS+= webkit2gtk-4.1
LIBS+= libsoup-3.0
LIBS+= gnutls
LIBS+= x11
EXT_LIBS= webkit2gtk-web-extension-4.1 libsoup-3.0
GTK_CFLAGS!= pkg-config --cflags $(LIBS)
GTK_LDFLAGS!= pkg-config --libs $(LIBS)
CFLAGS+= $(GTK_CFLAGS)
LDADD+= $(GTK_LDFLAGS)
EXT_CFLAGS!= pkg-config --cflags $(EXT_LIBS)
EXT_LDFLAGS!= pkg-config --libs $(EXT_LIBS)
BUILDVERSION != sh "${.CURDIR}/buildver.sh"
.if !${BUILDVERSION} == ""
CPPFLAGS+= -DXOMBRERO_BUILDSTR=\"$(BUILDVERSION)\"
.endif

MANDIR= ${PREFIX}/man/man

# the parts of FreeBSD, NetBSD and DragonFly BSD
XT_OS!= uname -s | tr A-Z a-z
.if exists(${.CURDIR}/${XT_OS}/Makefile.inc)
.include "${.CURDIR}/${XT_OS}/Makefile.inc"
.endif

EXT= xombrero-ext.so

CLEANFILES += ${.CURDIR}/javascript.h javascript.h tooltip.h help.h xombrero.cat1 xombrero.core ${EXT} mcp-test

JSFILES += hinting.js
JSFILES += input-focus.js
JSFILES += autoscroll.js
JSFILES += xt.js
JSFILES += hosts.js
JSFILES += consent.js
JSFILES += mcp.js

.for _js in ${JSFILES}
JSCURDIR += ${.CURDIR}/${_js}
.endfor

javascript.h: ${JSFILES} js-merge-helper.pl
	perl ${.CURDIR}/js-merge-helper.pl \
		${JSCURDIR} > javascript.h

tooltip.h: ${MAN} ascii2txt.pl txt2tooltip.pl
	mandoc -Tascii ${.CURDIR}/${MAN} | \
		perl ${.CURDIR}/ascii2txt.pl | \
		perl ${.CURDIR}/txt2tooltip.pl > tooltip.h || \
		{ rm -f tooltip.h; exit 1; }

help.h: ${MAN} man2help.pl
	mandoc -Tascii ${.CURDIR}/${MAN} | \
		perl ${.CURDIR}/man2help.pl > help.h || \
		{ rm -f help.h; exit 1; }

all: ${EXT}

${EXT}: ext/xombrero-ext.c
	${CC} ${EXT_CFLAGS} ${CPPFLAGS} ${CFLAGS} ${LDFLAGS:N-pie} -fPIC \
		-shared -o $@ \
		${.CURDIR}/ext/xombrero-ext.c ${EXT_LDFLAGS}

beforeinstall: ${EXT}
	install -m 755 -d ${DESTDIR}${EXTDIR}
	install -m 755 ${EXT} ${DESTDIR}${EXTDIR}
	install -m 755 -d ${DESTDIR}${PREFIX}/bin
	install -m 755 -d ${DESTDIR}${PREFIX}/man/man1/
	install -m 755 -d ${DESTDIR}${PREFIX}/share/xombrero
	install -m 755 -d ${DESTDIR}${PREFIX}/share/applications
	install -m 644 ${.CURDIR}/xombrero.css ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombrero.desktop ${DESTDIR}${PREFIX}/share/applications
	install -m 644 ${.CURDIR}/xombreroicon16.png ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon32.png ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon48.png ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon64.png ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon128.png ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon256.png ${DESTDIR}${PREFIX}/share/xombrero
	for i in 16 32 48 64 128 256; do \
		d=${DESTDIR}${PREFIX}/share/icons/hicolor/$${i}x$$i/apps; \
		install -m 755 -d $$d && \
		install -m 644 ${.CURDIR}/xombreroicon$$i.png \
		    $$d/xombrero.png || exit 1; \
	done
	install -m 644 ${.CURDIR}/favicon.ico ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/tld-rules ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/style.css ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/hsts-preload ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/user-agent-headers ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/http-accept-headers ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/torenabled.ico ${DESTDIR}${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/tordisabled.ico ${DESTDIR}${PREFIX}/share/xombrero

# TESTFLAGS: options for the runner, for example TESTFLAGS="-k cookies"
test: all
	python3 ${.CURDIR}/test/run.py --browser ${.OBJDIR}/${PROG} ${TESTFLAGS}

MCP_LIBS= libsoup-3.0 javascriptcoregtk-4.1 x11
MCP_CFLAGS!= pkg-config --cflags $(MCP_LIBS)
MCP_LDFLAGS!= pkg-config --libs $(MCP_LIBS)

mcp-test: test/mcp.c
	${CC} ${MCP_CFLAGS} ${CPPFLAGS} ${CFLAGS} ${LDFLAGS} -o $@ \
		${.CURDIR}/test/mcp.c ${MCP_LDFLAGS}

# TESTFLAGS: names of tests, for example TESTFLAGS="input look"
test-mcp: all mcp-test
	./mcp-test ${.OBJDIR}/${PROG} ${TESTFLAGS}

.PHONY: test test-mcp

beforedepend: javascript.h tooltip.h help.h

.include <bsd.prog.mk>

# bsd.prog.mk sets OBJS
${OBJS}: javascript.h tooltip.h help.h
