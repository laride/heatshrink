PROJECT = heatshrink
OPTIMIZE = -O3
WARN = -Wall -Wextra -pedantic #-Werror
WARN += -Wmissing-prototypes
WARN += -Wstrict-prototypes
WARN += -Wmissing-declarations

PYTHON ?= python3
CPPFLAGS += -Iinclude
CFLAGS += -std=c99 -g ${WARN} ${OPTIMIZE}

.PHONY: all libraries test ci clean install uninstall TAGS

all: heatshrink libraries

libraries: libheatshrink_static.a libheatshrink_dynamic.a

test:
	CC="${CC}" ${PYTHON} tests/native/run_all.py
ci: test

clean:
	${RM} -f heatshrink *.o *.os *.od *.core *.a TAGS

TAGS:
	etags *.c include/*.h

# Installation
PREFIX ?=	/usr/local
INSTALL ?=	install
RM ?=		rm

install: libraries heatshrink
	${INSTALL} -d "${DESTDIR}${PREFIX}/bin" "${DESTDIR}${PREFIX}/lib" "${DESTDIR}${PREFIX}/include"
	${INSTALL} -m 755 heatshrink "${DESTDIR}${PREFIX}/bin/"
	${INSTALL} -m 644 libheatshrink_static.a libheatshrink_dynamic.a "${DESTDIR}${PREFIX}/lib/"
	${INSTALL} -m 644 ${HEADERS} "${DESTDIR}${PREFIX}/include/"

uninstall:
	${RM} -f "${DESTDIR}${PREFIX}/bin/heatshrink"
	${RM} -f "${DESTDIR}${PREFIX}/lib/libheatshrink_static.a"
	${RM} -f "${DESTDIR}${PREFIX}/lib/libheatshrink_dynamic.a"
	${RM} -f $(foreach header,${HEADERS},"${DESTDIR}${PREFIX}/include/$(notdir ${header})")

# Internal targets and rules

OBJS = heatshrink_encoder.o heatshrink_decoder.o
HEADERS = $(wildcard include/*.h)

DYNAMIC_OBJS= $(OBJS:.o=.od)
STATIC_OBJS=  $(OBJS:.o=.os)

# Libraries should be built separately for versions
# with and without dynamic allocation.
CFLAGS_STATIC = ${CFLAGS} -DHEATSHRINK_DYNAMIC_ALLOC=0
CFLAGS_DYNAMIC = ${CFLAGS} -DHEATSHRINK_DYNAMIC_ALLOC=1

heatshrink: heatshrink.od libheatshrink_dynamic.a
	${CC} ${LDFLAGS} -o $@ $^ ${CFLAGS_DYNAMIC} ${LDLIBS}

libheatshrink_static.a: ${STATIC_OBJS}
	${AR} -rcs $@ $^

libheatshrink_dynamic.a: ${DYNAMIC_OBJS}
	${AR} -rcs $@ $^

%.od: %.c ${HEADERS} Makefile
	${CC} ${CPPFLAGS} -c -o $@ $< ${CFLAGS_DYNAMIC}

%.os: %.c ${HEADERS} Makefile
	${CC} ${CPPFLAGS} -c -o $@ $< ${CFLAGS_STATIC}

