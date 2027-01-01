/* SPDX-License-Identifier: GPL-2.0-only */
#include "hw.h"

/* --- V4L2 ioctl ABI (ARM32) --- */
#define _IOC(dir, type, nr, size) \
	(((dir) << 30) | ((size) << 16) | ((type) << 8) | (nr))
#define _IO(type, nr)		_IOC(0, (type), (nr), 0)
#define _IOW(type, nr, sz)	_IOC(1, (type), (nr), sizeof(sz))
#define _IOR(type, nr, sz)	_IOC(2, (type), (nr), sizeof(sz))
#define _IOWR(type, nr, sz)	_IOC(3, (type), (nr), sizeof(sz))

#define V4L2_BUF_TYPE_VIDEO_CAPTURE	1
#define V4L2_BUF_TYPE_VIDEO_OUTPUT	2
#define V4L2_MEMORY_MMAP		1
#define V4L2_MEMORY_DMABUF		4
#define V4L2_PIX_FMT_UYVY		0x59565955U
#define V4L2_PIX_FMT_H264		0x34363248U
#define V4L2_BUF_FLAG_KEYFRAME		0x00000008U
#define V4L2_CID_EXPOSURE		0x00980911
#define V4L2_CID_COLORFX		0x0098091f
#define V4L2_CID_MPEG_VIDEO_GOP_SIZE	0x009909cb
#define V4L2_CID_MPEG_VIDEO_FORCE_KEY_FRAME 0x009909e5
#define V4L2_CID_MPEG_VIDEO_H264_I_FRAME_QP 0x00990a62
#define V4L2_CID_ANALOGUE_GAIN		0x009e0903
#define V4L2_COLORFX_NONE		0
#define V4L2_COLORFX_BW			1

struct v4l2_pix_format {
	uint32_t width, height, pixelformat, field;
	uint32_t bytesperline, sizeimage, colorspace, priv;
	uint32_t flags, ycbcr_enc, quantization, xfer_func;
};

struct v4l2_format {
	uint32_t type;
	union {
		struct v4l2_pix_format pix;
		uint8_t raw[200];
	} fmt;
};

struct v4l2_requestbuffers {
	uint32_t count, type, memory, capabilities;
	uint8_t flags, reserved[3];
};

struct timeval32 { int32_t tv_sec, tv_usec; };
struct v4l2_timecode {
	uint32_t type, flags;
	uint8_t frames, seconds, minutes, hours, userbits[4];
};

struct v4l2_buffer {
	uint32_t index, type, bytesused, flags, field;
	struct timeval32 timestamp;
	struct v4l2_timecode timecode;
	uint32_t sequence, memory;
	union { uint32_t offset; unsigned long userptr; int32_t fd; } m;
	uint32_t length, reserved2, request_fd;
};

struct v4l2_exportbuffer {
	uint32_t type, index, plane, flags;
	int32_t fd;
	uint32_t reserved[11];
};

struct v4l2_control { uint32_t id; int32_t value; };

#define VIDIOC_S_FMT		_IOWR('V',  5, struct v4l2_format)
#define VIDIOC_REQBUFS		_IOWR('V',  8, struct v4l2_requestbuffers)
#define VIDIOC_QUERYBUF		_IOWR('V',  9, struct v4l2_buffer)
#define VIDIOC_QBUF		_IOWR('V', 15, struct v4l2_buffer)
#define VIDIOC_EXPBUF		_IOWR('V', 16, struct v4l2_exportbuffer)
#define VIDIOC_DQBUF		_IOWR('V', 17, struct v4l2_buffer)
#define VIDIOC_STREAMON		_IOW('V',  18, int32_t)
#define VIDIOC_STREAMOFF	_IOW('V',  19, int32_t)
#define VIDIOC_S_CTRL		_IOWR('V', 28, struct v4l2_control)

/* --- ALSA PCM ioctl ABI (ARM32) --- */
#define SNDRV_PCM_ACCESS_RW_INTERLEAVED	3
#define SNDRV_PCM_FORMAT_S16_LE		2
#define SNDRV_PCM_HW_PARAM_ACCESS	0
#define SNDRV_PCM_HW_PARAM_FORMAT	1
#define SNDRV_PCM_HW_PARAM_SUBFORMAT	2
#define SNDRV_PCM_HW_PARAM_CHANNELS	10
#define SNDRV_PCM_HW_PARAM_RATE		11
#define SNDRV_PCM_HW_PARAM_PERIOD_SIZE	13
#define SNDRV_PCM_HW_PARAM_PERIODS	15

struct snd_mask { uint32_t bits[8]; };
struct snd_interval {
	uint32_t min, max;
	uint32_t openmin:1, openmax:1, integer:1, empty:1;
};
struct snd_pcm_hw_params {
	uint32_t flags;
	struct snd_mask masks[3];
	struct snd_mask mres[5];
	struct snd_interval intervals[12];
	struct snd_interval ires[9];
	uint32_t rmask, cmask, info, msbits, rate_num, rate_den, fifo_size;
	uint8_t reserved[64];
};
struct snd_xferi {
	int32_t result;
	void *buf;
	uint32_t frames;
};

#define SNDRV_PCM_IOCTL_HW_PARAMS	_IOWR('A', 0x11, struct snd_pcm_hw_params)
#define SNDRV_PCM_IOCTL_PREPARE		_IO('A', 0x40)
#define SNDRV_PCM_IOCTL_START		_IO('A', 0x42)
#define SNDRV_PCM_IOCTL_READI_FRAMES	_IOR('A', 0x51, struct snd_xferi)

/* --- GPIO v2 chardev ABI (ARM32) for IR-Cut H-bridge on gpiochip1[28..29] --- */
#define GPIO_V2_LINES_MAX		64
#define GPIO_MAX_NAME_SIZE		32
#define GPIO_V2_LINE_NUM_ATTRS_MAX	10
#define GPIO_V2_LINE_FLAG_OUTPUT	(1ULL << 3)

struct gpio_v2_line_values {
	uint64_t bits __attribute__((aligned(8)));
	uint64_t mask __attribute__((aligned(8)));
};

struct gpio_v2_line_attribute {
	uint32_t id;
	uint32_t padding;
	union {
		uint64_t flags __attribute__((aligned(8)));
		uint64_t values __attribute__((aligned(8)));
		uint32_t debounce_period_us;
	};
};

struct gpio_v2_line_config_attribute {
	struct gpio_v2_line_attribute attr;
	uint64_t mask __attribute__((aligned(8)));
};

struct gpio_v2_line_config {
	uint64_t flags __attribute__((aligned(8)));
	uint32_t num_attrs;
	uint32_t padding[5];
	struct gpio_v2_line_config_attribute attrs[GPIO_V2_LINE_NUM_ATTRS_MAX];
};

struct gpio_v2_line_request {
	uint32_t offsets[GPIO_V2_LINES_MAX];
	char consumer[GPIO_MAX_NAME_SIZE];
	struct gpio_v2_line_config config;
	uint32_t num_lines;
	uint32_t event_buffer_size;
	uint32_t padding[5];
	int32_t fd;
};

#define GPIO_V2_GET_LINE_IOCTL		_IOWR(0xB4, 0x07, struct gpio_v2_line_request)
#define GPIO_V2_LINE_SET_VALUES_IOCTL	_IOWR(0xB4, 0x0F, struct gpio_v2_line_values)

/* --- Network SIOCGIF* ioctls --- */
#define SIOCGIFADDR	0x8915
#define SIOCGIFNETMASK	0x891b
#define SIOCGIFHWADDR	0x8927

struct ifreq_arm {
	char ifr_name[16];
	union {
		struct sockaddr ifr_addr;
		struct sockaddr ifr_hwaddr;
		uint8_t raw[16];
	} u;
};

/* --- Sysfs tiny helpers --- */
static int write_sysfs_str(const char *path, const char *val)
{
	int fd = sys_open(path, O_WRONLY, 0);
	if (fd < 0) return -1;
	sys_write(fd, val, str_len(val));
	sys_close(fd);
	return 0;
}

static int read_sysfs_str(const char *path, char *buf, size_t cap)
{
	int fd = sys_open(path, O_RDONLY, 0);
	ssize_t n;
	if (fd < 0) return -1;
	n = sys_read(fd, buf, cap - 1);
	sys_close(fd);
	if (n < 0) return -1;
	buf[n] = 0;
	return (int)n;
}

static void v4l2_set_ctrl(int fd, uint32_t id, int32_t val)
{
	struct v4l2_control c = { id, val };
	if (fd >= 0)
		sys_ioctl(fd, VIDIOC_S_CTRL, &c);
}

/* --- G.711 u-law encoder (ITU-T G.711) --- */
static uint8_t linear_to_ulaw(int16_t pcm)
{
	int sign = (pcm < 0) ? 0x80 : 0x00;
	int mag = (pcm < 0) ? -pcm : pcm;
	int exp = 7, mant;
	static const int exp_lut[8] = {
		0x00ff, 0x01ff, 0x03ff, 0x07ff,
		0x0fff, 0x1fff, 0x3fff, 0x7fff
	};

	if (mag > 32635) mag = 32635;
	mag += 0x84;
	for (exp = 0; exp < 7; exp++) {
		if (mag <= exp_lut[exp])
			break;
	}
	mant = (mag >> (exp + 3)) & 0x0f;
	return (uint8_t)~(sign | (exp << 4) | mant);
}

/* --- ALSA init (16 kHz mono S16_LE, non-blocking) --- */
static int hw_alsa_init(struct hw_state *hw)
{
	struct snd_pcm_hw_params hp;
	int fd, i, r;

	fd = sys_open("/dev/snd/pcmC0D0c", O_RDONLY | O_NONBLOCK, 0);
	if (fd < 0) {
		hw->alsa_fd = -1;
		return -1;
	}

	mem_zero(&hp, sizeof(hp));
	for (i = 0; i < 3; i++) {
		int j;
		for (j = 0; j < 8; j++) hp.masks[i].bits[j] = 0xffffffffU;
	}
	for (i = 0; i < 12; i++) {
		hp.intervals[i].min = 0;
		hp.intervals[i].max = 0xffffffffU;
	}
	mem_zero(&hp.masks[SNDRV_PCM_HW_PARAM_ACCESS], sizeof(struct snd_mask));
	hp.masks[SNDRV_PCM_HW_PARAM_ACCESS].bits[0] = 1U << SNDRV_PCM_ACCESS_RW_INTERLEAVED;
	mem_zero(&hp.masks[SNDRV_PCM_HW_PARAM_FORMAT], sizeof(struct snd_mask));
	hp.masks[SNDRV_PCM_HW_PARAM_FORMAT].bits[0] = 1U << SNDRV_PCM_FORMAT_S16_LE;
	mem_zero(&hp.masks[SNDRV_PCM_HW_PARAM_SUBFORMAT], sizeof(struct snd_mask));
	hp.masks[SNDRV_PCM_HW_PARAM_SUBFORMAT].bits[0] = 1U;

	hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - 8].min = 1;
	hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - 8].max = 1;
	hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - 8].integer = 1;
	hp.intervals[SNDRV_PCM_HW_PARAM_RATE - 8].min = 16000;
	hp.intervals[SNDRV_PCM_HW_PARAM_RATE - 8].max = 16000;
	hp.intervals[SNDRV_PCM_HW_PARAM_RATE - 8].integer = 1;
	hp.intervals[SNDRV_PCM_HW_PARAM_PERIOD_SIZE - 8].min = 320;
	hp.intervals[SNDRV_PCM_HW_PARAM_PERIOD_SIZE - 8].max = 320;
	hp.intervals[SNDRV_PCM_HW_PARAM_PERIOD_SIZE - 8].integer = 1;
	hp.intervals[SNDRV_PCM_HW_PARAM_PERIODS - 8].min = 4;
	hp.intervals[SNDRV_PCM_HW_PARAM_PERIODS - 8].max = 8;
	hp.intervals[SNDRV_PCM_HW_PARAM_PERIODS - 8].integer = 1;
	hp.rmask = 0xffffffffU;

	r = sys_ioctl(fd, SNDRV_PCM_IOCTL_HW_PARAMS, &hp);
	if (r < 0) {
		sys_close(fd);
		hw->alsa_fd = -1;
		return r;
	}
	sys_ioctl(fd, SNDRV_PCM_IOCTL_PREPARE, NULL);
	sys_ioctl(fd, SNDRV_PCM_IOCTL_START, NULL);
	hw->alsa_fd = fd;
	return 0;
}

int hw_audio_read_pcmu(struct hw_state *hw, uint8_t out_ulaw[160])
{
	struct snd_xferi xf;
	int r, i;

	if (hw->alsa_fd < 0)
		return -1;

	xf.result = 0;
	xf.buf = hw->pcm_buf;
	xf.frames = 320;
	r = sys_ioctl(hw->alsa_fd, SNDRV_PCM_IOCTL_READI_FRAMES, &xf);
	if (r < 0) {
		if (r == -EPIPE) {
			sys_ioctl(hw->alsa_fd, SNDRV_PCM_IOCTL_PREPARE, NULL);
			sys_ioctl(hw->alsa_fd, SNDRV_PCM_IOCTL_START, NULL);
		}
		return -1;
	}

	if (!hw->cfg->mic_enable || hw->cfg->mic_volume == 0) {
		for (i = 0; i < 160; i++)
			out_ulaw[i] = 0xff; /* u-law silence */
		return 160;
	}

	/* 2:1 box-filter downsample 16kHz -> 8kHz + software volume + u-law */
	{
		int32_t vol = hw->cfg->mic_volume; /* 0..100 */
		for (i = 0; i < 160; i++) {
			int32_t s = ((int32_t)hw->pcm_buf[i * 2] +
				     (int32_t)hw->pcm_buf[i * 2 + 1]) >> 1;
			s = (s * vol) / 60;
			if (s > 32767) s = 32767;
			if (s < -32768) s = -32768;
			out_ulaw[i] = linear_to_ulaw((int16_t)s);
		}
	}
	return 160;
}

/* --- V4L2 init --- */
static int hw_v4l2_init(struct hw_state *hw)
{
	struct v4l2_format fmt;
	struct v4l2_requestbuffers req;
	struct v4l2_buffer buf;
	int32_t type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	uint32_t i;
	int fd, r;

	fd = sys_open("/dev/video0", O_RDWR | O_NONBLOCK, 0);
	if (fd < 0)
		return fd;

	mem_zero(&fmt, sizeof(fmt));
	fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	fmt.fmt.pix.width = hw->cfg->width;
	fmt.fmt.pix.height = hw->cfg->height;
	fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_UYVY;
	r = sys_ioctl(fd, VIDIOC_S_FMT, &fmt);
	if (r < 0) {
		sys_close(fd);
		return r;
	}
	hw->cfg->width = fmt.fmt.pix.width;
	hw->cfg->height = fmt.fmt.pix.height;

	mem_zero(&req, sizeof(req));
	req.count = HW_V4L2_BUFS;
	req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	req.memory = V4L2_MEMORY_MMAP;
	r = sys_ioctl(fd, VIDIOC_REQBUFS, &req);
	if (r < 0) {
		sys_close(fd);
		return r;
	}
	hw->v4l2_nbufs = req.count;

	for (i = 0; i < req.count; i++) {
		struct v4l2_exportbuffer exp;

		mem_zero(&buf, sizeof(buf));
		buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		buf.memory = V4L2_MEMORY_MMAP;
		buf.index = i;
		r = sys_ioctl(fd, VIDIOC_QUERYBUF, &buf);
		if (r < 0) { sys_close(fd); return r; }
		hw->v4l2_lens[i] = buf.length;
		hw->v4l2_maps[i] = (uint8_t *)sys_mmap(NULL, buf.length,
						       PROT_READ | PROT_WRITE,
						       MAP_SHARED, fd,
						       buf.m.offset >> 12);

		mem_zero(&exp, sizeof(exp));
		exp.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		exp.index = i;
		exp.flags = O_RDWR;
		hw->v4l2_dmabufs[i] = (sys_ioctl(fd, VIDIOC_EXPBUF, &exp) == 0) ? exp.fd : -1;

		r = sys_ioctl(fd, VIDIOC_QBUF, &buf);
		if (r < 0) { sys_close(fd); return r; }
	}

	hw->exposure = 900;
	hw->gain = 40;
	v4l2_set_ctrl(fd, V4L2_CID_EXPOSURE, hw->exposure);
	v4l2_set_ctrl(fd, V4L2_CID_ANALOGUE_GAIN, hw->gain);

	r = sys_ioctl(fd, VIDIOC_STREAMON, &type);
	if (r < 0) {
		sys_close(fd);
		return r;
	}

	hw->v4l2_fd = fd;
	return 0;
}

static int hw_h264_init(struct hw_state *hw)
{
	struct v4l2_format fmt;
	struct v4l2_requestbuffers req;
	struct v4l2_buffer buf;
	int32_t t_out = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	int32_t t_cap = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	int fd, i;

	hw->h264_fd = -1;
	hw->h264_last_cap_idx = -1;
	if (hw->v4l2_dmabufs[0] < 0)
		return -1;

	fd = sys_open("/dev/video1", O_RDWR, 0);
	if (fd < 0)
		return -1;

	mem_zero(&fmt, sizeof(fmt));
	fmt.type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	fmt.fmt.pix.width = hw->cfg->width;
	fmt.fmt.pix.height = hw->cfg->height;
	fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_UYVY;
	if (sys_ioctl(fd, VIDIOC_S_FMT, &fmt) < 0) goto err;

	mem_zero(&fmt, sizeof(fmt));
	fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	fmt.fmt.pix.width = hw->cfg->width;
	fmt.fmt.pix.height = hw->cfg->height;
	fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_H264;
	if (sys_ioctl(fd, VIDIOC_S_FMT, &fmt) < 0) goto err;

	mem_zero(&req, sizeof(req));
	req.count = hw->v4l2_nbufs;
	req.type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	req.memory = V4L2_MEMORY_DMABUF;
	if (sys_ioctl(fd, VIDIOC_REQBUFS, &req) < 0) goto err;

	mem_zero(&req, sizeof(req));
	req.count = 2;
	req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	req.memory = V4L2_MEMORY_MMAP;
	if (sys_ioctl(fd, VIDIOC_REQBUFS, &req) < 0) goto err;

	for (i = 0; i < 2; i++) {
		mem_zero(&buf, sizeof(buf));
		buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		buf.memory = V4L2_MEMORY_MMAP;
		buf.index = (uint32_t)i;
		if (sys_ioctl(fd, VIDIOC_QUERYBUF, &buf) < 0) goto err;
		hw->h264_lens[i] = buf.length;
		hw->h264_maps[i] = (uint8_t *)sys_mmap(NULL, buf.length,
						       PROT_READ | PROT_WRITE,
						       MAP_SHARED, fd,
						       buf.m.offset >> 12);
		if (sys_ioctl(fd, VIDIOC_QBUF, &buf) < 0) goto err;
	}

	v4l2_set_ctrl(fd, V4L2_CID_MPEG_VIDEO_GOP_SIZE, 30);
	v4l2_set_ctrl(fd, V4L2_CID_MPEG_VIDEO_H264_I_FRAME_QP, 28);

	if (sys_ioctl(fd, VIDIOC_STREAMON, &t_out) < 0 ||
	    sys_ioctl(fd, VIDIOC_STREAMON, &t_cap) < 0)
		goto err;

	hw->h264_fd = fd;
	return 0;

err:
	sys_close(fd);
	return -1;
}

int hw_h264_encode(struct hw_state *hw, int cam_idx, const uint8_t **out,
		   uint32_t *out_len, int *is_key)
{
	struct v4l2_buffer eb_in, eb_out;

	if (hw->h264_fd < 0 || cam_idx < 0 || hw->v4l2_dmabufs[cam_idx] < 0)
		return -1;

	mem_zero(&eb_in, sizeof(eb_in));
	eb_in.type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	eb_in.memory = V4L2_MEMORY_DMABUF;
	eb_in.index = (uint32_t)cam_idx;
	eb_in.m.fd = hw->v4l2_dmabufs[cam_idx];
	eb_in.bytesused = hw->cfg->width * hw->cfg->height * 2;
	if (sys_ioctl(hw->h264_fd, VIDIOC_QBUF, &eb_in) < 0)
		return -1;

	mem_zero(&eb_out, sizeof(eb_out));
	eb_out.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	eb_out.memory = V4L2_MEMORY_MMAP;
	if (sys_ioctl(hw->h264_fd, VIDIOC_DQBUF, &eb_out) < 0)
		return -1;

	mem_zero(&eb_in, sizeof(eb_in));
	eb_in.type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	eb_in.memory = V4L2_MEMORY_DMABUF;
	sys_ioctl(hw->h264_fd, VIDIOC_DQBUF, &eb_in);

	hw->h264_last_cap_idx = (int)eb_out.index;
	*out = hw->h264_maps[eb_out.index];
	*out_len = eb_out.bytesused;
	if (is_key)
		*is_key = (eb_out.flags & V4L2_BUF_FLAG_KEYFRAME) ? 1 : 0;
	return 0;
}

void hw_h264_release(struct hw_state *hw)
{
	struct v4l2_buffer eb_out;

	if (hw->h264_fd < 0 || hw->h264_last_cap_idx < 0)
		return;
	mem_zero(&eb_out, sizeof(eb_out));
	eb_out.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	eb_out.memory = V4L2_MEMORY_MMAP;
	eb_out.index = (uint32_t)hw->h264_last_cap_idx;
	sys_ioctl(hw->h264_fd, VIDIOC_QBUF, &eb_out);
	hw->h264_last_cap_idx = -1;
}

void hw_h264_force_keyframe(struct hw_state *hw)
{
	if (hw->h264_fd >= 0)
		v4l2_set_ctrl(hw->h264_fd, V4L2_CID_MPEG_VIDEO_FORCE_KEY_FRAME, 0);
}

int hw_video_dqbuf(struct hw_state *hw, const uint8_t **data, uint32_t *len)
{
	struct v4l2_buffer buf;
	int r;

	if (hw->v4l2_fd < 0)
		return -1;
	mem_zero(&buf, sizeof(buf));
	buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	buf.memory = V4L2_MEMORY_MMAP;
	r = sys_ioctl(hw->v4l2_fd, VIDIOC_DQBUF, &buf);
	if (r < 0)
		return r;
	*data = hw->v4l2_maps[buf.index];
	*len = buf.bytesused;
	return (int)buf.index;
}

void hw_video_qbuf(struct hw_state *hw, int idx)
{
	struct v4l2_buffer buf;

	if (hw->v4l2_fd < 0 || idx < 0)
		return;
	mem_zero(&buf, sizeof(buf));
	buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	buf.memory = V4L2_MEMORY_MMAP;
	buf.index = (uint32_t)idx;
	sys_ioctl(hw->v4l2_fd, VIDIOC_QBUF, &buf);
}

void hw_update_ae(struct hw_state *hw, uint32_t mean_y)
{
	uint64_t now = sys_now_ms();
	int32_t new_exp = hw->exposure;
	int32_t new_gain = hw->gain;
	uint32_t y;

	/* Wait for sensor + VCAP 3-frame pipeline latency before next AE step */
	if (hw->ae_last_ms && (now - hw->ae_last_ms) < 250ULL)
		return;

	/* Target mean Y = 115, deadband 95..135 */
	if (mean_y >= 95 && mean_y <= 135)
		return;

	y = (mean_y < 4) ? 4U : mean_y;

	if (mean_y < 95) {
		if (hw->exposure < 1115) {
			/* Damped multiplicative step: +10%..+35% */
			int32_t delta = (int32_t)(((uint32_t)hw->exposure * (115U - y)) / (y * 3U));
			int32_t max_step = (hw->exposure / 3) + 4;
			if (delta < 2) delta = 2;
			if (delta > max_step) delta = max_step;
			new_exp = hw->exposure + delta;
			if (new_exp > 1115) new_exp = 1115;
		} else if (hw->gain < 135) {
			int32_t step = (mean_y < 45) ? 6 : 2;
			new_gain = hw->gain + step;
			if (new_gain > 135) new_gain = 135;
		}
	} else {
		if (hw->gain > 0) {
			int32_t step = (mean_y > 190) ? 8 : 3;
			new_gain = hw->gain - step;
			if (new_gain < 0) new_gain = 0;
		} else if (hw->exposure > 2) {
			/* Damped multiplicative step: -10%..-30% */
			int32_t delta = (int32_t)(((uint32_t)hw->exposure * (y - 115U)) / (y * 2U));
			int32_t max_step = (hw->exposure / 3) + 2;
			if (delta < 1) delta = 1;
			if (delta > max_step) delta = max_step;
			new_exp = hw->exposure - delta;
			if (new_exp < 2) new_exp = 2;
		}
	}

	if (new_exp != hw->exposure) {
		hw->exposure = new_exp;
		v4l2_set_ctrl(hw->v4l2_fd, V4L2_CID_EXPOSURE, hw->exposure);
		hw->ae_last_ms = now;
	}
	if (new_gain != hw->gain) {
		hw->gain = new_gain;
		v4l2_set_ctrl(hw->v4l2_fd, V4L2_CID_ANALOGUE_GAIN, hw->gain);
		hw->ae_last_ms = now;
	}
}

int hw_read_light_sensor(void)
{
	char b[16];
	if (read_sysfs_str("/sys/bus/iio/devices/iio:device0/in_voltage0_raw", b, sizeof(b)) < 0)
		return 128;
	return (int)str_to_u32(b);
}

void hw_apply_leds(struct hw_state *hw)
{
	write_sysfs_str("/sys/class/leds/green:lan/brightness",
			hw->cfg->led_enable ? "1" : "0");
}

static void hw_ircut_init(struct hw_state *hw)
{
	struct gpio_v2_line_request req;
	int cfd;

	hw->ircut_fd = -1;
	hw->ircut_state = -1;
	hw->ircut_off_ms = 0;

	cfd = sys_open("/dev/gpiochip1", O_RDWR, 0);
	if (cfd < 0)
		return;

	mem_zero(&req, sizeof(req));
	req.offsets[0] = 28; /* ircut-0 (GPIO1[28]) */
	req.offsets[1] = 29; /* ircut-1 (GPIO1[29]) */
	req.num_lines = 2;
	mem_copy(req.consumer, "ircut", 6);
	req.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;

	if (sys_ioctl(cfd, GPIO_V2_GET_LINE_IOCTL, &req) == 0 && req.fd >= 0) {
		struct gpio_v2_line_values v = { .bits = 0, .mask = 3 };
		hw->ircut_fd = req.fd;
		sys_ioctl(hw->ircut_fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &v);
	}
	sys_close(cfd);
}

static void hw_ircut_set_raw(struct hw_state *hw, uint64_t bits)
{
	struct gpio_v2_line_values v = { .bits = bits, .mask = 3 };

	if (hw->ircut_fd >= 0)
		sys_ioctl(hw->ircut_fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &v);
}

void hw_poll_ircut(struct hw_state *hw, uint64_t now_ms)
{
	if (hw->ircut_off_ms && now_ms >= hw->ircut_off_ms) {
		hw_ircut_set_raw(hw, 0); /* de-energize coil (0, 0) */
		hw->ircut_off_ms = 0;
	}
}

void hw_apply_nightvision(struct hw_state *hw)
{
	int light = hw_read_light_sensor();
	int dark = (light > 140);
	int ir_on = (hw->cfg->irled_mode == 1) || (hw->cfg->irled_mode == 2 && dark);
	int bw_on = (hw->cfg->bw_mode == 1) || (hw->cfg->bw_mode == 2 && dark);
	int cut_night = (hw->cfg->ircut_mode == 1) || (hw->cfg->ircut_mode == 2 && dark);

	if (ir_on != hw->irled_active) {
		hw->irled_active = ir_on;
		write_sysfs_str("/sys/class/leds/ir:indicator/brightness",
				ir_on ? "1" : "0");
	}
	if (bw_on != hw->isp_bw_active) {
		hw->isp_bw_active = bw_on;
		v4l2_set_ctrl(hw->v4l2_fd, V4L2_CID_COLORFX,
			      bw_on ? V4L2_COLORFX_BW : V4L2_COLORFX_NONE);
	}
	if (cut_night != hw->ircut_state && hw->ircut_fd >= 0) {
		hw->ircut_state = cut_night;
		/* Verified from NC236 stock kernel: day=(1,0), night=(0,1), idle=(0,0) */
		hw_ircut_set_raw(hw, cut_night ? 2ULL : 1ULL);
		hw->ircut_off_ms = sys_now_ms() + 180ULL;
		log_str("camd: ircut -> ");
		log_str(cut_night ? "night\n" : "day\n");
	}
}

void hw_refresh_netinfo(struct hw_state *hw)
{
	static const char * const ifaces[] = { "eth0", "wlan0" };
	static const char hex[] = "0123456789abcdef";
	int s, i;

	hw->ip_be = 0;
	hw->mask_be = 0;
	mem_zero(hw->mac, 6);
	s = sys_socket(AF_INET, SOCK_DGRAM, 0);
	if (s < 0) return;

	for (i = 0; i < 2; i++) {
		struct ifreq_arm ifr;
		mem_zero(&ifr, sizeof(ifr));
		mem_copy(ifr.ifr_name, ifaces[i], str_len(ifaces[i]));
		if (sys_ioctl(s, SIOCGIFADDR, &ifr) == 0) {
			struct sockaddr_in *sin = (struct sockaddr_in *)&ifr.u.ifr_addr;
			hw->ip_be = sin->sin_addr.s_addr;
			if (sys_ioctl(s, SIOCGIFNETMASK, &ifr) == 0)
				hw->mask_be = ((struct sockaddr_in *)&ifr.u.ifr_addr)->sin_addr.s_addr;
			if (sys_ioctl(s, SIOCGIFHWADDR, &ifr) == 0)
				mem_copy(hw->mac, ifr.u.ifr_hwaddr.sa_data, 6);
			break;
		}
	}
	sys_close(s);

	{
		struct strbuf sb;
		sb_init(&sb, hw->ip_str, sizeof(hw->ip_str));
		sb_putip(&sb, hw->ip_be);
		sb_init(&sb, hw->mask_str, sizeof(hw->mask_str));
		sb_putip(&sb, hw->mask_be);
		sb_init(&sb, hw->mac_str, sizeof(hw->mac_str));
		for (i = 0; i < 6; i++) {
			if (i) sb_putc(&sb, ':');
			sb_putc(&sb, hex[(hw->mac[i] >> 4) & 0xf]);
			sb_putc(&sb, hex[hw->mac[i] & 0xf]);
		}
	}
}

void hw_get_sd_status(int *ready, uint32_t *total_mb, uint32_t *used_mb,
		      uint32_t *avail_mb, uint32_t *file_cnt)
{
	struct statfs64_arm st;
	*ready = 0; *total_mb = 0; *used_mb = 0; *avail_mb = 0; *file_cnt = 0;

	if (sys_statfs64("/mnt/sd", &st) == 0 && st.f_blocks > 0 && st.f_type != 0x01021994) {
		uint64_t bsz = st.f_bsize;
		*ready = 1;
		*total_mb = (uint32_t)((st.f_blocks * bsz) >> 20);
		*avail_mb = (uint32_t)((st.f_bavail * bsz) >> 20);
		*used_mb = (*total_mb > *avail_mb) ? (*total_mb - *avail_mb) : 0;
	}
}

int hw_init(struct hw_state *hw, struct cam_config *cfg)
{
	int r;

	mem_zero(hw, sizeof(*hw));
	hw->cfg = cfg;
	hw->v4l2_fd = -1;
	hw->h264_fd = -1;
	hw->alsa_fd = -1;
	hw->ircut_fd = -1;
	hw->boot_ms = sys_now_ms();
	hw->irled_active = -1;
	hw->isp_bw_active = -1;

	hw_refresh_netinfo(hw);
	hw_ircut_init(hw);
	r = hw_v4l2_init(hw);
	if (r < 0)
		return r;

	hw_h264_init(hw);
	hw_alsa_init(hw);
	hw_apply_leds(hw);
	hw_apply_nightvision(hw);
	return 0;
}

void hw_close(struct hw_state *hw)
{
	if (hw->v4l2_fd >= 0) {
		int32_t type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		uint32_t i;
		sys_ioctl(hw->v4l2_fd, VIDIOC_STREAMOFF, &type);
		for (i = 0; i < hw->v4l2_nbufs; i++) {
			if (hw->v4l2_maps[i])
				sys_munmap(hw->v4l2_maps[i], hw->v4l2_lens[i]);
		}
		sys_close(hw->v4l2_fd);
		hw->v4l2_fd = -1;
	}
	if (hw->alsa_fd >= 0) {
		sys_close(hw->alsa_fd);
		hw->alsa_fd = -1;
	}
	if (hw->ircut_fd >= 0) {
		hw_ircut_set_raw(hw, 0);
		sys_close(hw->ircut_fd);
		hw->ircut_fd = -1;
	}
}
