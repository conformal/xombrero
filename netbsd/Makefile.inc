# This build is untested: it follows the headers and the make files of NetBSD,
# but nobody has built or used it there.  The Makefile in the root of the source
# includes this file.

SRCS+= netbsd.c
.PATH: ${.CURDIR}/netbsd
MANDIR= ${PREFIX}/man
# no HTML manual; a warning is not an error
MKHTML= no
NOGCCERROR= yes
