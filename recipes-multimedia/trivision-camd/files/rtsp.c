/* SPDX-License-Identifier: GPL-2.0-only */
#include "rtsp.h"

static const uint8_t zz_order[64] = {
	 0,  1,  8, 16,  9,  2,  3, 10,
	17, 24, 32, 25, 18, 11,  4,  5,
	12, 19, 26, 33, 40, 48, 41, 34,
	27, 20, 13,  6,  7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36,
	29, 22, 15, 23, 30, 37, 44, 51,
	58, 59, 52, 45, 38, 31, 39, 46,
	53, 60, 61, 54, 47, 55, 62, 63,
};

static int set_nonblock(int fd)
{
	int fl = sys_fcntl(fd, F_GETFL, 0);
	if (fl >= 0)
		sys_fcntl(fd, F_SETFL, fl | O_NONBLOCK);
	return 0;
}

static int send_all_nb(int fd, const void *buf, size_t len)
{
	const uint8_t *p = (const uint8_t *)buf;
	size_t sent = 0;
	int spins = 0;

	while (sent < len) {
		ssize_t n = sys_sendto(fd, p + sent, len - sent, MSG_NOSIGNAL, NULL, 0);
		if (n > 0) {
			sent += (size_t)n;
			spins = 0;
		} else if (n == -EAGAIN) {
			struct pollfd pfd = { fd, POLLOUT, 0 };
			if (++spins > 5 || sys_poll(&pfd, 1, 20) <= 0)
				return -1;
		} else {
			return -1;
		}
	}
	return 0;
}

static int rtsp_send_rtp(struct rtsp_client *c, struct rtsp_track *tr,
			 uint8_t pt, int marker, uint32_t ts,
			 const uint8_t *hdr, size_t hdr_len,
			 const uint8_t *pay, size_t pay_len)
{
	uint8_t pkt[1500];
	size_t off = 0;
	uint16_t rtp_len = (uint16_t)(12 + hdr_len + pay_len);

	if ((size_t)(4 + rtp_len) > sizeof(pkt))
		return -1;

	if (tr->is_tcp) {
		pkt[off++] = '$';
		pkt[off++] = tr->rtp_ch;
		pkt[off++] = (uint8_t)(rtp_len >> 8);
		pkt[off++] = (uint8_t)(rtp_len & 0xff);
	}

	/* 12-byte RTP header */
	pkt[off++] = 0x80;
	pkt[off++] = (uint8_t)((marker ? 0x80 : 0x00) | (pt & 0x7f));
	pkt[off++] = (uint8_t)(tr->seq >> 8);
	pkt[off++] = (uint8_t)(tr->seq & 0xff);
	tr->seq++;
	pkt[off++] = (uint8_t)(ts >> 24);
	pkt[off++] = (uint8_t)(ts >> 16);
	pkt[off++] = (uint8_t)(ts >> 8);
	pkt[off++] = (uint8_t)(ts & 0xff);
	pkt[off++] = (uint8_t)(tr->ssrc >> 24);
	pkt[off++] = (uint8_t)(tr->ssrc >> 16);
	pkt[off++] = (uint8_t)(tr->ssrc >> 8);
	pkt[off++] = (uint8_t)(tr->ssrc & 0xff);

	if (hdr_len) {
		mem_copy(pkt + off, hdr, hdr_len);
		off += hdr_len;
	}
	if (pay_len) {
		mem_copy(pkt + off, pay, pay_len);
		off += pay_len;
	}

	if (tr->is_tcp) {
		return send_all_nb(c->fd, pkt, off);
	} else if (tr->udp_fd >= 0) {
		ssize_t n = sys_sendto(tr->udp_fd, pkt, off, MSG_NOSIGNAL,
				       (const struct sockaddr *)&tr->peer_rtp,
				       sizeof(tr->peer_rtp));
		return (n < 0) ? -1 : 0;
	}
	return 0;
}

int rtsp_init(struct rtsp_server *srv, struct hw_state *hw, uint16_t port)
{
	struct sockaddr_in sa;
	int fd, one = 1, i;

	mem_zero(srv, sizeof(*srv));
	srv->hw = hw;
	srv->next_session = 10000001;
	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		srv->clients[i].fd = -1;
		srv->clients[i].video.udp_fd = -1;
		srv->clients[i].audio.udp_fd = -1;
	}

	fd = sys_socket(AF_INET, SOCK_STREAM, 0);
	if (fd < 0) return fd;
	sys_setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
	set_nonblock(fd);

	mem_zero(&sa, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_port = htons(port);
	if (sys_bind(fd, (const struct sockaddr *)&sa, sizeof(sa)) < 0 ||
	    sys_listen(fd, 4) < 0) {
		sys_close(fd);
		return -1;
	}
	srv->listen_fd = fd;
	return 0;
}

void rtsp_close_client(struct rtsp_server *srv, int idx)
{
	struct rtsp_client *c = &srv->clients[idx];

	if (c->fd >= 0) { sys_close(c->fd); c->fd = -1; }
	if (c->video.udp_fd >= 0) { sys_close(c->video.udp_fd); c->video.udp_fd = -1; }
	if (c->audio.udp_fd >= 0) { sys_close(c->audio.udp_fd); c->audio.udp_fd = -1; }
	c->playing = 0;
	c->rx_len = 0;
	c->video.active = 0;
	c->audio.active = 0;
}

void rtsp_accept(struct rtsp_server *srv)
{
	struct sockaddr_in peer;
	uint32_t sl = sizeof(peer);
	int fd, i, one = 1, sndbuf = 131072;

	fd = sys_accept(srv->listen_fd, (struct sockaddr *)&peer, &sl);
	if (fd < 0) return;

	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		if (srv->clients[i].fd < 0) {
			struct rtsp_client *c = &srv->clients[i];
			mem_zero(c, sizeof(*c));
			c->fd = fd;
			c->peer = peer;
			c->video.udp_fd = -1;
			c->audio.udp_fd = -1;
			c->video.ssrc = 0x54560001U + (uint32_t)i * 2;
			c->audio.ssrc = 0x54560002U + (uint32_t)i * 2;
			c->session_id = srv->next_session++;
			set_nonblock(fd);
			sys_setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
			sys_setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));
			return;
		}
	}
	sys_close(fd);
}

int rtsp_has_active_clients(const struct rtsp_server *srv)
{
	int i;
	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		if (srv->clients[i].fd >= 0 && srv->clients[i].playing)
			return 1;
	}
	return 0;
}

int rtsp_has_h264_clients(const struct rtsp_server *srv)
{
	int i;
	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		if (srv->clients[i].fd >= 0 && srv->clients[i].playing &&
		    srv->clients[i].use_h264)
			return 1;
	}
	return 0;
}

int rtsp_has_mjpeg_clients(const struct rtsp_server *srv)
{
	int i;
	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		if (srv->clients[i].fd >= 0 && srv->clients[i].playing &&
		    !srv->clients[i].use_h264)
			return 1;
	}
	return 0;
}

static int check_auth(const struct cam_config *cfg, const char *req)
{
	const char *p;
	size_t blen;

	if (!cfg->auth_b64[0])
		return 1;
	p = str_find_ci(req, "Authorization: Basic ");
	if (!p) return 0;
	p += 21;
	blen = str_len(cfg->auth_b64);
	return (str_ncmp(p, cfg->auth_b64, blen) == 0 &&
		(p[blen] == '\r' || p[blen] == '\n' || p[blen] == ' '));
}

static void handle_rtsp_req(struct rtsp_server *srv, int idx, const char *req)
{
	struct rtsp_client *c = &srv->clients[idx];
	struct hw_state *hw = srv->hw;
	char resp[1536], sdp[768];
	struct strbuf sb;
	uint32_t cseq = 1;
	const char *p;
	char method[16], url[160];
	size_t mi = 0, ui = 0;

	/* Parse "METHOD URL RTSP/1.0" */
	p = req;
	while (*p && *p != ' ' && mi + 1 < sizeof(method)) method[mi++] = *p++;
	method[mi] = 0;
	while (*p == ' ') p++;
	while (*p && *p != ' ' && *p != '\r' && ui + 1 < sizeof(url)) url[ui++] = *p++;
	url[ui] = 0;

	if ((p = str_find_ci(req, "CSeq:")) != NULL)
		cseq = str_to_u32(p + 5);

	sb_init(&sb, resp, sizeof(resp));

	if (str_cmp(method, "OPTIONS") == 0) {
		sb_puts(&sb, "RTSP/1.0 200 OK\r\nCSeq: ");
		sb_putu(&sb, cseq);
		sb_puts(&sb, "\r\nServer: ");
		sb_puts(&sb, hw->cfg->model);
		sb_puts(&sb, "\r\nPublic: OPTIONS, DESCRIBE, SETUP, PLAY, TEARDOWN, GET_PARAMETER\r\n\r\n");
		send_all_nb(c->fd, sb.buf, sb.len);
		return;
	}

	if (!check_auth(hw->cfg, req)) {
		sb_puts(&sb, "RTSP/1.0 401 Unauthorized\r\nCSeq: ");
		sb_putu(&sb, cseq);
		sb_puts(&sb, "\r\nWWW-Authenticate: Basic realm=\"");
		sb_puts(&sb, hw->cfg->model);
		sb_puts(&sb, "\"\r\n\r\n");
		send_all_nb(c->fd, sb.buf, sb.len);
		return;
	}

	if (str_cmp(method, "DESCRIBE") == 0) {
		struct strbuf s;
		struct sockaddr_in local;
		uint32_t ll = sizeof(local);
		uint32_t ip_be = hw->ip_be;

		if (sys_getsockname(c->fd, (struct sockaddr *)&local, &ll) == 0 && local.sin_addr.s_addr)
			ip_be = local.sin_addr.s_addr;

		c->use_h264 = (hw->h264_fd >= 0 && str_find_ci(url, "mjpeg") == NULL) ? 1 : 0;

		sb_init(&s, sdp, sizeof(sdp));
		sb_puts(&s, "v=0\r\no=- 1 1 IN IP4 ");
		sb_putip(&s, ip_be);
		sb_puts(&s, "\r\ns=RTSP Session\r\nc=IN IP4 ");
		sb_putip(&s, ip_be);
		sb_puts(&s, "\r\nt=0 0\r\na=range:npt=now-\r\na=control:*\r\n");
		if (c->use_h264) {
			sb_puts(&s, "m=video 0 RTP/AVP 97\r\n");
			sb_puts(&s, "a=rtpmap:97 H264/90000\r\n");
			sb_puts(&s, "a=framesize:97 ");
			sb_putu(&s, hw->cfg->width); sb_putc(&s, '-'); sb_putu(&s, hw->cfg->height);
			sb_puts(&s, "\r\na=fmtp:97 profile-level-id=42C01E;packetization-mode=1;"
				    "sprop-parameter-sets=Z0LAHtoDAN5A,aM48gA==\r\n");
			sb_puts(&s, "a=control:trackID=0\r\n");
		} else {
			sb_puts(&s, "m=video 0 RTP/AVP 26\r\n");
			sb_puts(&s, "a=rtpmap:26 JPEG/90000\r\n");
			sb_puts(&s, "a=framesize:26 ");
			sb_putu(&s, hw->cfg->width); sb_putc(&s, '-'); sb_putu(&s, hw->cfg->height);
			sb_puts(&s, "\r\na=control:trackID=0\r\n");
		}
		if (hw->alsa_fd >= 0) {
			sb_puts(&s, "m=audio 0 RTP/AVP 0\r\n");
			sb_puts(&s, "a=rtpmap:0 PCMU/8000/1\r\n");
			sb_puts(&s, "a=control:trackID=1\r\n");
		}

		sb_puts(&sb, "RTSP/1.0 200 OK\r\nCSeq: ");
		sb_putu(&sb, cseq);
		sb_puts(&sb, "\r\nServer: ");
		sb_puts(&sb, hw->cfg->model);
		sb_puts(&sb, "\r\nContent-Base: ");
		sb_puts(&sb, url);
		if (ui && url[ui - 1] != '/') sb_putc(&sb, '/');
		sb_puts(&sb, "\r\nContent-Type: application/sdp\r\nContent-Length: ");
		sb_putu(&sb, (uint32_t)s.len);
		sb_puts(&sb, "\r\n\r\n");
		sb_puts(&sb, s.buf);
		send_all_nb(c->fd, sb.buf, sb.len);
		return;
	}

	if (str_cmp(method, "SETUP") == 0) {
		int is_audio = (str_find(url, "trackID=1") != NULL);
		struct rtsp_track *tr = is_audio ? &c->audio : &c->video;
		const char *tp = str_find_ci(req, "Transport:");

		tr->active = 1;
		tr->seq = 1;
		if (tp && str_find_ci(tp, "TCP") != NULL) {
			const char *ic = str_find_ci(tp, "interleaved=");
			uint32_t ch0 = ic ? str_to_u32(ic + 12) : (is_audio ? 2U : 0U);
			tr->is_tcp = 1;
			tr->rtp_ch = (uint8_t)ch0;

			sb_puts(&sb, "RTSP/1.0 200 OK\r\nCSeq: ");
			sb_putu(&sb, cseq);
			sb_puts(&sb, "\r\nTransport: RTP/AVP/TCP;unicast;interleaved=");
			sb_putu(&sb, ch0); sb_putc(&sb, '-'); sb_putu(&sb, ch0 + 1);
			sb_puts(&sb, "\r\nSession: ");
			sb_putu(&sb, c->session_id);
			sb_puts(&sb, "\r\n\r\n");
		} else {
			const char *cp = tp ? str_find_ci(tp, "client_port=") : NULL;
			uint32_t p0 = cp ? str_to_u32(cp + 12) : 50000;
			uint16_t srv_port = (uint16_t)(54000 + idx * 4 + (is_audio ? 2 : 0));
			struct sockaddr_in lsa;

			tr->is_tcp = 0;
			tr->peer_rtp = c->peer;
			tr->peer_rtp.sin_port = htons((uint16_t)p0);
			if (tr->udp_fd < 0) {
				tr->udp_fd = sys_socket(AF_INET, SOCK_DGRAM, 0);
				if (tr->udp_fd >= 0) {
					set_nonblock(tr->udp_fd);
					mem_zero(&lsa, sizeof(lsa));
					lsa.sin_family = AF_INET;
					lsa.sin_port = htons(srv_port);
					sys_bind(tr->udp_fd, (const struct sockaddr *)&lsa, sizeof(lsa));
				}
			}

			sb_puts(&sb, "RTSP/1.0 200 OK\r\nCSeq: ");
			sb_putu(&sb, cseq);
			sb_puts(&sb, "\r\nTransport: RTP/AVP;unicast;client_port=");
			sb_putu(&sb, p0); sb_putc(&sb, '-'); sb_putu(&sb, p0 + 1);
			sb_puts(&sb, ";server_port=");
			sb_putu(&sb, srv_port); sb_putc(&sb, '-'); sb_putu(&sb, srv_port + 1);
			sb_puts(&sb, "\r\nSession: ");
			sb_putu(&sb, c->session_id);
			sb_puts(&sb, "\r\n\r\n");
		}
		send_all_nb(c->fd, sb.buf, sb.len);
		return;
	}

	if (str_cmp(method, "PLAY") == 0) {
		c->playing = 1;
		if (c->use_h264)
			hw_h264_force_keyframe(hw);
		sb_puts(&sb, "RTSP/1.0 200 OK\r\nCSeq: ");
		sb_putu(&sb, cseq);
		sb_puts(&sb, "\r\nSession: ");
		sb_putu(&sb, c->session_id);
		sb_puts(&sb, "\r\nRange: npt=0.000-\r\n\r\n");
		send_all_nb(c->fd, sb.buf, sb.len);
		return;
	}

	if (str_cmp(method, "TEARDOWN") == 0) {
		sb_puts(&sb, "RTSP/1.0 200 OK\r\nCSeq: ");
		sb_putu(&sb, cseq);
		sb_puts(&sb, "\r\nSession: ");
		sb_putu(&sb, c->session_id);
		sb_puts(&sb, "\r\n\r\n");
		send_all_nb(c->fd, sb.buf, sb.len);
		rtsp_close_client(srv, idx);
		return;
	}

	/* GET_PARAMETER / keepalive */
	sb_puts(&sb, "RTSP/1.0 200 OK\r\nCSeq: ");
	sb_putu(&sb, cseq);
	sb_puts(&sb, "\r\nSession: ");
	sb_putu(&sb, c->session_id);
	sb_puts(&sb, "\r\n\r\n");
	send_all_nb(c->fd, sb.buf, sb.len);
}

void rtsp_handle_client(struct rtsp_server *srv, int idx)
{
	struct rtsp_client *c = &srv->clients[idx];
	ssize_t n;

	if (c->rx_len >= sizeof(c->rx) - 1)
		c->rx_len = 0;

	n = sys_read(c->fd, c->rx + c->rx_len, sizeof(c->rx) - 1 - c->rx_len);
	if (n <= 0) {
		if (n == -EAGAIN) return;
		rtsp_close_client(srv, idx);
		return;
	}
	c->rx_len += (size_t)n;
	c->rx[c->rx_len] = 0;

	/* Discard interleaved RTCP '$' packets and dispatch full RTSP requests */
	while (c->fd >= 0 && c->rx_len > 0) {
		if (c->rx[0] == '$') {
			if (c->rx_len < 4) break;
			size_t plen = ((size_t)(uint8_t)c->rx[2] << 8) | (uint8_t)c->rx[3];
			if (c->rx_len < 4 + plen) break;
			mem_copy(c->rx, c->rx + 4 + plen, c->rx_len - (4 + plen));
			c->rx_len -= (4 + plen);
			c->rx[c->rx_len] = 0;
			continue;
		}
		const char *end = str_find(c->rx, "\r\n\r\n");
		if (!end) break;
		size_t rlen = (size_t)(end - c->rx) + 4;
		char save = c->rx[rlen];
		c->rx[rlen] = 0;
		handle_rtsp_req(srv, idx, c->rx);
		if (c->fd < 0) return;
		c->rx[rlen] = save;
		mem_copy(c->rx, c->rx + rlen, c->rx_len - rlen);
		c->rx_len -= rlen;
		c->rx[c->rx_len] = 0;
	}
}

static void rtsp_send_nalu(struct rtsp_server *srv, const uint8_t *nal,
			   size_t len, uint32_t ts, int is_last_nal)
{
	int i;

	if (len == 0)
		return;

	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		struct rtsp_client *c = &srv->clients[i];

		if (c->fd < 0 || !c->playing || !c->video.active || !c->use_h264)
			continue;

		if (len <= 1380) {
			/* RFC 6184 Single NAL Unit packet */
			if (rtsp_send_rtp(c, &c->video, 97, is_last_nal, ts,
					  NULL, 0, nal, len) < 0)
				rtsp_close_client(srv, i);
		} else {
			/* RFC 6184 FU-A fragmentation */
			uint8_t nal_hdr = nal[0];
			uint8_t fu_ind = (uint8_t)((nal_hdr & 0xe0) | 28);
			uint8_t nal_type = nal_hdr & 0x1f;
			size_t off = 1;

			while (off < len) {
				size_t chunk = (len - off > 1378) ? 1378 : (len - off);
				int start = (off == 1);
				int end = (off + chunk >= len);
				uint8_t fu[2];

				fu[0] = fu_ind;
				fu[1] = (uint8_t)((start ? 0x80 : 0) |
						  (end ? 0x40 : 0) | nal_type);
				if (rtsp_send_rtp(c, &c->video, 97,
						  (end && is_last_nal), ts,
						  fu, 2, nal + off, chunk) < 0) {
					rtsp_close_client(srv, i);
					break;
				}
				off += chunk;
			}
		}
	}
}

void rtsp_push_h264(struct rtsp_server *srv, const uint8_t *annexb,
		    size_t len, uint64_t now_ms)
{
	uint32_t ts = (uint32_t)(now_ms * 90ULL);
	size_t i = 0;

	/* Split Annex-B stream by 0x00000001 / 0x000001 start codes */
	while (i + 3 < len) {
		size_t sc_len = 0, start, end;

		if (annexb[i] == 0 && annexb[i + 1] == 0 && annexb[i + 2] == 1)
			sc_len = 3;
		else if (i + 4 < len && annexb[i] == 0 && annexb[i + 1] == 0 &&
			 annexb[i + 2] == 0 && annexb[i + 3] == 1)
			sc_len = 4;
		if (!sc_len) { i++; continue; }

		start = i + sc_len;
		end = start;
		while (end + 3 < len) {
			if (annexb[end] == 0 && annexb[end + 1] == 0 &&
			    (annexb[end + 2] == 1 ||
			     (annexb[end + 2] == 0 && end + 4 < len && annexb[end + 3] == 1)))
				break;
			end++;
		}
		if (end + 3 >= len)
			end = len;

		rtsp_send_nalu(srv, annexb + start, end - start, ts, (end >= len));
		i = end;
	}
}

void rtsp_push_video(struct rtsp_server *srv, const struct jpeg_enc_ctx *jctx,
		     const uint8_t *scan, size_t scan_len,
		     uint32_t w, uint32_t h, uint64_t now_ms)
{
	uint32_t ts = (uint32_t)(now_ms * 90ULL);
	uint8_t qhdr[132];
	int i;

	/* Prepare RFC 2435 Q-table header (4B + 64B luma + 64B chroma in zigzag order) */
	qhdr[0] = 0; qhdr[1] = 0; qhdr[2] = 0; qhdr[3] = 128;
	for (i = 0; i < 64; i++) {
		qhdr[4 + i] = jctx->q_luma[zz_order[i]];
		qhdr[68 + i] = jctx->q_chroma[zz_order[i]];
	}

	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		struct rtsp_client *c = &srv->clients[i];
		size_t off = 0;

		if (c->fd < 0 || !c->playing || !c->video.active || c->use_h264)
			continue;

		while (off < scan_len) {
			uint8_t jhdr[140];
			size_t hdr_len = 8;
			size_t max_pay = (off == 0) ? 1240 : 1380;
			size_t chunk = (scan_len - off > max_pay) ? max_pay : (scan_len - off);
			int last = (off + chunk >= scan_len);

			jhdr[0] = 0;
			jhdr[1] = (uint8_t)(off >> 16);
			jhdr[2] = (uint8_t)(off >> 8);
			jhdr[3] = (uint8_t)(off & 0xff);
			jhdr[4] = 1;			/* Type 1 = YUV 4:2:0 */
			jhdr[5] = 255;			/* Dynamic Q-table */
			jhdr[6] = (uint8_t)(w >> 3);
			jhdr[7] = (uint8_t)(h >> 3);
			if (off == 0) {
				mem_copy(jhdr + 8, qhdr, 132);
				hdr_len += 132;
			}

			if (rtsp_send_rtp(c, &c->video, 26, last, ts,
					  jhdr, hdr_len, scan + off, chunk) < 0) {
				rtsp_close_client(srv, i);
				break;
			}
			off += chunk;
		}
	}
}

void rtsp_push_audio(struct rtsp_server *srv, const uint8_t pcmu[160])
{
	int i;

	for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
		struct rtsp_client *c = &srv->clients[i];

		if (c->fd < 0 || !c->playing || !c->audio.active)
			continue;
		c->audio.ts += 160;
		if (rtsp_send_rtp(c, &c->audio, 0, 0, c->audio.ts,
				  NULL, 0, pcmu, 160) < 0) {
			rtsp_close_client(srv, i);
		}
	}
}
