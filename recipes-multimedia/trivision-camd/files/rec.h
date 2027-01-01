/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Minimal RIFF AVI recorder (MJPEG video + G.711 u-law PCMU/8000/1 audio)
 * writing clips to /mnt/sd/Recordings/ (never touches user folders).
 */
#ifndef CAMD_REC_H
#define CAMD_REC_H

#include "sys.h"

#define REC_DIR			"/mnt/sd/Recordings"
#define REC_MAX_IDX		2400	/* ~200s of video+audio chunks */
#define REC_MAX_FILES		64

struct avi_idx_entry {
	uint32_t ckid;
	uint32_t flags;
	uint32_t offset;
	uint32_t size;
};

struct avi_rec {
	int fd;
	int active;
	int manual;		/* 1 = started manually via HTTP, 0 = motion */
	uint32_t width;
	uint32_t height;
	uint32_t fps;
	uint64_t start_ms;
	uint64_t stop_at_ms;
	uint32_t vid_frames;
	uint32_t aud_bytes;
	uint32_t movi_size;	/* bytes after 'movi' fourcc */
	uint32_t idx_cnt;
	char cur_name[48];
	struct avi_idx_entry idx[REC_MAX_IDX];
};

void rec_init(struct avi_rec *r);
int rec_start(struct avi_rec *r, uint32_t w, uint32_t h, uint32_t fps,
	      int manual, uint32_t dur_sec, uint64_t now_ms);
void rec_write_video(struct avi_rec *r, const uint8_t *jpg, size_t len);
void rec_write_audio(struct avi_rec *r, const uint8_t *pcmu, size_t len);
void rec_stop(struct avi_rec *r);
void rec_poll(struct avi_rec *r, int motion_trigger, uint32_t w, uint32_t h,
	      uint32_t fps, uint32_t dur_sec, int auto_enable, uint64_t now_ms);

/* Directory listing helper for /mnt/sd/Recordings (*.avi) */
int rec_list_files(char names[][48], int max_files);

#endif /* CAMD_REC_H */
