/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Hardware interface for GM8136 camera daemon:
 * V4L2 video capture, ALSA audio capture (G.711 u-law), AE, LEDs,
 * Night-Vision (IR LED + ISP B/W + SAR-ADC light sensor), network & SD info.
 */
#ifndef CAMD_HW_H
#define CAMD_HW_H

#include "sys.h"

#define HW_V4L2_BUFS	4

struct cam_config {
	char model[32];		/* Default: "TriVision-Cam" (override with -m) */
	char name[32];		/* Default: "TriVision" (override with -n) */
	char location[32];	/* Default: "Default Location" */
	char auth_b64[96];	/* Optional Basic auth base64 ("user:pass"), empty = open */
	uint32_t width;		/* Capture width (default 768) */
	uint32_t height;	/* Capture height (default 432) */
	uint32_t fps;		/* Target streaming FPS (default 15) */
	uint8_t quality;	/* JPEG quality 1..100 (default 65) */

	/* Runtime settings exposed via /form/* */
	int led_enable;		/* 0/1 */
	int irled_mode;		/* 0=off, 1=on, 2=auto */
	int bw_mode;		/* 0=color, 1=bw, 2=auto */
	int ircut_mode;		/* 0=day, 1=night, 2=auto */
	int mic_enable;		/* 0/1 */
	int mic_volume;		/* 0..100 */
	int motion_enable;
	int motion_thresh;
	int motion_sens;
	int rec_alarm_enable;	/* 1 = motion-triggered SD recording enabled */
	uint32_t rec_duration;	/* post-motion clip duration in seconds */
};

struct hw_state {
	struct cam_config *cfg;
	uint64_t boot_ms;

	/* V4L2 camera (/dev/video0) */
	int v4l2_fd;
	uint8_t *v4l2_maps[HW_V4L2_BUFS];
	uint32_t v4l2_lens[HW_V4L2_BUFS];
	int v4l2_dmabufs[HW_V4L2_BUFS];
	uint32_t v4l2_nbufs;
	int32_t exposure;	/* 2..1115 */
	int32_t gain;		/* 0..140 */
	uint64_t ae_last_ms;	/* AE latency cooldown (sensor + VCAP pipeline) */
	int isp_bw_active;
	int irled_active;

	/* V4L2 M2M hardware H.264 encoder (/dev/video1, FTMCP280) */
	int h264_fd;
	uint8_t *h264_maps[2];
	uint32_t h264_lens[2];
	int h264_last_cap_idx;

	/* IR-Cut H-bridge on /dev/gpiochip1 lines 28 (ircut-0) & 29 (ircut-1) */
	int ircut_fd;
	int ircut_state;	/* -1=unknown, 0=day (filter in), 1=night (filter out) */
	uint64_t ircut_off_ms;	/* non-zero: de-energize coil at this timestamp */

	/* ALSA capture */
	int alsa_fd;
	int16_t pcm_buf[320];	/* 20ms @ 16kHz -> 160 samples @ 8kHz */

	/* Cached network identity */
	uint32_t ip_be;
	uint32_t mask_be;
	uint8_t mac[6];
	char mac_str[20];
	char ip_str[20];
	char mask_str[20];
};

int hw_init(struct hw_state *hw, struct cam_config *cfg);
void hw_close(struct hw_state *hw);

/* Video: dequeue one UYVY frame; returns buffer index (>=0) or <0 on EAGAIN/err */
int hw_video_dqbuf(struct hw_state *hw, const uint8_t **data, uint32_t *len);
void hw_video_qbuf(struct hw_state *hw, int idx);

/* Hardware H.264 zero-copy DMABUF encode (FTMCP280) */
int hw_h264_encode(struct hw_state *hw, int cam_idx, const uint8_t **out,
		   uint32_t *out_len, int *is_key);
void hw_h264_release(struct hw_state *hw);
void hw_h264_force_keyframe(struct hw_state *hw);

/* Audio: read 20ms chunk and encode 160 bytes of G.711 u-law (PCMU/8000/1) */
int hw_audio_read_pcmu(struct hw_state *hw, uint8_t out_ulaw[160]);

/* Auto-Exposure & Night-Vision periodic update */
void hw_update_ae(struct hw_state *hw, uint32_t mean_y);
void hw_apply_leds(struct hw_state *hw);
void hw_apply_nightvision(struct hw_state *hw);
void hw_poll_ircut(struct hw_state *hw, uint64_t now_ms);
int hw_read_light_sensor(void);

/* Network & SD helpers */
void hw_refresh_netinfo(struct hw_state *hw);
void hw_get_sd_status(int *ready, uint32_t *total_mb, uint32_t *used_mb,
		      uint32_t *avail_mb, uint32_t *file_cnt);

#endif /* CAMD_HW_H */
