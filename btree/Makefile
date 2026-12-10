CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -O0 -g
INCLUDES=-Iinclude
SRC=src/btree.c src/banco.c

all: mini_banco

mini_banco: $(SRC) src/main.c
	$(CC) $(CFLAGS) $(INCLUDES) $(SRC) src/main.c -o mini_banco

test: $(SRC) tests/test_btree.c
	$(CC) $(CFLAGS) $(INCLUDES) $(SRC) tests/test_btree.c -o test_btree
	./test_btree

clean:
	rm -f mini_banco test_btree *.dat *.idx

.PHONY: all test clean