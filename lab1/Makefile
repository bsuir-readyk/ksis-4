CC      = gcc
CFLAGS  = -Wall -Wextra -O2

all: scanner

scanner: scanner.c
	$(CC) $(CFLAGS) -o $@ $<

test: scanner test.c
	$(CC) $(CFLAGS) -o run_tests test.c
	./run_tests

clean:
	rm -f scanner run_tests

.PHONY: all test clean
