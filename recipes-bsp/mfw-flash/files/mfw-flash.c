/*
 * Safe MFW/MEF SPI-NOR firmware flasher for Grain Media GM8136S.
 * Writes exclusively inside the "firmware" MTD partition (0x020000..0xfe0000),
 * leaving MyBoot (0x000000..0x020000) and param/config (0xfe0000..0x1000000)
 * untouched.
 */
#include <errno.h>
#include <fcntl.h>
#include <mtd/mtd-user.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define MFW_MAGIC_LE		0x7f57464dU
#define MEF_MAGIC_LE		0x7f46454dU
#define FW_PART_BASE		0x00020000U
#define FW_PART_LIMIT		0x00fe0000U
#define FW_PART_MAX_SIZE	(FW_PART_LIMIT - FW_PART_BASE)

static uint32_t crc_tab[256];

static void crc32_init(void)
{
	uint32_t i, j, c;

	for (i = 0; i < 256; i++) {
		c = i;
		for (j = 0; j < 8; j++)
			c = (c & 1U) ? (0xedb88320U ^ (c >> 1)) : (c >> 1);
		crc_tab[i] = c;
	}
}

static uint32_t crc32_buf_zero(const uint8_t *buf, size_t len, size_t zero_off)
{
	uint32_t crc = 0xffffffffU;
	size_t i;

	for (i = 0; i < len; i++) {
		uint8_t b = (i >= zero_off && i < zero_off + 4) ? 0 : buf[i];
		crc = crc_tab[(crc ^ b) & 0xffU] ^ (crc >> 8);
	}
	return ~crc;
}

static uint32_t rd32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd16(const uint8_t *p)
{
	return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8));
}

static int parse_and_verify(const uint8_t *buf, size_t len,
			    const uint8_t **mef_out, size_t *mef_len_out,
			    uint32_t *flash_off_out, uint32_t *mef_crc_out)
{
	uint32_t magic;

	if (len < 0x40) {
		fprintf(stderr, "error: file too small (%zu bytes)\n", len);
		return -1;
	}

	magic = rd32(buf);
	if (magic == MFW_MAGIC_LE) {
		uint32_t sec_off = rd32(buf + 0x30);
		uint16_t sec_esz = rd16(buf + 0x34);
		uint16_t nsec = rd16(buf + 0x36);
		uint32_t total = rd32(buf + 0x38);
		uint32_t stored = rd32(buf + 0x3c);
		uint32_t calc;
		uint32_t flash_off, file_off, wlen;

		if (total != len) {
			fprintf(stderr, "error: MFW size mismatch (hdr=%u file=%zu)\n", total, len);
			return -1;
		}
		calc = crc32_buf_zero(buf, len, 0x3c);
		if (stored != 0 && calc != stored) {
			fprintf(stderr, "error: MFW CRC32 mismatch (hdr=0x%08x calc=0x%08x)\n",
				stored, calc);
			return -1;
		}
		if (nsec != 1 || sec_esz < 32 || sec_off + sec_esz > len) {
			fprintf(stderr, "error: unsupported MFW section table (nsec=%u esz=%u)\n",
				nsec, sec_esz);
			return -1;
		}
		flash_off = rd32(buf + sec_off + 16);
		file_off = rd32(buf + sec_off + 20);
		wlen = rd32(buf + sec_off + 24);
		if (file_off + wlen > len) {
			fprintf(stderr, "error: MFW section out of bounds\n");
			return -1;
		}
		printf("MFW valid: %zu bytes, crc32=0x%08x, flash_off=0x%08x, payload=%u bytes\n",
		       len, calc, flash_off, wlen);
		if (flash_off < FW_PART_BASE || flash_off + wlen > FW_PART_LIMIT) {
			fprintf(stderr, "error: refusing write outside firmware partition (0x%08x..0x%08x)\n",
				flash_off, flash_off + wlen);
			return -1;
		}
		return parse_and_verify(buf + file_off, wlen, mef_out, mef_len_out,
					flash_off_out, mef_crc_out);
	}

	if (magic == MEF_MAGIC_LE) {
		uint32_t total = rd32(buf + 0x38);
		uint32_t stored = rd32(buf + 0x3c);
		uint32_t calc;

		if (total != len) {
			fprintf(stderr, "error: MEF size mismatch (hdr=%u actual=%zu)\n", total, len);
			return -1;
		}
		if (len > FW_PART_MAX_SIZE) {
			fprintf(stderr, "error: MEF (%zu) exceeds firmware partition (%u)\n",
				len, FW_PART_MAX_SIZE);
			return -1;
		}
		calc = crc32_buf_zero(buf, len, 0x3c);
		if (stored != 0 && calc != stored) {
			fprintf(stderr, "error: MEF CRC32 mismatch (hdr=0x%08x calc=0x%08x)\n",
				stored, calc);
			return -1;
		}
		printf("MEF valid: %zu bytes, crc32=0x%08x\n", len, calc);
		*mef_out = buf;
		*mef_len_out = len;
		*flash_off_out = FW_PART_BASE;
		*mef_crc_out = calc;
		return 0;
	}

	fprintf(stderr, "error: unknown image magic 0x%08x (expected MFW or MEF)\n", magic);
	return -1;
}

static int find_firmware_mtd(char *devpath, size_t sz)
{
	FILE *f = fopen("/proc/mtd", "r");
	char line[256];

	if (!f)
		return -1;
	while (fgets(line, sizeof(line), f)) {
		unsigned int idx;
		if (strstr(line, "\"firmware\"") && sscanf(line, "mtd%u:", &idx) == 1) {
			snprintf(devpath, sz, "/dev/mtd%u", idx);
			fclose(f);
			return 0;
		}
	}
	fclose(f);
	return -1;
}

int main(int argc, char **argv)
{
	int verify_only = 0;
	const char *path = NULL;
	const char *mtd_override = NULL;
	struct stat st;
	uint8_t *file_buf = NULL, *rb_buf = NULL;
	const uint8_t *mef = NULL;
	size_t mef_len = 0, done = 0;
	uint32_t flash_off = 0, mef_crc = 0, rb_crc;
	char mtd_path[64];
	struct mtd_info_user info;
	int i, fd, mfd = -1, rc = 1;

	crc32_init();

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--verify") == 0)
			verify_only = 1;
		else if (strcmp(argv[i], "--mtd") == 0 && i + 1 < argc)
			mtd_override = argv[++i];
		else
			path = argv[i];
	}
	if (!path) {
		fprintf(stderr, "Usage: %s [--verify] [--mtd /dev/mtd1] <image.mfw|image.mef>\n", argv[0]);
		return 2;
	}

	fd = open(path, O_RDONLY);
	if (fd < 0 || fstat(fd, &st) < 0 || st.st_size <= 0) {
		perror("open image");
		if (fd >= 0) close(fd);
		return 1;
	}
	file_buf = malloc((size_t)st.st_size);
	if (!file_buf) {
		fprintf(stderr, "error: out of memory (%ld bytes)\n", (long)st.st_size);
		close(fd);
		return 1;
	}
	while (done < (size_t)st.st_size) {
		ssize_t n = read(fd, file_buf + done, (size_t)st.st_size - done);
		if (n <= 0) {
			perror("read image");
			goto out;
		}
		done += (size_t)n;
	}
	close(fd);
	fd = -1;

	if (parse_and_verify(file_buf, (size_t)st.st_size, &mef, &mef_len,
			     &flash_off, &mef_crc) < 0)
		goto out;

	if (verify_only) {
		printf("VERIFY OK (no flash touched)\n");
		rc = 0;
		goto out;
	}

	if (mtd_override) {
		snprintf(mtd_path, sizeof(mtd_path), "%s", mtd_override);
	} else if (find_firmware_mtd(mtd_path, sizeof(mtd_path)) < 0) {
		fprintf(stderr, "error: could not find \"firmware\" partition in /proc/mtd\n");
		goto out;
	}

	mfd = open(mtd_path, O_RDWR);
	if (mfd < 0) {
		fprintf(stderr, "error: open %s failed: %s\n", mtd_path, strerror(errno));
		goto out;
	}
	if (ioctl(mfd, MEMGETINFO, &info) < 0) {
		perror("MEMGETINFO");
		goto out;
	}
	if (mef_len > info.size || info.erasesize == 0) {
		fprintf(stderr, "error: image (%zu) > MTD size (%u)\n", mef_len, info.size);
		goto out;
	}

	printf("Flashing %zu bytes to %s (erasesize=%u)...\n", mef_len, mtd_path, info.erasesize);
	for (done = 0; done < mef_len; done += info.erasesize) {
		struct erase_info_user ei;
		size_t chunk = (mef_len - done > info.erasesize) ? info.erasesize : (mef_len - done);
		size_t woff = 0;

		ei.start = (uint32_t)done;
		ei.length = info.erasesize;
		if (ioctl(mfd, MEMERASE, &ei) < 0) {
			fprintf(stderr, "\nerror: MEMERASE at 0x%zx: %s\n", done, strerror(errno));
			goto out;
		}
		if (lseek(mfd, (off_t)done, SEEK_SET) < 0) {
			perror("lseek");
			goto out;
		}
		while (woff < chunk) {
			ssize_t n = write(mfd, mef + done + woff, chunk - woff);
			if (n <= 0) {
				fprintf(stderr, "\nerror: write at 0x%zx: %s\n", done + woff, strerror(errno));
				goto out;
			}
			woff += (size_t)n;
		}
		printf("\r  %zu / %zu KB (%zu%%)", (done + chunk) >> 10, mef_len >> 10,
		       ((done + chunk) * 100) / mef_len);
		fflush(stdout);
	}
	printf("\nVerifying readback...\n");

	rb_buf = malloc(mef_len);
	if (!rb_buf) {
		fprintf(stderr, "error: out of memory for verify\n");
		goto out;
	}
	if (lseek(mfd, 0, SEEK_SET) < 0) {
		perror("lseek verify");
		goto out;
	}
	done = 0;
	while (done < mef_len) {
		ssize_t n = read(mfd, rb_buf + done, mef_len - done);
		if (n <= 0) {
			perror("read verify");
			goto out;
		}
		done += (size_t)n;
	}
	rb_crc = crc32_buf_zero(rb_buf, mef_len, 0x3c);
	if (rb_crc != mef_crc || memcmp(rb_buf, mef, mef_len) != 0) {
		fprintf(stderr, "error: READBACK MISMATCH (expected crc=0x%08x got=0x%08x)\n",
			mef_crc, rb_crc);
		goto out;
	}

	printf("FLASH & VERIFY OK (crc32=0x%08x). Safe to reboot.\n", rb_crc);
	rc = 0;

out:
	if (mfd >= 0) close(mfd);
	if (fd >= 0) close(fd);
	free(rb_buf);
	free(file_buf);
	return rc;
}
