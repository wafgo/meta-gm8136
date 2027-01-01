# SPDX-License-Identifier: GPL-2.0-only
CC := arm-linux-gnu-gcc
CFLAGS := -march=armv5te -msoft-float -O3 -Wall -Wextra -Wno-unused-function \
          -nostdlib -static -fno-builtin
SRCS := main.c jpeg_enc.c hw.c rec.c rtsp.c http_ndcp.c
OUT := ../trivision-camd

all: $(OUT)

$(OUT): $(SRCS) sys.h jpeg_enc.h hw.h rec.h rtsp.h http_ndcp.h
	$(CC) $(CFLAGS) -Wno-comment -o $@ $(SRCS)

clean:
	rm -f $(OUT)
