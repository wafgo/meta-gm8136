/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Fast integer AAN 8x8 DCT + Standard Baseline Huffman JPEG encoder
 * directly from UYVY422 to YUV 4:2:0 JFIF (compatible with RFC 2435 Type=1).
 */
#include "jpeg_enc.h"

static const uint8_t zigzag[64] = {
	 0,  1,  8, 16,  9,  2,  3, 10,
	17, 24, 32, 25, 18, 11,  4,  5,
	12, 19, 26, 33, 40, 48, 41, 34,
	27, 20, 13,  6,  7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36,
	29, 22, 15, 23, 30, 37, 44, 51,
	58, 59, 52, 45, 38, 31, 39, 46,
	53, 60, 61, 54, 47, 55, 62, 63,
};

/* Standard Annex K quantization tables (natural order) */
static const uint8_t std_luma_q[64] = {
	16, 11, 10, 16, 24,  40,  51,  61,
	12, 12, 14, 19, 26,  58,  60,  55,
	14, 13, 16, 24, 40,  57,  69,  56,
	14, 17, 22, 29, 51,  87,  80,  62,
	18, 22, 37, 56, 68, 109, 103,  77,
	24, 35, 55, 64, 81, 104, 113,  92,
	49, 64, 78, 87,103, 121, 120, 101,
	72, 92, 95, 98,112, 100, 103,  99,
};

static const uint8_t std_chroma_q[64] = {
	17, 18, 24, 47, 99, 99, 99, 99,
	18, 21, 26, 66, 99, 99, 99, 99,
	24, 26, 56, 99, 99, 99, 99, 99,
	47, 66, 99, 99, 99, 99, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99,
};

/* AAN scale factors * 1024 (row * col, for fast reciprocal quantization) */
static const uint16_t aan_sf[8] = {
	1024, 1420, 1338, 1204, 1024, 805, 554, 283
};

/* Standard Annex K Huffman tables */
static const uint8_t bits_dc_lum[16] = { 0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0 };
static const uint8_t val_dc_lum[12]  = { 0,1,2,3,4,5,6,7,8,9,10,11 };

static const uint8_t bits_dc_chr[16] = { 0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0 };
static const uint8_t val_dc_chr[12]  = { 0,1,2,3,4,5,6,7,8,9,10,11 };

static const uint8_t bits_ac_lum[16] = { 0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,125 };
static const uint8_t val_ac_lum[162] = {
	0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,
	0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,
	0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
	0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,
	0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,
	0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
	0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,
	0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,
	0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
	0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
	0xf9,0xfa
};

static const uint8_t bits_ac_chr[16] = { 0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,119 };
static const uint8_t val_ac_chr[162] = {
	0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,
	0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,
	0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
	0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,
	0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,
	0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
	0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,
	0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,
	0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
	0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
	0xf9,0xfa
};

struct huff_lut {
	uint16_t code[256];
	uint8_t size[256];
};

static struct huff_lut lut_dc_lum, lut_dc_chr, lut_ac_lum, lut_ac_chr;
static int huff_inited;

static void build_huff_lut(struct huff_lut *lut, const uint8_t bits[16],
			   const uint8_t *vals)
{
	uint32_t code = 0;
	int idx = 0, len, i;

	mem_zero(lut, sizeof(*lut));
	for (len = 1; len <= 16; len++) {
		for (i = 0; i < bits[len - 1]; i++) {
			uint8_t sym = vals[idx++];
			lut->code[sym] = (uint16_t)code;
			lut->size[sym] = (uint8_t)len;
			code++;
		}
		code <<= 1;
	}
}

void jpeg_enc_set_quality(struct jpeg_enc_ctx *ctx, uint8_t quality)
{
	int scale, i, r, c;

	if (quality < 1) quality = 1;
	if (quality > 100) quality = 100;
	ctx->quality = quality;
	scale = (quality < 50) ? (5000 / quality) : (200 - quality * 2);

	for (i = 0; i < 64; i++) {
		int ql = (std_luma_q[i] * scale + 50) / 100;
		int qc = (std_chroma_q[i] * scale + 50) / 100;
		if (ql < 1) ql = 1;
		if (ql > 255) ql = 255;
		if (qc < 1) qc = 1;
		if (qc > 255) qc = 255;
		ctx->q_luma[i] = (uint8_t)ql;
		ctx->q_chroma[i] = (uint8_t)qc;

		/*
		 * Precompute fixed-point reciprocal for AAN DCT output:
		 * DCT produces 8 * aan_sf[r]/1024 * aan_sf[c]/1024 * real_dct.
		 * Multiply by inv = (1<<23) / (8 * q * aan_sf[r]/1024 * aan_sf[c]/1024)
		 * then shift right by 23.
		 */
		r = i >> 3;
		c = i & 7;
		{
			uint32_t sf = ((uint32_t)aan_sf[r] * (uint32_t)aan_sf[c]) >> 10;
			uint32_t denom_l = (uint32_t)ql * sf;
			uint32_t denom_c = (uint32_t)qc * sf;
			/* 15-bit fixed-point reciprocal: fits in int32_t for pure 32-bit mul! */
			ctx->inv_luma[i] = (int32_t)(((1U << 22) + (denom_l >> 1)) / denom_l);
			ctx->inv_chroma[i] = (int32_t)(((1U << 22) + (denom_c >> 1)) / denom_c);
		}
	}
}

void jpeg_enc_init(struct jpeg_enc_ctx *ctx, uint8_t quality)
{
	mem_zero(ctx, sizeof(*ctx));
	if (!huff_inited) {
		build_huff_lut(&lut_dc_lum, bits_dc_lum, val_dc_lum);
		build_huff_lut(&lut_dc_chr, bits_dc_chr, val_dc_chr);
		build_huff_lut(&lut_ac_lum, bits_ac_lum, val_ac_lum);
		build_huff_lut(&lut_ac_chr, bits_ac_chr, val_ac_chr);
		huff_inited = 1;
	}
	jpeg_enc_set_quality(ctx, quality);
}

/* Fast integer AAN 2D forward DCT (IJG fdctifast, 8-bit fixed-point constants) */
#define FIX_0_382683433  98   /* 0.382683433 * 256 */
#define FIX_0_541196100  139  /* 0.541196100 * 256 */
#define FIX_0_707106781  181  /* 0.707106781 * 256 */
#define FIX_1_306562965  334  /* 1.306562965 * 256 */
#define DESCALE8(x)      ((x) >> 8)

static void fdct_aan(int32_t *d)
{
	int32_t *p = d;
	int i;

	/* Rows */
	for (i = 0; i < 8; i++, p += 8) {
		int32_t t0 = p[0] + p[7], t7 = p[0] - p[7];
		int32_t t1 = p[1] + p[6], t6 = p[1] - p[6];
		int32_t t2 = p[2] + p[5], t5 = p[2] - p[5];
		int32_t t3 = p[3] + p[4], t4 = p[3] - p[4];

		int32_t t10 = t0 + t3, t13 = t0 - t3;
		int32_t t11 = t1 + t2, t12 = t1 - t2;

		p[0] = t10 + t11;
		p[4] = t10 - t11;
		int32_t z1 = DESCALE8((t12 + t13) * FIX_0_707106781);
		p[2] = t13 + z1;
		p[6] = t13 - z1;

		t10 = t4 + t5;
		t11 = t5 + t6;
		t12 = t6 + t7;
		int32_t z5 = DESCALE8((t10 - t12) * FIX_0_382683433);
		int32_t z2 = DESCALE8(t10 * FIX_0_541196100) + z5;
		int32_t z4 = DESCALE8(t12 * FIX_1_306562965) + z5;
		int32_t z3 = DESCALE8(t11 * FIX_0_707106781);
		int32_t z11 = t7 + z3, z13 = t7 - z3;
		p[5] = z13 + z2;
		p[3] = z13 - z2;
		p[1] = z11 + z4;
		p[7] = z11 - z4;
	}

	/* Columns */
	p = d;
	for (i = 0; i < 8; i++, p++) {
		int32_t t0 = p[0]  + p[56], t7 = p[0]  - p[56];
		int32_t t1 = p[8]  + p[48], t6 = p[8]  - p[48];
		int32_t t2 = p[16] + p[40], t5 = p[16] - p[40];
		int32_t t3 = p[24] + p[32], t4 = p[24] - p[32];

		int32_t t10 = t0 + t3, t13 = t0 - t3;
		int32_t t11 = t1 + t2, t12 = t1 - t2;

		p[0]  = t10 + t11;
		p[32] = t10 - t11;
		int32_t z1 = DESCALE8((t12 + t13) * FIX_0_707106781);
		p[16] = t13 + z1;
		p[48] = t13 - z1;

		t10 = t4 + t5;
		t11 = t5 + t6;
		t12 = t6 + t7;
		int32_t z5 = DESCALE8((t10 - t12) * FIX_0_382683433);
		int32_t z2 = DESCALE8(t10 * FIX_0_541196100) + z5;
		int32_t z4 = DESCALE8(t12 * FIX_1_306562965) + z5;
		int32_t z3 = DESCALE8(t11 * FIX_0_707106781);
		int32_t z11 = t7 + z3, z13 = t7 - z3;
		p[40] = z13 + z2;
		p[24] = z13 - z2;
		p[8]  = z11 + z4;
		p[56] = z11 - z4;
	}
}

struct bitwriter {
	uint8_t *out;
	size_t cap;
	size_t pos;
	uint32_t bitbuf;
	int bitcnt;
	int overflow;
};

static inline void bw_put_byte(struct bitwriter *bw, uint8_t b)
{
	if (bw->pos < bw->cap)
		bw->out[bw->pos++] = b;
	else
		bw->overflow = 1;
}

static inline void bw_put_bits(struct bitwriter *bw, uint32_t val, int nbits)
{
	bw->bitbuf = (bw->bitbuf << nbits) | (val & ((1U << nbits) - 1));
	bw->bitcnt += nbits;
	while (bw->bitcnt >= 8) {
		bw->bitcnt -= 8;
		uint8_t b = (uint8_t)(bw->bitbuf >> bw->bitcnt);
		bw_put_byte(bw, b);
		if (b == 0xff)
			bw_put_byte(bw, 0x00);
	}
}

static inline void bw_flush(struct bitwriter *bw)
{
	if (bw->bitcnt > 0)
		bw_put_bits(bw, 0x7f, 8 - bw->bitcnt);
}

static inline int bit_cat(int32_t v)
{
	uint32_t av = (v < 0) ? (uint32_t)(-v) : (uint32_t)v;
	int c = 0;
	while (av) { c++; av >>= 1; }
	return c;
}

static void encode_block(struct bitwriter *bw, int32_t blk[64],
			 const int32_t inv_q[64], int32_t *prev_dc,
			 const struct huff_lut *dc_lut,
			 const struct huff_lut *ac_lut)
{
	int32_t q[64];
	int i, last_nz = 0, run = 0;

	fdct_aan(blk);

	for (i = 0; i < 64; i++) {
		int32_t v = blk[i];
		int32_t s;
		if (v >= 0)
			s = (v * inv_q[i] + (1 << 14)) >> 15;
		else
			s = -(((-v) * inv_q[i] + (1 << 14)) >> 15);
		q[i] = s;
	}

	/* DC */
	{
		int32_t diff = q[0] - *prev_dc;
		int cat = bit_cat(diff);
		*prev_dc = q[0];
		bw_put_bits(bw, dc_lut->code[cat], dc_lut->size[cat]);
		if (cat) {
			uint32_t bits = (diff < 0) ? (uint32_t)(diff + (1 << cat) - 1) : (uint32_t)diff;
			bw_put_bits(bw, bits, cat);
		}
	}

	/* AC in zigzag order */
	for (i = 63; i >= 1; i--) {
		if (q[zigzag[i]]) { last_nz = i; break; }
	}
	for (i = 1; i <= last_nz; i++) {
		int32_t v = q[zigzag[i]];
		if (v == 0) {
			run++;
		} else {
			while (run >= 16) {
				bw_put_bits(bw, ac_lut->code[0xf0], ac_lut->size[0xf0]);
				run -= 16;
			}
			int cat = bit_cat(v);
			uint8_t sym = (uint8_t)((run << 4) | cat);
			uint32_t bits = (v < 0) ? (uint32_t)(v + (1 << cat) - 1) : (uint32_t)v;
			bw_put_bits(bw, ac_lut->code[sym], ac_lut->size[sym]);
			bw_put_bits(bw, bits, cat);
			run = 0;
		}
	}
	if (last_nz < 63)
		bw_put_bits(bw, ac_lut->code[0x00], ac_lut->size[0x00]);
}

static void write_dqt(struct bitwriter *bw, uint8_t id, const uint8_t q[64])
{
	int i;
	bw_put_byte(bw, 0xff); bw_put_byte(bw, 0xdb);
	bw_put_byte(bw, 0x00); bw_put_byte(bw, 67);
	bw_put_byte(bw, id);
	for (i = 0; i < 64; i++)
		bw_put_byte(bw, q[zigzag[i]]);
}

static void write_dht(struct bitwriter *bw, uint8_t info,
		      const uint8_t bits[16], const uint8_t *vals, int nvals)
{
	int i, len = 2 + 1 + 16 + nvals;
	bw_put_byte(bw, 0xff); bw_put_byte(bw, 0xc4);
	bw_put_byte(bw, (uint8_t)(len >> 8));
	bw_put_byte(bw, (uint8_t)(len & 0xff));
	bw_put_byte(bw, info);
	for (i = 0; i < 16; i++) bw_put_byte(bw, bits[i]);
	for (i = 0; i < nvals; i++) bw_put_byte(bw, vals[i]);
}

int jpeg_enc_uyvy(struct jpeg_enc_ctx *ctx, const uint8_t *uyvy,
		  uint32_t w, uint32_t h, int bw_mode,
		  uint8_t *out, size_t out_cap,
		  struct jpeg_frame_info *info)
{
	struct bitwriter bw;
	int32_t dc_y = 0, dc_u = 0, dc_v = 0;
	uint32_t mcu_x, mcu_y, mcu_w = w >> 4, mcu_h = h >> 4;
	uint32_t stride = w * 2;
	uint32_t y_sum = 0, changed = 0, mcu_idx = 0;

	mem_zero(&bw, sizeof(bw));
	bw.out = out;
	bw.cap = out_cap;

	/* SOI */
	bw_put_byte(&bw, 0xff); bw_put_byte(&bw, 0xd8);

	/* APP0 JFIF */
	{
		static const uint8_t jfif[] = {
			0xff, 0xe0, 0x00, 0x10, 'J','F','I','F', 0,
			1, 1, 0, 0, 1, 0, 1, 0, 0
		};
		size_t i;
		for (i = 0; i < sizeof(jfif); i++) bw_put_byte(&bw, jfif[i]);
	}

	/* DQT */
	write_dqt(&bw, 0, ctx->q_luma);
	write_dqt(&bw, 1, ctx->q_chroma);

	/* SOF0 (Baseline DCT, YUV 4:2:0) */
	bw_put_byte(&bw, 0xff); bw_put_byte(&bw, 0xc0);
	bw_put_byte(&bw, 0x00); bw_put_byte(&bw, 17);
	bw_put_byte(&bw, 8);
	bw_put_byte(&bw, (uint8_t)(h >> 8)); bw_put_byte(&bw, (uint8_t)h);
	bw_put_byte(&bw, (uint8_t)(w >> 8)); bw_put_byte(&bw, (uint8_t)w);
	bw_put_byte(&bw, 3);
	bw_put_byte(&bw, 1); bw_put_byte(&bw, 0x22); bw_put_byte(&bw, 0);
	bw_put_byte(&bw, 2); bw_put_byte(&bw, 0x11); bw_put_byte(&bw, 1);
	bw_put_byte(&bw, 3); bw_put_byte(&bw, 0x11); bw_put_byte(&bw, 1);

	/* DHT */
	write_dht(&bw, 0x00, bits_dc_lum, val_dc_lum, 12);
	write_dht(&bw, 0x10, bits_ac_lum, val_ac_lum, 162);
	write_dht(&bw, 0x01, bits_dc_chr, val_dc_chr, 12);
	write_dht(&bw, 0x11, bits_ac_chr, val_ac_chr, 162);

	/* SOS */
	bw_put_byte(&bw, 0xff); bw_put_byte(&bw, 0xda);
	bw_put_byte(&bw, 0x00); bw_put_byte(&bw, 12);
	bw_put_byte(&bw, 3);
	bw_put_byte(&bw, 1); bw_put_byte(&bw, 0x00);
	bw_put_byte(&bw, 2); bw_put_byte(&bw, 0x11);
	bw_put_byte(&bw, 3); bw_put_byte(&bw, 0x11);
	bw_put_byte(&bw, 0); bw_put_byte(&bw, 63); bw_put_byte(&bw, 0);

	info->scan_off = bw.pos;

	/* Encode 16x16 MCUs directly from UYVY422 (U0 Y0 V0 Y1) */
	for (mcu_y = 0; mcu_y < mcu_h; mcu_y++) {
		const uint8_t *row_base = uyvy + (mcu_y * 16) * stride;
		for (mcu_x = 0; mcu_x < mcu_w; mcu_x++) {
			int32_t y0[64], y1[64], y2[64], y3[64], cb[64], cr[64];
			const uint8_t *mb = row_base + mcu_x * 32;
			int r, c;
			uint32_t mb_y_sum = 0;

			for (r = 0; r < 16; r++) {
				const uint8_t *p = mb + r * stride;
				int32_t *yl = (r < 8) ? &y0[r * 8] : &y2[(r - 8) * 8];
				int32_t *yr = (r < 8) ? &y1[r * 8] : &y3[(r - 8) * 8];

				for (c = 0; c < 8; c++) {
					int32_t py0 = p[c * 2 + 1];
					int32_t py1 = p[16 + c * 2 + 1];
					yl[c] = py0 - 128;
					yr[c] = py1 - 128;
					mb_y_sum += (uint32_t)(py0 + py1);
				}

				if (!bw_mode && (r & 1) == 0) {
					const uint8_t *p2 = p + stride;
					int32_t *up = &cb[(r >> 1) * 8];
					int32_t *vp = &cr[(r >> 1) * 8];
					for (c = 0; c < 8; c++) {
						up[c] = ((p[c * 4] + p2[c * 4]) >> 1) - 128;
						vp[c] = ((p[c * 4 + 2] + p2[c * 4 + 2]) >> 1) - 128;
					}
				}
			}

			/* Track mean Y and simple MCU-level motion */
			{
				uint8_t my = (uint8_t)(mb_y_sum >> 8);
				y_sum += my;
				if (mcu_idx < sizeof(ctx->prev_dc)) {
					if (ctx->have_prev) {
						int diff = (int)my - (int)ctx->prev_dc[mcu_idx];
						if (diff < 0) diff = -diff;
						if (diff > 18) changed++;
					}
					ctx->prev_dc[mcu_idx] = my;
				}
				mcu_idx++;
			}

			encode_block(&bw, y0, ctx->inv_luma, &dc_y, &lut_dc_lum, &lut_ac_lum);
			encode_block(&bw, y1, ctx->inv_luma, &dc_y, &lut_dc_lum, &lut_ac_lum);
			encode_block(&bw, y2, ctx->inv_luma, &dc_y, &lut_dc_lum, &lut_ac_lum);
			encode_block(&bw, y3, ctx->inv_luma, &dc_y, &lut_dc_lum, &lut_ac_lum);

			if (bw_mode) {
				/* Zero chroma blocks (U=0, V=0 -> 2 bits each!) */
				bw_put_bits(&bw, lut_dc_chr.code[0], lut_dc_chr.size[0]);
				bw_put_bits(&bw, lut_ac_chr.code[0], lut_ac_chr.size[0]);
				bw_put_bits(&bw, lut_dc_chr.code[0], lut_dc_chr.size[0]);
				bw_put_bits(&bw, lut_ac_chr.code[0], lut_ac_chr.size[0]);
				dc_u = 0; dc_v = 0;
			} else {
				encode_block(&bw, cb, ctx->inv_chroma, &dc_u, &lut_dc_chr, &lut_ac_chr);
				encode_block(&bw, cr, ctx->inv_chroma, &dc_v, &lut_dc_chr, &lut_ac_chr);
			}
		}
	}

	bw_flush(&bw);
	info->scan_len = bw.pos - info->scan_off;

	/* EOI */
	bw_put_byte(&bw, 0xff); bw_put_byte(&bw, 0xd9);

	if (bw.overflow)
		return -1;

	ctx->have_prev = 1;
	info->jpeg_len = bw.pos;
	info->mean_y = mcu_idx ? (y_sum / mcu_idx) : 0;
	info->motion_pct = mcu_idx ? ((changed * 100U) / mcu_idx) : 0;
	return 0;
}
