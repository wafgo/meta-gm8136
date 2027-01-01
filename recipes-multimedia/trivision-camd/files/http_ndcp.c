/* SPDX-License-Identifier: GPL-2.0-only */
#include "http_ndcp.h"

static void set_nb(int fd)
{
	int fl = sys_fcntl(fd, F_GETFL, 0);
	if (fl >= 0) sys_fcntl(fd, F_SETFL, fl | O_NONBLOCK);
}

static int http_send_all(int fd, const void *buf, size_t len)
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

static int http_check_auth(const struct cam_config *cfg, const char *req)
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

/* Extract query parameter value (e.g. "IRLED=" -> int), returns 1 if found */
static int qp_get_int(const char *query, const char *key, int *out)
{
	size_t kl = str_len(key);
	const char *p = query;

	while (p && *p) {
		if (str_ncmp(p, key, kl) == 0 && p[kl] == '=') {
			*out = (int)str_to_i32(p + kl + 1);
			return 1;
		}
		p = str_find(p, "&");
		if (p) p++;
	}
	return 0;
}

static int qp_get_str(const char *query, const char *key, char *out, size_t cap)
{
	size_t kl = str_len(key);
	const char *p = query;

	while (p && *p) {
		if (str_ncmp(p, key, kl) == 0 && p[kl] == '=') {
			size_t i = 0;
			p += kl + 1;
			while (*p && *p != '&' && i + 1 < cap)
				out[i++] = *p++;
			out[i] = 0;
			return 1;
		}
		p = str_find(p, "&");
		if (p) p++;
	}
	return 0;
}

static void send_http_text(int fd, const char *ctype, const char *body, size_t blen)
{
	char hdr[256];
	struct strbuf sb;

	sb_init(&sb, hdr, sizeof(hdr));
	sb_puts(&sb, "HTTP/1.1 200 OK\r\nServer: TriVision-Cam\r\n"
		     "Cache-Control: no-cache\r\nConnection: close\r\nContent-Type: ");
	sb_puts(&sb, ctype);
	sb_puts(&sb, "\r\nContent-Length: ");
	sb_putu(&sb, (uint32_t)blen);
	sb_puts(&sb, "\r\n\r\n");
	http_send_all(fd, sb.buf, sb.len);
	if (blen)
		http_send_all(fd, body, blen);
}

static void send_dashboard(struct http_ndcp_server *srv, int fd)
{
	static const char html_p1[] =
		"<!DOCTYPE html><html><head><meta charset=utf-8>"
		"<title>TriVision Mainline Camera</title>"
		"<style>body{font-family:sans-serif;background:#111;color:#eee;margin:20px}"
		"img{max-width:100%;border:1px solid #444;background:#000}"
		".row{margin:10px 0}.btn{padding:6px 12px;margin:2px;cursor:pointer}"
		"a{color:#9cf}</style>"
		"</head><body><h2>TriVision Camera (GM8136S Mainline Linux)</h2>"
		"<img src='/stream.mjpeg'><div class=row>"
		"<button class=btn onclick=\"f('/form/setNightVision?IRLED=1&BWMODE=1&IRCUT=1')\">Night ON</button>"
		"<button class=btn onclick=\"f('/form/setNightVision?IRLED=0&BWMODE=0&IRCUT=0')\">Day (Color)</button>"
		"<button class=btn onclick=\"f('/form/setNightVision?IRLED=2&BWMODE=2&IRCUT=2')\">Night AUTO</button>"
		"<button class=btn onclick=\"f('/form/setLed?ENABLE=1')\">LED ON</button>"
		"<button class=btn onclick=\"f('/form/setLed?ENABLE=0')\">LED OFF</button>"
		"<button class=btn onclick=\"f('/form/recStart')\">Rec START</button>"
		"<button class=btn onclick=\"f('/form/recStop')\">Rec STOP</button>"
		"<a class=btn href='/snapshot.jpg'>Snapshot</a>"
		"</div><pre id=st>";
	static const char html_p2[] =
		"</pre><div class=row><b>SD Recordings:</b> ";
	static const char html_p3[] =
		"</div><script>function f(u){fetch(u).then(r=>r.text()).then(t=>document.getElementById('st').textContent=t);}</script>"
		"</body></html>";
	char page[4096];
	char files[12][48];
	int nf, i;
	struct strbuf sb;

	hw_refresh_netinfo(srv->hw);
	sb_init(&sb, page, sizeof(page));
	sb_puts(&sb, html_p1);
	sb_puts(&sb, "Model: "); sb_puts(&sb, srv->hw->cfg->model);
	sb_puts(&sb, " | Res: "); sb_putu(&sb, srv->hw->cfg->width);
	sb_putc(&sb, 'x'); sb_putu(&sb, srv->hw->cfg->height);
	sb_puts(&sb, " | Exp: "); sb_puti(&sb, srv->hw->exposure);
	sb_puts(&sb, " | Gain: "); sb_puti(&sb, srv->hw->gain);
	sb_puts(&sb, " | Y: "); sb_putu(&sb, srv->last_mean_y);
	sb_puts(&sb, " | Motion: "); sb_putu(&sb, srv->last_motion_pct);
	sb_puts(&sb, "% | Light: "); sb_puti(&sb, hw_read_light_sensor());
	sb_puts(&sb, " | IR-Cut: ");
	sb_puts(&sb, (srv->hw->ircut_state == 1) ? "night" : "day");
	sb_puts(&sb, " | Rec: ");
	sb_puts(&sb, (srv->rec && srv->rec->active) ? srv->rec->cur_name : "idle");
	sb_puts(&sb, "\nRTSP: rtsp://"); sb_puts(&sb, srv->hw->ip_str);
	sb_puts(&sb, "/live/1/h264.sdp");
	sb_puts(&sb, html_p2);

	nf = rec_list_files(files, 12);
	if (nf == 0) {
		sb_puts(&sb, "(none)");
	} else {
		for (i = 0; i < nf; i++) {
			sb_puts(&sb, "<a href='/recordings/");
			sb_puts(&sb, files[i]);
			sb_puts(&sb, "'>");
			sb_puts(&sb, files[i]);
			sb_puts(&sb, "</a> ");
		}
	}
	sb_puts(&sb, html_p3);

	send_http_text(fd, "text/html", sb.buf, sb.len);
}

static void handle_form_api(struct http_ndcp_server *srv, int fd,
			    const char *cmd, const char *query)
{
	struct hw_state *hw = srv->hw;
	struct cam_config *cfg = hw->cfg;
	char body[1024];
	struct strbuf sb;

	sb_init(&sb, body, sizeof(body));
	sb_puts(&sb, "000 Success\n");

	if (str_cmp(cmd, "getSystemInformation") == 0) {
		uint32_t up_s = (uint32_t)(sys_now_ms() - hw->boot_ms) / 1000U;
		uint32_t days = up_s / 86400U;
		uint32_t hrs = (up_s % 86400U) / 3600U;
		uint32_t mins = (up_s % 3600U) / 60U;
		uint32_t secs = up_s % 60U;
		hw_refresh_netinfo(hw);
		sb_puts(&sb, "VENDOR=\nMODEL="); sb_puts(&sb, cfg->model);
		sb_puts(&sb, "\nHWADDR="); sb_puts(&sb, hw->mac_str);
		sb_puts(&sb, "\nLOADERVERSION=2.1 (build 0002)\nFIRMWAREVERSION=1.4.3\n"
			     "ACTIVEXVERSION=1,2,6,1\nUPTIME=");
		sb_putu(&sb, days); sb_puts(&sb, " Days ");
		sb_putu2(&sb, hrs); sb_putc(&sb, ':');
		sb_putu2(&sb, mins); sb_putc(&sb, ':');
		sb_putu2(&sb, secs); sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "getModel") == 0) {
		sb_puts(&sb, "VENDOR=\nMODEL="); sb_puts(&sb, cfg->model); sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "getFirmwareVersion") == 0) {
		sb_puts(&sb, "MAJOR=1\nMINOR=4.3\nBUILD=20270101\n");
	} else if (str_cmp(cmd, "getIdentity") == 0) {
		sb_puts(&sb, "NAME="); sb_puts(&sb, cfg->name);
		sb_puts(&sb, "\nCONTACT=Default Contact\nLOCATION=");
		sb_puts(&sb, cfg->location); sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "setIdentity") == 0) {
		qp_get_str(query, "NAME", cfg->name, sizeof(cfg->name));
		qp_get_str(query, "LOCATION", cfg->location, sizeof(cfg->location));
	} else if (str_cmp(cmd, "getDateTime") == 0) {
		sb_puts(&sb, "TIMEZONE=1200\nDAYLIGHT=0\nSECOND=");
		sb_putu(&sb, sys_epoch_sec());
		sb_puts(&sb, "\nOFFSET=0\n");
	} else if (str_cmp(cmd, "getLed") == 0) {
		sb_puts(&sb, "ENABLE="); sb_puti(&sb, cfg->led_enable);
		sb_puts(&sb, "\nFLASHIFVIEWER=0\nBRIGHT=1\nONDURATION=0\nOFFDURATION=0\n");
	} else if (str_cmp(cmd, "setLed") == 0) {
		qp_get_int(query, "ENABLE", &cfg->led_enable);
		hw_apply_leds(hw);
	} else if (str_cmp(cmd, "getNightVision") == 0) {
		sb_puts(&sb, "IRLED="); sb_puti(&sb, cfg->irled_mode);
		sb_puts(&sb, "\nBWMODE="); sb_puti(&sb, cfg->bw_mode);
		sb_puts(&sb, "\nMOONLIGHT=0\nIRCUT="); sb_puti(&sb, cfg->ircut_mode);
		sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "setNightVision") == 0) {
		qp_get_int(query, "IRLED", &cfg->irled_mode);
		qp_get_int(query, "BWMODE", &cfg->bw_mode);
		qp_get_int(query, "IRCUT", &cfg->ircut_mode);
		hw_apply_nightvision(hw);
	} else if (str_cmp(cmd, "getMicrophone") == 0) {
		sb_puts(&sb, "ENABLE="); sb_puti(&sb, cfg->mic_enable);
		sb_puts(&sb, "\nVOLUME="); sb_puti(&sb, cfg->mic_volume);
		sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "setMicrophone") == 0) {
		qp_get_int(query, "ENABLE", &cfg->mic_enable);
		qp_get_int(query, "VOLUME", &cfg->mic_volume);
		if (cfg->mic_volume < 0) cfg->mic_volume = 0;
		if (cfg->mic_volume > 100) cfg->mic_volume = 100;
	} else if (str_cmp(cmd, "getMotion") == 0) {
		sb_puts(&sb, "WINDOW=1\nENABLE="); sb_puti(&sb, cfg->motion_enable);
		sb_puts(&sb, "\nLEFT=0\nTOP=0\nRIGHT=639\nBOTTOM=479\nTHRESHOLD=");
		sb_puti(&sb, cfg->motion_thresh);
		sb_puts(&sb, "\nSENSITIVITY="); sb_puti(&sb, cfg->motion_sens);
		sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "setMotion") == 0) {
		qp_get_int(query, "ENABLE", &cfg->motion_enable);
		qp_get_int(query, "THRESHOLD", &cfg->motion_thresh);
		qp_get_int(query, "SENSITIVITY", &cfg->motion_sens);
	} else if (str_cmp(cmd, "getStream") == 0) {
		int stype = 0;
		qp_get_int(query, "TYPE", &stype);
		sb_puts(&sb, "ENABLE=1\nSIZE=");
		sb_puts(&sb, stype ? "FSIZE" : "HDSIZE");
		sb_puts(&sb, "\nFRAMERATE="); sb_putu(&sb, cfg->fps);
		sb_puts(&sb, "\nH264BITRATE=1024\nMPEG4BITRATE=1024\nMJPEGQUALITY=");
		sb_putu(&sb, cfg->quality);
		sb_puts(&sb, "\nJPEGQUALITY="); sb_putu(&sb, cfg->quality);
		sb_puts(&sb, "\nAUDIOCODEC=PCMU\nAUDIOBITRATE=64000\nAUTH=");
		sb_putu(&sb, cfg->auth_b64[0] ? 1U : 0U);
		sb_puts(&sb, "\nH264BUFFERSEC=0\n");
	} else if (str_cmp(cmd, "setStream") == 0) {
		int q, fps;
		if (qp_get_int(query, "MJPEGQUALITY", &q) || qp_get_int(query, "JPEGQUALITY", &q)) {
			if (q < 10) q = 10;
			if (q > 95) q = 95;
			cfg->quality = (uint8_t)q;
			jpeg_enc_set_quality(srv->jctx, cfg->quality);
		}
		if (qp_get_int(query, "FRAMERATE", &fps) && fps >= 1 && fps <= 30)
			cfg->fps = (uint32_t)fps;
	} else if (str_cmp(cmd, "getRecordingStatus") == 0) {
		int on = (srv->rec && srv->rec->active) ? 1 : 0;
		sb_puts(&sb, "ALARM="); sb_puti(&sb, on);
		sb_puts(&sb, "\nCONTINUOUS=0\n");
	} else if (str_cmp(cmd, "recStart") == 0) {
		if (srv->rec && rec_start(srv->rec, cfg->width, cfg->height, cfg->fps,
					  1, cfg->rec_duration, sys_now_ms()) == 0) {
			sb_puts(&sb, "FILE="); sb_puts(&sb, srv->rec->cur_name); sb_putc(&sb, '\n');
		} else {
			sb_puts(&sb, "ERR=no_sd_or_busy\n");
		}
	} else if (str_cmp(cmd, "recStop") == 0) {
		if (srv->rec && srv->rec->active)
			rec_stop(srv->rec);
	} else if (str_cmp(cmd, "getStorageStatus") == 0) {
		int ready; uint32_t tot, used, avail, cnt;
		hw_get_sd_status(&ready, &tot, &used, &avail, &cnt);
		sb_puts(&sb, "ENABLE=enable\nDEVICE=sd\nREADY=");
		sb_puts(&sb, ready ? "yes" : "no");
		sb_puts(&sb, "\nTOTAL="); sb_putu(&sb, tot);
		sb_puts(&sb, "\nUSED="); sb_putu(&sb, used);
		sb_puts(&sb, "\nAVAILABLE="); sb_putu(&sb, avail);
		sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "getStorageFileCount") == 0) {
		char files[REC_MAX_FILES][48];
		int nf = rec_list_files(files, REC_MAX_FILES);
		sb_puts(&sb, "NUM="); sb_puti(&sb, nf); sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "getStorageFileList") == 0) {
		char files[REC_MAX_FILES][48];
		int nf = rec_list_files(files, REC_MAX_FILES);
		int i;
		sb_puts(&sb, "NUM="); sb_puti(&sb, nf); sb_putc(&sb, '\n');
		for (i = 0; i < nf && sb.len + 60 < sb.cap; i++) {
			sb_puts(&sb, "FILE="); sb_puts(&sb, files[i]); sb_putc(&sb, '\n');
		}
	} else if (str_cmp(cmd, "getStorageAlarmRecord") == 0) {
		sb_puts(&sb, "ENABLE="); sb_puti(&sb, cfg->rec_alarm_enable);
		sb_puts(&sb, "\nSCHED=0\nSCHEDID=1\nSTREAMID=0\nDURATION=");
		sb_putu(&sb, cfg->rec_duration);
		sb_puts(&sb, "\nSPLITDURATION=120\nTHUMBNAIL=0\nFILENAME=rec\nSUFFIX=2\n");
	} else if (str_cmp(cmd, "setStorageAlarmRecord") == 0) {
		int dur;
		qp_get_int(query, "ENABLE", &cfg->rec_alarm_enable);
		if (qp_get_int(query, "DURATION", &dur) && dur >= 5 && dur <= 120)
			cfg->rec_duration = (uint32_t)dur;
	} else if (str_cmp(cmd, "getStorageContinueRecord") == 0) {
		sb_puts(&sb, "ENABLE=0\nSCHED=0\nSCHEDID=1\nSTREAMID=0\n"
			     "SPLITDURATION=60\nTHUMBNAIL=0\nFILENAME=MP\nSUFFIX=2\n");
	} else if (str_cmp(cmd, "getTcpip") == 0 || str_cmp(cmd, "getTcpipStatus") == 0) {
		hw_refresh_netinfo(hw);
		sb_puts(&sb, "PROTO=DHCP\nIPADDR="); sb_puts(&sb, hw->ip_str);
		sb_puts(&sb, "\nNETMASK="); sb_puts(&sb, hw->mask_str);
		sb_puts(&sb, "\nGATEWAY=\nDNS1=\nDNS2=\n");
	} else if (str_cmp(cmd, "getWlan") == 0) {
		sb_puts(&sb, "ENABLE=0\nSSID=\nMODE=INFRA\nSECURITY=WPA2-PSK\n"
			     "ENCRYPTION=AES\nAUTHTYPE=AUTO\nMTU=1500\n");
	} else if (str_cmp(cmd, "getWlanStatus") == 0) {
		sb_puts(&sb, "LINK=0\n");
	} else if (str_cmp(cmd, "getUpnp") == 0) {
		sb_puts(&sb, "ENABLE=0\nHTTPPORTFORWARD=0\nMINEXTHTTPPORT=8150\n"
			     "MAXEXTHTTPPORT=8350\nRTPPORTFORWARD=0\n");
	} else if (str_cmp(cmd, "getUpnpStatus") == 0) {
		sb_puts(&sb, "STATUS=0\n");
	} else if (str_cmp(cmd, "getNtp") == 0) {
		sb_puts(&sb, "ENABLE=0\nSERVER=pool.ntp.org\n");
	} else if (str_cmp(cmd, "getAnonymousAccess") == 0) {
		sb_puts(&sb, "ENABLE="); sb_putu(&sb, cfg->auth_b64[0] ? 0U : 1U); sb_putc(&sb, '\n');
	} else if (str_cmp(cmd, "getAuthMethod") == 0) {
		sb_puts(&sb, "AUTHMETHOD=1\n");
	} else if (str_cmp(cmd, "getEthernetStatus") == 0) {
		sb_puts(&sb, "LINK=1\nSPEED=100\nDUPLEX=FULL\n");
	} else if (str_cmp(cmd, "getDigitalIo") == 0) {
		sb_puts(&sb, "INPUT=0\nOUTPUT=0\n");
	} else if (str_cmp(cmd, "getUserList") == 0) {
		sb_puts(&sb, "USER1=admin\nGROUP1=admin\n");
	} else if (str_cmp(cmd, "getDdns") == 0 || str_cmp(cmd, "getDdnsStatus") == 0) {
		sb_puts(&sb, "ENABLE=0\nSTATUS=0\n");
	} else if (str_cmp(cmd, "getSchedule") == 0) {
		sb_puts(&sb, "ENABLE=0\n");
	}

	send_http_text(fd, "text/plain", sb.buf, sb.len);
}

int http_ndcp_init(struct http_ndcp_server *srv, struct hw_state *hw,
		   struct jpeg_enc_ctx *jctx, struct avi_rec *rec,
		   uint16_t http_port, uint16_t ndcp_port)
{
	struct sockaddr_in sa;
	int fd, one = 1, i;

	mem_zero(srv, sizeof(*srv));
	srv->hw = hw;
	srv->jctx = jctx;
	srv->rec = rec;
	srv->http_fd = -1;
	srv->ndcp_fd = -1;
	for (i = 0; i < HTTP_MAX_CLIENTS; i++)
		srv->clients[i].fd = -1;

	/* HTTP TCP listener */
	fd = sys_socket(AF_INET, SOCK_STREAM, 0);
	if (fd < 0) return fd;
	sys_setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
	set_nb(fd);
	mem_zero(&sa, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_port = htons(http_port);
	if (sys_bind(fd, (const struct sockaddr *)&sa, sizeof(sa)) < 0 ||
	    sys_listen(fd, 6) < 0) {
		sys_close(fd);
		return -1;
	}
	srv->http_fd = fd;

	/* NDCP UDP 33360 discovery listener */
	fd = sys_socket(AF_INET, SOCK_DGRAM, 0);
	if (fd >= 0) {
		sys_setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
		sys_setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one));
		set_nb(fd);
		mem_zero(&sa, sizeof(sa));
		sa.sin_family = AF_INET;
		sa.sin_port = htons(ndcp_port);
		if (sys_bind(fd, (const struct sockaddr *)&sa, sizeof(sa)) == 0)
			srv->ndcp_fd = fd;
		else
			sys_close(fd);
	}
	return 0;
}

void http_close_client(struct http_ndcp_server *srv, int idx)
{
	if (srv->clients[idx].fd >= 0) {
		sys_close(srv->clients[idx].fd);
		srv->clients[idx].fd = -1;
	}
	srv->clients[idx].is_mjpeg = 0;
	srv->clients[idx].rx_len = 0;
}

void http_accept(struct http_ndcp_server *srv)
{
	struct sockaddr_in peer;
	uint32_t sl = sizeof(peer);
	int fd, i, sndbuf = 131072;

	fd = sys_accept(srv->http_fd, (struct sockaddr *)&peer, &sl);
	if (fd < 0) return;

	for (i = 0; i < HTTP_MAX_CLIENTS; i++) {
		if (srv->clients[i].fd < 0) {
			srv->clients[i].fd = fd;
			srv->clients[i].is_mjpeg = 0;
			srv->clients[i].rx_len = 0;
			set_nb(fd);
			sys_setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));
			return;
		}
	}
	sys_close(fd);
}

void http_handle_client(struct http_ndcp_server *srv, int idx)
{
	struct http_client *c = &srv->clients[idx];
	ssize_t n;
	const char *p, *q;
	char path[160], query[256];
	size_t pi = 0, qi = 0;

	n = sys_read(c->fd, c->rx + c->rx_len, sizeof(c->rx) - 1 - c->rx_len);
	if (n <= 0) {
		if (n != -EAGAIN) http_close_client(srv, idx);
		return;
	}
	c->rx_len += (size_t)n;
	c->rx[c->rx_len] = 0;

	if (c->is_mjpeg)
		return;
	if (!str_find(c->rx, "\r\n\r\n"))
		return;

	/* Parse request path + query */
	p = c->rx;
	while (*p && *p != ' ') p++;
	while (*p == ' ') p++;
	while (*p && *p != ' ' && *p != '?' && *p != '\r' && pi + 1 < sizeof(path))
		path[pi++] = *p++;
	path[pi] = 0;
	query[0] = 0;
	if (*p == '?') {
		p++;
		while (*p && *p != ' ' && *p != '\r' && qi + 1 < sizeof(query))
			query[qi++] = *p++;
		query[qi] = 0;
	}

	if (!http_check_auth(srv->hw->cfg, c->rx)) {
		char unauth[256];
		struct strbuf sb;
		sb_init(&sb, unauth, sizeof(unauth));
		sb_puts(&sb, "HTTP/1.1 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"");
		sb_puts(&sb, srv->hw->cfg->model);
		sb_puts(&sb, "\"\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
		http_send_all(c->fd, sb.buf, sb.len);
		http_close_client(srv, idx);
		return;
	}

	if (str_cmp(path, "/stream.mjpeg") == 0) {
		static const char mhdr[] =
			"HTTP/1.1 200 OK\r\nServer: TriVision-Cam\r\n"
			"Cache-Control: no-cache\r\n"
			"Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n";
		if (http_send_all(c->fd, mhdr, sizeof(mhdr) - 1) == 0) {
			c->is_mjpeg = 1;
			return;
		}
		http_close_client(srv, idx);
		return;
	}

	if (str_cmp(path, "/snapshot.jpg") == 0) {
		if (srv->last_jpg && srv->last_jpg_len) {
			char hdr[192];
			struct strbuf sb;
			sb_init(&sb, hdr, sizeof(hdr));
			sb_puts(&sb, "HTTP/1.1 200 OK\r\nCache-Control: no-cache\r\n"
				     "Connection: close\r\nContent-Type: image/jpeg\r\nContent-Length: ");
			sb_putu(&sb, (uint32_t)srv->last_jpg_len);
			sb_puts(&sb, "\r\n\r\n");
			http_send_all(c->fd, sb.buf, sb.len);
			http_send_all(c->fd, srv->last_jpg, srv->last_jpg_len);
		} else {
			send_http_text(c->fd, "text/plain", "No frame yet\n", 13);
		}
		http_close_client(srv, idx);
		return;
	}

	if (str_ncmp(path, "/recordings/", 12) == 0) {
		const char *fname = path + 12;
		/* Prevent path traversal: allow only bare filenames with no '/' or '..' */
		if (fname[0] && !str_find(fname, "/") && !str_find(fname, "..")) {
			char fpath[128];
			struct strbuf sb;
			int rfd;
			sb_init(&sb, fpath, sizeof(fpath));
			sb_puts(&sb, REC_DIR); sb_putc(&sb, '/'); sb_puts(&sb, fname);
			rfd = sys_open(fpath, O_RDONLY, 0);
			if (rfd >= 0) {
				int32_t fsz = sys_lseek(rfd, 0, 2); /* SEEK_END */
				char hdr[192];
				uint8_t chunk[4096];
				sys_lseek(rfd, 0, 0);
				sb_init(&sb, hdr, sizeof(hdr));
				sb_puts(&sb, "HTTP/1.1 200 OK\r\nConnection: close\r\n"
					     "Content-Type: video/x-msvideo\r\nContent-Length: ");
				sb_putu(&sb, (uint32_t)(fsz > 0 ? fsz : 0));
				sb_puts(&sb, "\r\n\r\n");
				http_send_all(c->fd, sb.buf, sb.len);
				for (;;) {
					ssize_t rn = sys_read(rfd, chunk, sizeof(chunk));
					if (rn <= 0) break;
					if (http_send_all(c->fd, chunk, (size_t)rn) < 0) break;
				}
				sys_close(rfd);
				http_close_client(srv, idx);
				return;
			}
		}
		send_http_text(c->fd, "text/plain", "Not found\n", 10);
		http_close_client(srv, idx);
		return;
	}

	if (str_ncmp(path, "/form/", 6) == 0) {
		q = path + 6;
		handle_form_api(srv, c->fd, q, query);
		http_close_client(srv, idx);
		return;
	}

	/* Default: HTML5 live camera dashboard */
	send_dashboard(srv, c->fd);
	http_close_client(srv, idx);
}

int http_has_mjpeg_clients(const struct http_ndcp_server *srv)
{
	int i;
	for (i = 0; i < HTTP_MAX_CLIENTS; i++) {
		if (srv->clients[i].fd >= 0 && srv->clients[i].is_mjpeg)
			return 1;
	}
	return 0;
}

void http_push_mjpeg(struct http_ndcp_server *srv, const uint8_t *jpg, size_t len)
{
	char phdr[128];
	struct strbuf sb;
	int i;

	sb_init(&sb, phdr, sizeof(phdr));
	sb_puts(&sb, "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: ");
	sb_putu(&sb, (uint32_t)len);
	sb_puts(&sb, "\r\n\r\n");

	for (i = 0; i < HTTP_MAX_CLIENTS; i++) {
		if (srv->clients[i].fd < 0 || !srv->clients[i].is_mjpeg)
			continue;
		if (http_send_all(srv->clients[i].fd, sb.buf, sb.len) < 0 ||
		    http_send_all(srv->clients[i].fd, jpg, len) < 0 ||
		    http_send_all(srv->clients[i].fd, "\r\n", 2) < 0) {
			http_close_client(srv, i);
		}
	}
}

/* --- NDCP UDP 33360 discovery responder --- */
static size_t ndcp_add_tlv(uint8_t *dst, size_t off, uint8_t tag,
			   const char *val, uint8_t sep)
{
	size_t vl = str_len(val);
	dst[off++] = tag;
	dst[off++] = 0x00;
	dst[off++] = (uint8_t)vl;
	mem_copy(dst + off, val, vl);
	off += vl;
	if (sep != 0xff)
		dst[off++] = sep;
	return off;
}

void ndcp_handle_rx(struct http_ndcp_server *srv)
{
	uint8_t rx[128], tx[256];
	struct sockaddr_in peer;
	uint32_t sl = sizeof(peer);
	ssize_t n;
	size_t off, pay_len;

	n = sys_recvfrom(srv->ndcp_fd, rx, sizeof(rx), 0,
			 (struct sockaddr *)&peer, &sl);
	if (n < 16) return;
	/* Match NDCP discovery ping (01 01 00 00 00 01 ...) */
	if (rx[0] != 0x01 || rx[1] != 0x01 || rx[5] != 0x01)
		return;

	hw_refresh_netinfo(srv->hw);

	mem_zero(tx, sizeof(tx));
	tx[0] = 0x01; tx[1] = 0x01;
	tx[5] = 0x81; /* discovery reply */
	mem_copy(tx + 8, srv->hw->mac, 6);

	off = 33;
	off = ndcp_add_tlv(tx, off, 0x85, srv->hw->cfg->model, 0x00);
	off = ndcp_add_tlv(tx, off, 0x87, srv->hw->mac_str, 0x00);
	off = ndcp_add_tlv(tx, off, 0x88, srv->hw->cfg->location, 0x00);
	off = ndcp_add_tlv(tx, off, 0x89, srv->hw->cfg->name, 0x01);
	off = ndcp_add_tlv(tx, off, 0x01, srv->hw->ip_str, 0x00);
	off = ndcp_add_tlv(tx, off, 0x8a, "80", 0xff);

	pay_len = off - 32;
	tx[30] = (uint8_t)(pay_len >> 8);
	tx[31] = (uint8_t)(pay_len & 0xff);

	sys_sendto(srv->ndcp_fd, tx, off, MSG_NOSIGNAL,
		   (const struct sockaddr *)&peer, sl);
}
