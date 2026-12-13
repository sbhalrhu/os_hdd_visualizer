CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2

all: filestorageoptimizer

filestorageoptimizer: filestorageoptimizer.c filestorageoptimizer.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ backup_code.c $(LDLIBS)

clean:
	rm -f filestorageoptimizer

.PHONY: all clean
