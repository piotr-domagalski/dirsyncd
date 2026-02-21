BUILDDIR=build
BINDIR=tgt
SRCDIR=src
INCLUDEDIR=include

SOURCES=dirsyncd.c config_schema.c config.c networking.c server.c client.c hashmap.c dirwatcher.c serialisation.c proto.c
SRCFILES=$(patsubst %, ${SRCDIR}/%.c, $(SOURCES))
OBJFILES=$(patsubst %.c, ${BUILDDIR}/%.o, $(SOURCES))

CC = gcc
override CFLAGS += -Wall -g -I ${INCLUDEDIR} -lcyaml -lcrypto

${BINDIR}/dirsyncd: ${BINDIR} $(OBJFILES)
	${CC} ${CFLAGS} -o $@ $(filter-out $<,$^)

${BUILDDIR}/%.o: ${SRCDIR}/%.c ${BUILDDIR}
	${CC} ${CFLAGS} -c -o $@ $<

${BUILDDIR}:
	mkdir ${BUILDDIR}

${BINDIR}:
	mkdir ${BINDIR}

clean:
	rm -rf ${BUILDDIR}

cleanall: clean
	rm -rf ${BINDIR}

.PHONY: clean cleanall
