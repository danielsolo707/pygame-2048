# 2048 -- terminal edition.  One file, no libraries beyond libc.
CC      = gcc
CFLAGS  = -O2 -Wall -Wextra -std=c99

2048: main.c
	$(CC) $(CFLAGS) -o 2048 main.c

test: 2048
	./2048 --test

clean:
	rm -f 2048

.PHONY: test clean
