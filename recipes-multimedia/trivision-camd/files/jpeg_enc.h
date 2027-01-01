/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Fast integer Baseline JPEG encoder (UYVY422 -> YUV 4:2:0 JFIF + RFC 2435 scan).
 * Computes frame average luma (for AE) and motion score in the same single pass.
 */
#ifndef CAMD_JPEG_ENC_H
#define CAMD_JPEG_ENC_H

#include "sys.h"

struct jpeg_enc_ctx {
	uint8_t q_luma[64];
	uint8_t q_chroma[64];
	int32_t inv_luma[64];
	int32_t inv_chroma[64];
	uint8_t quality;

	/* Previous frame DC luma grid (1 byte per 16x16 MCU) for motion detection */
	uint8_t prev_dc[60 * 34]; /* up to 960x544 */
	int have_prev;
};

struct jpeg_frame_info {
	size_t jpeg_len;	/* Total JFIF JPEG length (SOI..EOI) */
	size_t scan_off;	/* Offset of entropy-coded scan data (for RFC 2435) */
	size_t scan_len;	/* Length of scan data before trailing EOI (0xFFD9) */
	uint32_t mean_y;	/* Frame average Y luma (0..255) for AE */
	uint32_t motion_pct;	/* Changed 16x16 blocks percentage (0..100) */
};

void jpeg_enc_init(struct jpeg_enc_ctx *ctx, uint8_t quality);
void jpeg_enc_set_quality(struct jpeg_enc_ctx *ctx, uint8_t quality);

/*
 * Encode a UYVY422 frame (w x h, multiples of 16) into a baseline 4:2:0 JFIF JPEG.
 * Returns 0 on success, -1 if output buffer is too small.
 */
int jpeg_enc_uyvy(struct jpeg_enc_ctx *ctx, const uint8_t *uyvy,
		  uint32_t w, uint32_t h, int bw_mode,
		  uint8_t *out, size_t out_cap,
		  struct jpeg_frame_info *info);

#endif /* CAMD_JPEG_ENC_H */
