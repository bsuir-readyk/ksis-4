CC      = gcc
CFLAGS  = -Wall -Wextra -O2

all: server client

server: server.c proto.h
	$(CC) $(CFLAGS) -o $@ server.c

client: client.c proto.h
	$(CC) $(CFLAGS) -o $@ client.c

test: server client test.c
	$(CC) $(CFLAGS) -o run_tests test.c
	./run_tests

clean:
	rm -f server client run_tests

.PHONY: all test clean
