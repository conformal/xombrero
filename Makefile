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
SRCS+= wk2.c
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

EXT= xombrero-ext.so

CLEANFILES += ${.CURDIR}/javascript.h javascript.h tooltip.h help.h xombrero.cat1 xombrero.core ${EXT}

JSFILES += hinting.js
JSFILES += input-focus.js
JSFILES += autoscroll.js
JSFILES += xt.js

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
	${CC} ${EXT_CFLAGS} ${CPPFLAGS} ${CFLAGS} ${LDFLAGS} -fPIC -shared -o $@ \
		${.CURDIR}/ext/xombrero-ext.c ${EXT_LDFLAGS}

beforeinstall: ${EXT}
	install -m 755 -d ${EXTDIR}
	install -m 755 ${EXT} ${EXTDIR}
	install -m 755 -d ${PREFIX}/bin
	install -m 755 -d ${PREFIX}/man/man1/
	install -m 755 -d ${PREFIX}/share/xombrero
	install -m 755 -d ${PREFIX}/share/applications
	install -m 644 ${.CURDIR}/xombrero.css ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombrero.desktop ${PREFIX}/share/applications
	install -m 644 ${.CURDIR}/xombreroicon16.png ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon32.png ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon48.png ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon64.png ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon128.png ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/xombreroicon256.png ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/favicon.ico ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/tld-rules ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/style.css ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/hsts-preload ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/user-agent-headers ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/http-accept-headers ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/torenabled.ico ${PREFIX}/share/xombrero
	install -m 644 ${.CURDIR}/tordisabled.ico ${PREFIX}/share/xombrero

${PROG} ${OBJS} beforedepend: javascript.h tooltip.h help.h

.include <bsd.prog.mk>
