/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * HTTP/1.1 camera web UI + /stream.mjpeg + /snapshot.jpg + /form/* CGI API
 * and UDP 33360 NDCP camera discovery responder.
 */
#ifndef CAMD_HTTP_NDCP_H
#define CAMD_HTTP_NDCP_H

#include "hw.h"
#include "jpeg_enc.h"
#include "rec.h"

#define HTTP_MAX_CLIENTS	6

struct http_client {
	int fd;
	int is_mjpeg;		/* 1 = streaming multipart/x-mixed-replace */
	char rx[1024];
	size_t rx_len;
};

struct http_ndcp_server {
	int http_fd;
	int ndcp_fd;
	struct hw_state *hw;
	struct jpeg_enc_ctx *jctx;
	struct avi_rec *rec;
	struct http_client clients[HTTP_MAX_CLIENTS];

	/* Latest encoded JPEG frame shared with /snapshot.jpg & /stream.mjpeg */
	const uint8_t *last_jpg;
	size_t last_jpg_len;
	uint32_t last_mean_y;
	uint32_t last_motion_pct;
};

int http_ndcp_init(struct http_ndcp_server *srv, struct hw_state *hw,
		   struct jpeg_enc_ctx *jctx, struct avi_rec *rec,
		   uint16_t http_port, uint16_t ndcp_port);
void http_accept(struct http_ndcp_server *srv);
void http_handle_client(struct http_ndcp_server *srv, int idx);
void http_close_client(struct http_ndcp_server *srv, int idx);
int http_has_mjpeg_clients(const struct http_ndcp_server *srv);
void http_push_mjpeg(struct http_ndcp_server *srv, const uint8_t *jpg, size_t len);
void ndcp_handle_rx(struct http_ndcp_server *srv);

#endif /* CAMD_HTTP_NDCP_H */
