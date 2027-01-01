CROSS_COMPILE ?= arm-linux-gnu-
CC ?= $(CROSS_COMPILE)gcc
TARGET ?= trivision-camd

CAMD_CFLAGS := -O3 -Wall -Wextra -Wno-unused-function \
               -nostdlib -static -fno-builtin -fno-stack-protector -Wno-comment
SRCS := main.c jpeg_enc.c hw.c rec.c rtsp.c http_ndcp.c

all: $(TARGET)

$(TARGET): $(SRCS) sys.h hw.h jpeg_enc.h rec.h rtsp.h http_ndcp.h
	$(CC) $(CFLAGS) $(CAMD_CFLAGS) -o $@ $(SRCS)

clean:
	rm -f $(TARGET)

.PHONY: all clean
