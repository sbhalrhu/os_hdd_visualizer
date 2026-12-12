CC = cc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2

all: filestorageoptimizer

filestorageoptimizer: disk_simulator.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f filestorageoptimizer

.PHONY: all clean
