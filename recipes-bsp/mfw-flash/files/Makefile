CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra

all: mfw-flash

mfw-flash: mfw-flash.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

clean:
	rm -f mfw-flash

.PHONY: all clean
