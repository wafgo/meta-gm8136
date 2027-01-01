/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * trivision-camd — Lightweight all-in-one IP camera daemon for GM8136S mainline:
 *   - V4L2 ISP328 + VCAP300 capture + Auto-Exposure + Night-Vision
 *   - ALSA audio capture (G.711 u-law PCMU/8000/1)
 *   - Fast integer Baseline JPEG encoder + Motion detection
 *   - HTTP/1.1 Web UI + /stream.mjpeg + /snapshot.jpg + /form/* CGI API (port 80)
 *   - RTSP/RTP server (port 554: RFC 2435 JPEG + RFC 3551 PCMU)
 *   - UDP NDCP camera discovery (port 33360)
 */
#include "sys.h"
#include "jpeg_enc.h"
#include "hw.h"
#include "rec.h"
#include "rtsp.h"
#include "http_ndcp.h"

static struct cam_config g_cfg;
static struct hw_state g_hw;
static struct jpeg_enc_ctx g_jctx;
static struct avi_rec g_rec;
static struct rtsp_server g_rtsp;
static struct http_ndcp_server g_http;
static uint8_t g_jpg_buf[192 * 1024];

/* Pure soft-float ARM EABI 32-bit division helpers (avoids hard-float libgcc) */
unsigned int __aeabi_uidiv(unsigned int n, unsigned int d)
{
	unsigned int q = 0, r = 0;
	int i;
	if (!d) return 0;
	for (i = 31; i >= 0; i--) {
		r = (r << 1) | ((n >> i) & 1U);
		if (r >= d) { r -= d; q |= (1U << i); }
	}
	return q;
}

int __aeabi_idiv(int n, int d)
{
	int neg = (n < 0) ^ (d < 0);
	unsigned int un = (n < 0) ? (unsigned int)(-n) : (unsigned int)n;
	unsigned int ud = (d < 0) ? (unsigned int)(-d) : (unsigned int)d;
	unsigned int q = __aeabi_uidiv(un, ud);
	return neg ? -(int)q : (int)q;
}

unsigned long long __aeabi_uidivmod(unsigned int n, unsigned int d)
{
	unsigned int q = __aeabi_uidiv(n, d);
	unsigned int r = n - q * d;
	return ((unsigned long long)r << 32) | q;
}

long long __aeabi_idivmod(int n, int d)
{
	int q = __aeabi_idiv(n, d);
	int r = n - q * d;
	return ((long long)(unsigned int)r << 32) | (unsigned int)q;
}

int raise(int sig) { (void)sig; return 0; }

static void b64_encode(const char *in, char *out, size_t cap)
{
	static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	size_t i = 0, o = 0, len = str_len(in);

	while (i < len && o + 4 < cap) {
		uint32_t a = (uint8_t)in[i++];
		uint32_t b = (i < len) ? (uint8_t)in[i++] : 0;
		uint32_t c = (i < len) ? (uint8_t)in[i++] : 0;
		uint32_t v = (a << 16) | (b << 8) | c;
		int pad = (int)(i - len);
		out[o++] = t[(v >> 18) & 63];
		out[o++] = t[(v >> 12) & 63];
		out[o++] = (pad >= 2) ? '=' : t[(v >> 6) & 63];
		out[o++] = (pad >= 1) ? '=' : t[v & 63];
	}
	/* Fix exact padding when len % 3 != 0 */
	if (len % 3 == 1 && o >= 2) { out[o - 2] = '='; out[o - 1] = '='; }
	else if (len % 3 == 2 && o >= 1) { out[o - 1] = '='; }
	out[o] = 0;
}

static void copy_str(char *dst, const char *src, size_t cap)
{
	size_t i = 0;
	while (src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
	dst[i] = 0;
}

__attribute__((used)) int main_c(int argc, char **argv)
{
	int i;
	uint64_t last_frame_ms = 0, last_nv_ms = 0, last_stat_ms = 0;
	uint32_t enc_frames = 0, total_enc_ms = 0;

	mem_zero(&g_cfg, sizeof(g_cfg));
	copy_str(g_cfg.model, "TriVision-Cam", sizeof(g_cfg.model));
	copy_str(g_cfg.name, "TriVision", sizeof(g_cfg.name));
	copy_str(g_cfg.location, "Default Location", sizeof(g_cfg.location));
	g_cfg.width = 768;
	g_cfg.height = 432;
	g_cfg.fps = 15;
	g_cfg.quality = 60;
	g_cfg.led_enable = 1;
	g_cfg.irled_mode = 2;
	g_cfg.bw_mode = 2;
	g_cfg.ircut_mode = 2;
	g_cfg.mic_enable = 1;
	g_cfg.mic_volume = 60;
	g_cfg.motion_enable = 1;
	g_cfg.motion_thresh = 60;
	g_cfg.motion_sens = 70;
	g_cfg.rec_alarm_enable = 1;
	g_cfg.rec_duration = 15;

	for (i = 1; i + 1 < argc; i += 2) {
		if (str_cmp(argv[i], "-m") == 0)
			copy_str(g_cfg.model, argv[i + 1], sizeof(g_cfg.model));
		else if (str_cmp(argv[i], "-n") == 0)
			copy_str(g_cfg.name, argv[i + 1], sizeof(g_cfg.name));
		else if (str_cmp(argv[i], "-a") == 0)
			b64_encode(argv[i + 1], g_cfg.auth_b64, sizeof(g_cfg.auth_b64));
		else if (str_cmp(argv[i], "-w") == 0)
			g_cfg.width = str_to_u32(argv[i + 1]);
		else if (str_cmp(argv[i], "-h") == 0)
			g_cfg.height = str_to_u32(argv[i + 1]);
		else if (str_cmp(argv[i], "-q") == 0)
			g_cfg.quality = (uint8_t)str_to_u32(argv[i + 1]);
		else if (str_cmp(argv[i], "-f") == 0)
			g_cfg.fps = str_to_u32(argv[i + 1]);
		else if (str_cmp(argv[i], "-r") == 0)
			g_cfg.rec_alarm_enable = (int)str_to_i32(argv[i + 1]);
	}

	jpeg_enc_init(&g_jctx, g_cfg.quality);
	rec_init(&g_rec);

	if (hw_init(&g_hw, &g_cfg) < 0) {
		log_str("camd: hw_init failed\n");
		return 1;
	}
	if (rtsp_init(&g_rtsp, &g_hw, 554) < 0) {
		log_str("camd: rtsp_init(554) failed\n");
		return 2;
	}
	if (http_ndcp_init(&g_http, &g_hw, &g_jctx, &g_rec, 80, 33360) < 0) {
		log_str("camd: http_ndcp_init(80/33360) failed\n");
		return 3;
	}

	log_str("camd: up model="); log_str(g_cfg.model);
	log_str(" ip="); log_str(g_hw.ip_str);
	log_str(" res="); log_u32(g_cfg.width); log_str("x"); log_u32(g_cfg.height);
	log_str(" fps="); log_u32(g_cfg.fps);
	log_str(" h264="); log_str(g_hw.h264_fd >= 0 ? "hw" : "none");
	log_str(" audio="); log_str(g_hw.alsa_fd >= 0 ? "ok" : "none");
	log_str("\n");

	for (;;) {
		struct pollfd pfds[20];
		int nfds = 0;
		int idx_v4l2 = -1, idx_alsa = -1, idx_http = -1, idx_ndcp = -1, idx_rtsp = -1;
		int idx_hc[HTTP_MAX_CLIENTS], idx_rc[RTSP_MAX_CLIENTS];

		if (g_hw.v4l2_fd >= 0) {
			idx_v4l2 = nfds;
			pfds[nfds++] = (struct pollfd){ g_hw.v4l2_fd, POLLIN, 0 };
		}
		if (g_hw.alsa_fd >= 0) {
			idx_alsa = nfds;
			pfds[nfds++] = (struct pollfd){ g_hw.alsa_fd, POLLIN, 0 };
		}
		if (g_http.http_fd >= 0) {
			idx_http = nfds;
			pfds[nfds++] = (struct pollfd){ g_http.http_fd, POLLIN, 0 };
		}
		if (g_http.ndcp_fd >= 0) {
			idx_ndcp = nfds;
			pfds[nfds++] = (struct pollfd){ g_http.ndcp_fd, POLLIN, 0 };
		}
		if (g_rtsp.listen_fd >= 0) {
			idx_rtsp = nfds;
			pfds[nfds++] = (struct pollfd){ g_rtsp.listen_fd, POLLIN, 0 };
		}
		for (i = 0; i < HTTP_MAX_CLIENTS; i++) {
			idx_hc[i] = -1;
			if (g_http.clients[i].fd >= 0) {
				idx_hc[i] = nfds;
				pfds[nfds++] = (struct pollfd){ g_http.clients[i].fd, POLLIN, 0 };
			}
		}
		for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
			idx_rc[i] = -1;
			if (g_rtsp.clients[i].fd >= 0) {
				idx_rc[i] = nfds;
				pfds[nfds++] = (struct pollfd){ g_rtsp.clients[i].fd, POLLIN, 0 };
			}
		}

		sys_poll(pfds, (uint32_t)nfds, 100);

		/* Accept & service control sockets first */
		if (idx_http >= 0 && (pfds[idx_http].revents & POLLIN))
			http_accept(&g_http);
		if (idx_ndcp >= 0 && (pfds[idx_ndcp].revents & POLLIN))
			ndcp_handle_rx(&g_http);
		if (idx_rtsp >= 0 && (pfds[idx_rtsp].revents & POLLIN))
			rtsp_accept(&g_rtsp);

		for (i = 0; i < HTTP_MAX_CLIENTS; i++) {
			if (idx_hc[i] >= 0 && (pfds[idx_hc[i]].revents & (POLLIN | POLLERR | POLLHUP)))
				http_handle_client(&g_http, i);
		}
		for (i = 0; i < RTSP_MAX_CLIENTS; i++) {
			if (idx_rc[i] >= 0 && (pfds[idx_rc[i]].revents & (POLLIN | POLLERR | POLLHUP)))
				rtsp_handle_client(&g_rtsp, i);
		}

		/* Audio capture -> RTP PCMU + AVI recorder (drain all ready 20ms periods) */
		if (idx_alsa >= 0 && (pfds[idx_alsa].revents & POLLIN)) {
			uint8_t ulaw[160];
			int k;
			for (k = 0; k < 8 && hw_audio_read_pcmu(&g_hw, ulaw) == 160; k++) {
				if (rtsp_has_active_clients(&g_rtsp))
					rtsp_push_audio(&g_rtsp, ulaw);
				if (g_rec.active)
					rec_write_audio(&g_rec, ulaw, 160);
			}
		}

		/* Video capture -> HW H.264 (3ms zero-copy!) + optional JPEG for HTTP/AVI/AE */
		if (idx_v4l2 >= 0 && (pfds[idx_v4l2].revents & POLLIN)) {
			const uint8_t *uyvy;
			uint32_t ulen;
			int bidx = hw_video_dqbuf(&g_hw, &uyvy, &ulen);
			if (bidx >= 0) {
				uint64_t now = sys_now_ms();
				uint64_t min_dt = g_cfg.fps ? (1000U / g_cfg.fps) : 66U;
				int need_h264 = (g_hw.h264_fd >= 0) && rtsp_has_h264_clients(&g_rtsp);
				int need_jpeg = rtsp_has_mjpeg_clients(&g_rtsp) ||
						http_has_mjpeg_clients(&g_http) ||
						g_rec.active;
				uint64_t jpeg_interval = need_jpeg ? min_dt : 1000ULL;

				/* Fast 3ms zero-copy hardware H.264 path (full camera FPS!) */
				if (need_h264) {
					const uint8_t *h264_data;
					uint32_t h264_len;
					int is_key = 0;
					if (hw_h264_encode(&g_hw, bidx, &h264_data, &h264_len, &is_key) == 0) {
						rtsp_push_h264(&g_rtsp, h264_data, h264_len, now);
						hw_h264_release(&g_hw);
					}
				}

				/* JPEG path (for HTTP /stream.mjpeg, /snapshot.jpg, AVI recorder, AE & motion) */
				if (!last_frame_ms || (now - last_frame_ms) >= jpeg_interval) {
					struct jpeg_frame_info finfo;
					uint64_t t0 = sys_now_ms();
					if (jpeg_enc_uyvy(&g_jctx, uyvy, g_cfg.width, g_cfg.height,
							  g_hw.isp_bw_active,
							  g_jpg_buf, sizeof(g_jpg_buf), &finfo) == 0) {
						uint64_t dt = sys_now_ms() - t0;
						int mot_hit;
						total_enc_ms += (uint32_t)dt;
						enc_frames++;
						g_http.last_jpg = g_jpg_buf;
						g_http.last_jpg_len = finfo.jpeg_len;
						g_http.last_mean_y = finfo.mean_y;
						g_http.last_motion_pct = finfo.motion_pct;

						hw_update_ae(&g_hw, finfo.mean_y);

						{
							uint32_t min_pct = (g_cfg.motion_sens >= 95) ? 2U :
									   (uint32_t)(100 - g_cfg.motion_sens) / 5U;
							if (min_pct < 2U) min_pct = 2U;
							mot_hit = g_cfg.motion_enable && (finfo.motion_pct >= min_pct);
						}
						rec_poll(&g_rec, mot_hit, g_cfg.width, g_cfg.height,
							 g_cfg.fps, g_cfg.rec_duration,
							 g_cfg.rec_alarm_enable, now);
						if (g_rec.active)
							rec_write_video(&g_rec, g_jpg_buf, finfo.jpeg_len);

						if (http_has_mjpeg_clients(&g_http))
							http_push_mjpeg(&g_http, g_jpg_buf, finfo.jpeg_len);
						if (rtsp_has_mjpeg_clients(&g_rtsp))
							rtsp_push_video(&g_rtsp, &g_jctx,
									g_jpg_buf + finfo.scan_off,
									finfo.scan_len + 2,
									g_cfg.width, g_cfg.height, now);
					}
					last_frame_ms = now;
				}
				hw_video_qbuf(&g_hw, bidx);
			}
		}

		/* De-energize IR-Cut coil after 180ms pulse & periodic Night-Vision update */
		{
			uint64_t now = sys_now_ms();
			hw_poll_ircut(&g_hw, now);
			if (now - last_nv_ms >= 2000ULL) {
				hw_apply_nightvision(&g_hw);
				last_nv_ms = now;
			}
			if (enc_frames >= 10 && (now - last_stat_ms >= 5000ULL)) {
				log_str("camd: enc="); log_u32(enc_frames);
				log_str(" avg_ms="); log_u32(total_enc_ms / enc_frames);
				log_str(" jpg="); log_u32((uint32_t)g_http.last_jpg_len);
				log_str(" Y="); log_u32(g_http.last_mean_y);
				log_str(" exp="); log_u32((uint32_t)g_hw.exposure);
				log_str(" gain="); log_u32((uint32_t)g_hw.gain);
				log_str("\n");
				enc_frames = 0;
				total_enc_ms = 0;
				last_stat_ms = now;
			}
		}
	}
}

__attribute__((naked)) void _start(void)
{
	asm volatile(
		"ldr r0, [sp]\n"
		"add r1, sp, #4\n"
		"bl main_c\n"
		"mov r7, #1\n"
		"swi 0\n"
	);
}
