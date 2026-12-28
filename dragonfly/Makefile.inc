# This build is untested: it follows the headers and the make files of
# DragonFly BSD, but nobody has built or used it there.  The Makefile in the
# root of the source includes this file.

SRCS+= dragonfly.c
.PATH: ${.CURDIR}/dragonfly
