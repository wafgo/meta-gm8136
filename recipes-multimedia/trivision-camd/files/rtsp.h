/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Minimal RFC 2326 RTSP + RFC 2435 RTP-JPEG + RFC 3551 RTP-PCMU server.
 * Supports both RTP-over-TCP (interleaved '$') and RTP-over-UDP.
 */
#ifndef CAMD_RTSP_H
#define CAMD_RTSP_H

#include "hw.h"
#include "jpeg_enc.h"

#define RTSP_MAX_CLIENTS	4

struct rtsp_track {
	int active;
	int is_tcp;
	uint8_t rtp_ch;		/* TCP interleaved channel */
	int udp_fd;		/* UDP socket if !is_tcp */
	struct sockaddr_in peer_rtp;
	uint16_t seq;
	uint32_t ssrc;
	uint32_t ts;
};

struct rtsp_client {
	int fd;
	struct sockaddr_in peer;
	char rx[2048];
	size_t rx_len;
	int playing;
	int use_h264;		/* 1 = RFC 6184 H.264, 0 = RFC 2435 MJPEG */
	uint32_t session_id;
	struct rtsp_track video;
	struct rtsp_track audio;
};

struct rtsp_server {
	int listen_fd;
	struct hw_state *hw;
	struct rtsp_client clients[RTSP_MAX_CLIENTS];
	uint32_t next_session;
};

int rtsp_init(struct rtsp_server *srv, struct hw_state *hw, uint16_t port);
void rtsp_accept(struct rtsp_server *srv);
void rtsp_handle_client(struct rtsp_server *srv, int idx);
void rtsp_close_client(struct rtsp_server *srv, int idx);
int rtsp_has_active_clients(const struct rtsp_server *srv);
int rtsp_has_h264_clients(const struct rtsp_server *srv);
int rtsp_has_mjpeg_clients(const struct rtsp_server *srv);

/* Push encoded H.264 (RFC 6184), JPEG (RFC 2435), and 20ms PCMU audio (RFC 3551) */
void rtsp_push_h264(struct rtsp_server *srv, const uint8_t *annexb,
		    size_t len, uint64_t now_ms);
void rtsp_push_video(struct rtsp_server *srv, const struct jpeg_enc_ctx *jctx,
		     const uint8_t *scan, size_t scan_len,
		     uint32_t w, uint32_t h, uint64_t now_ms);
void rtsp_push_audio(struct rtsp_server *srv, const uint8_t pcmu[160]);

#endif /* CAMD_RTSP_H */
