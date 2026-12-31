CC=cc
CFLAGS=-O3 -march=native -Wall -Wextra -std=c11 -I/usr/include/freetype2
LDFLAGS=-s -lX11 -lXft -lfontconfig

all: cast
cast: main.c spell.h
	$(CC) $(CFLAGS) -o $@ main.c $(LDFLAGS)
clean:
	rm -f cast
install: cast
	install -Dm755 cast /usr/local/bin/cast
.PHONY: all clean install
