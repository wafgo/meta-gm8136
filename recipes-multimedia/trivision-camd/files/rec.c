/* SPDX-License-Identifier: GPL-2.0-only */
#include "rec.h"

#define FOURCC(a, b, c, d) \
	((uint32_t)(uint8_t)(a) | ((uint32_t)(uint8_t)(b) << 8) | \
	 ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))

#define AVI_HDR_SIZE	324

static inline void put_le16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
}

static inline void put_le32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void write_avi_header_at_zero(struct avi_rec *r, uint32_t riff_size)
{
	uint8_t h[AVI_HDR_SIZE];
	uint32_t fps = r->fps ? r->fps : 10;
	uint32_t us_per_frame = 1000000U / fps;

	mem_zero(h, sizeof(h));

	/* 0..11: RIFF <riff_size> AVI  */
	put_le32(h + 0, FOURCC('R','I','F','F'));
	put_le32(h + 4, riff_size);
	put_le32(h + 8, FOURCC('A','V','I',' '));

	/* 12..311: LIST <292> hdrl (4 + 64 + 124 + 100 = 292) */
	put_le32(h + 12, FOURCC('L','I','S','T'));
	put_le32(h + 16, 292);
	put_le32(h + 20, FOURCC('h','d','r','l'));

	/* 24..87: avih (64B) */
	put_le32(h + 24, FOURCC('a','v','i','h'));
	put_le32(h + 28, 56);
	put_le32(h + 32, us_per_frame);
	put_le32(h + 36, 512000);
	put_le32(h + 44, 0x10);		/* AVIF_HASINDEX */
	put_le32(h + 48, r->vid_frames);
	put_le32(h + 56, 2);
	put_le32(h + 60, 131072);
	put_le32(h + 64, r->width);
	put_le32(h + 68, r->height);

	/* 88..211: LIST <116> strl video (124B total) */
	put_le32(h + 88, FOURCC('L','I','S','T'));
	put_le32(h + 92, 116);
	put_le32(h + 96, FOURCC('s','t','r','l'));
	put_le32(h + 100, FOURCC('s','t','r','h'));
	put_le32(h + 104, 56);
	put_le32(h + 108, FOURCC('v','i','d','s'));
	put_le32(h + 112, FOURCC('M','J','P','G'));
	put_le32(h + 128, 1);
	put_le32(h + 132, fps);
	put_le32(h + 140, r->vid_frames);
	put_le32(h + 144, 131072);
	put_le16(h + 160, (uint16_t)r->width);
	put_le16(h + 162, (uint16_t)r->height);
	put_le32(h + 164, FOURCC('s','t','r','f'));
	put_le32(h + 168, 40);
	put_le32(h + 172, 40);
	put_le32(h + 176, r->width);
	put_le32(h + 180, r->height);
	put_le16(h + 184, 1);
	put_le16(h + 186, 24);
	put_le32(h + 188, FOURCC('M','J','P','G'));
	put_le32(h + 192, r->width * r->height * 3);

	/* 212..311: LIST <92> strl audio (100B total: 8 + 4 + 64 + 24) */
	put_le32(h + 212, FOURCC('L','I','S','T'));
	put_le32(h + 216, 92);
	put_le32(h + 220, FOURCC('s','t','r','l'));
	put_le32(h + 224, FOURCC('s','t','r','h'));
	put_le32(h + 228, 56);
	put_le32(h + 232, FOURCC('a','u','d','s'));
	put_le32(h + 252, 1);		/* dwScale */
	put_le32(h + 256, 8000);	/* dwRate */
	put_le32(h + 264, r->aud_bytes);/* dwLength */
	put_le32(h + 268, 4096);
	put_le32(h + 276, 1);		/* dwSampleSize */
	put_le32(h + 288, FOURCC('s','t','r','f'));
	put_le32(h + 292, 16);		/* WAVEFORMATEX (16B) */
	put_le16(h + 296, 0x0007);	/* WAVE_FORMAT_MULAW */
	put_le16(h + 298, 1);		/* nChannels */
	put_le32(h + 300, 8000);	/* nSamplesPerSec */
	put_le32(h + 304, 8000);	/* nAvgBytesPerSec */
	put_le16(h + 308, 1);		/* nBlockAlign */
	put_le16(h + 310, 8);		/* wBitsPerSample */

	/* 312..323: LIST <movi_size + 4> movi */
	put_le32(h + 312, FOURCC('L','I','S','T'));
	put_le32(h + 316, r->movi_size + 4);
	put_le32(h + 320, FOURCC('m','o','v','i'));

	sys_lseek(r->fd, 0, 0);
	sys_write(r->fd, h, sizeof(h));
}

void rec_init(struct avi_rec *r)
{
	mem_zero(r, sizeof(*r));
	r->fd = -1;
}

int rec_start(struct avi_rec *r, uint32_t w, uint32_t h, uint32_t fps,
	      int manual, uint32_t dur_sec, uint64_t now_ms)
{
	char path[96];
	struct strbuf sb;
	struct statfs64_arm st;

	if (r->active)
		return 0;

	/* Only record if SD card is actually mounted on /mnt/sd (not tmpfs) */
	if (sys_statfs64("/mnt/sd", &st) != 0 || st.f_blocks == 0 || st.f_type == 0x01021994)
		return -1;

	sys_mkdir(REC_DIR, 0755);

	sb_init(&sb, r->cur_name, sizeof(r->cur_name));
	sb_puts(&sb, "rec_");
	sb_putu(&sb, sys_epoch_sec());
	sb_puts(&sb, ".avi");

	sb_init(&sb, path, sizeof(path));
	sb_puts(&sb, REC_DIR);
	sb_putc(&sb, '/');
	sb_puts(&sb, r->cur_name);

	r->fd = sys_open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (r->fd < 0)
		return -1;

	r->active = 1;
	r->manual = manual;
	r->width = w;
	r->height = h;
	r->fps = fps ? fps : 10;
	r->start_ms = now_ms;
	r->stop_at_ms = now_ms + (uint64_t)(dur_sec ? dur_sec : 15) * 1000ULL;
	r->vid_frames = 0;
	r->aud_bytes = 0;
	r->movi_size = 0;
	r->idx_cnt = 0;

	write_avi_header_at_zero(r, AVI_HDR_SIZE - 8);
	log_str("camd: rec start "); log_str(r->cur_name); log_str("\n");
	return 0;
}

static void rec_write_chunk(struct avi_rec *r, uint32_t ckid,
			    const uint8_t *data, size_t len, int is_key)
{
	uint8_t chdr[8];
	uint8_t pad = 0;

	if (!r->active || r->fd < 0)
		return;
	if (r->idx_cnt >= REC_MAX_IDX) {
		rec_stop(r);
		return;
	}

	r->idx[r->idx_cnt].ckid = ckid;
	r->idx[r->idx_cnt].flags = is_key ? 0x10U : 0U;
	r->idx[r->idx_cnt].offset = 4 + r->movi_size;
	r->idx[r->idx_cnt].size = (uint32_t)len;
	r->idx_cnt++;

	put_le32(chdr + 0, ckid);
	put_le32(chdr + 4, (uint32_t)len);
	if (sys_write(r->fd, chdr, 8) != 8 ||
	    sys_write(r->fd, data, len) != (ssize_t)len) {
		rec_stop(r);
		return;
	}
	r->movi_size += 8 + (uint32_t)len;
	if (len & 1) {
		sys_write(r->fd, &pad, 1);
		r->movi_size += 1;
	}
}

void rec_write_video(struct avi_rec *r, const uint8_t *jpg, size_t len)
{
	if (!r->active) return;
	rec_write_chunk(r, FOURCC('0','0','d','c'), jpg, len, 1);
	r->vid_frames++;
}

void rec_write_audio(struct avi_rec *r, const uint8_t *pcmu, size_t len)
{
	if (!r->active) return;
	rec_write_chunk(r, FOURCC('0','1','w','b'), pcmu, len, 0);
	r->aud_bytes += (uint32_t)len;
}

void rec_stop(struct avi_rec *r)
{
	uint8_t ihdr[8];
	uint32_t idx_bytes, riff_size;

	if (!r->active || r->fd < 0)
		return;

	idx_bytes = r->idx_cnt * sizeof(struct avi_idx_entry);
	put_le32(ihdr + 0, FOURCC('i','d','x','1'));
	put_le32(ihdr + 4, idx_bytes);
	sys_write(r->fd, ihdr, 8);
	if (idx_bytes)
		sys_write(r->fd, r->idx, idx_bytes);

	/* Compute actual measured FPS for smooth playback */
	{
		uint32_t elapsed_ms = (uint32_t)(sys_now_ms() - r->start_ms);
		if (elapsed_ms >= 500 && r->vid_frames >= 2) {
			uint32_t efps = (r->vid_frames * 1000U + elapsed_ms / 2) / elapsed_ms;
			if (efps >= 1 && efps <= 30)
				r->fps = efps;
		}
	}

	riff_size = (AVI_HDR_SIZE - 8) + r->movi_size + 8 + idx_bytes;
	write_avi_header_at_zero(r, riff_size);
	sys_fsync(r->fd);
	sys_close(r->fd);
	r->fd = -1;
	r->active = 0;
	r->manual = 0;

	log_str("camd: rec stop "); log_str(r->cur_name);
	log_str(" frames="); log_u32(r->vid_frames);
	log_str(" fps="); log_u32(r->fps); log_str("\n");
}

void rec_poll(struct avi_rec *r, int motion_trigger, uint32_t w, uint32_t h,
	      uint32_t fps, uint32_t dur_sec, int auto_enable, uint64_t now_ms)
{
	if (!r->active) {
		if (auto_enable && motion_trigger)
			rec_start(r, w, h, fps, 0, dur_sec, now_ms);
		return;
	}

	/* Cap any clip at 120 seconds so files stay manageable */
	if (now_ms - r->start_ms >= 120000ULL) {
		rec_stop(r);
		return;
	}

	if (!r->manual) {
		if (motion_trigger)
			r->stop_at_ms = now_ms + (uint64_t)(dur_sec ? dur_sec : 15) * 1000ULL;
		if (now_ms >= r->stop_at_ms)
			rec_stop(r);
	}
}

int rec_list_files(char names[][48], int max_files)
{
	uint8_t dbuf[1024];
	int fd, cnt = 0;

	fd = sys_open(REC_DIR, O_RDONLY | O_DIRECTORY, 0);
	if (fd < 0)
		return 0;

	for (;;) {
		int n = sys_getdents64(fd, dbuf, sizeof(dbuf));
		int pos = 0;
		if (n <= 0) break;
		while (pos < n && cnt < max_files) {
			struct linux_dirent64 *de = (struct linux_dirent64 *)(dbuf + pos);
			size_t nl = str_len(de->d_name);
			if (nl > 4 && nl < 48 &&
			    str_cmp(de->d_name + nl - 4, ".avi") == 0) {
				mem_copy(names[cnt], de->d_name, nl + 1);
				cnt++;
			}
			pos += de->d_reclen;
		}
	}
	sys_close(fd);
	return cnt;
}
