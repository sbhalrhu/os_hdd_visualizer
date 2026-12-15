CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2

all: filestorageoptimizer

filestorageoptimizer: filestorageoptimizer.c filestorageoptimizer.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ filestorageoptimizer.c $(LDLIBS)

clean:
	rm -f filestorageoptimizer

.PHONY: all clean
