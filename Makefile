CC:=gcc
CFLAGS:=-O2 -I/usr/include/freetype2
LDLIBS:=-lXrandr -lX11
CLIBIN:=brightness
BINS:=$(CLIBIN)

all: $(BINS)

$(CLIBIN): cli.c
	$(CC) $(CFLAGS) $(LDLIBS) -o $@ $^

.PHONY: clear
clear:
	rm -f $(BINS)
