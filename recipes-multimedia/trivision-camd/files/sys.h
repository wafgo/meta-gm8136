/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Minimal freestanding Linux ARM EABI runtime (syscalls, string & formatting)
 * with host-build fallback so modules can be unit-tested on x86_64.
 */
#ifndef CAMD_SYS_H
#define CAMD_SYS_H

#ifdef __arm__
typedef unsigned char uint8_t;
typedef signed char int8_t;
typedef unsigned short uint16_t;
typedef short int16_t;
typedef unsigned int uint32_t;
typedef int int32_t;
typedef unsigned long long uint64_t;
typedef long long int64_t;
typedef unsigned int size_t;
typedef int ssize_t;

#define NULL ((void *)0)

/* ARM EABI Linux syscall numbers */
#define __NR_exit		1
#define __NR_read		3
#define __NR_write		4
#define __NR_open		5
#define __NR_close		6
#define __NR_unlink		10
#define __NR_time		13
#define __NR_lseek		19
#define __NR_mkdir		39
#define __NR_ioctl		54
#define __NR_fcntl		55
#define __NR_gettimeofday	78
#define __NR_munmap		91
#define __NR_socketcall		102
#define __NR_sysinfo		116
#define __NR_fsync		118
#define __NR_poll		168
#define __NR_mmap2		192
#define __NR_clock_gettime	263
#define __NR_statfs64		266
#define __NR_socket		281
#define __NR_bind		282
#define __NR_connect		283
#define __NR_listen		284
#define __NR_accept		285
#define __NR_getsockname	286
#define __NR_sendto		290
#define __NR_recvfrom		292
#define __NR_setsockopt		294
#define __NR_getdents64		217

#define O_RDONLY	0
#define O_WRONLY	1
#define O_RDWR		2
#define O_CREAT		0100
#define O_TRUNC		01000
#define O_NONBLOCK	04000
#define O_DIRECTORY	040000
#define F_GETFL		3
#define F_SETFL		4

#define PROT_READ	1
#define PROT_WRITE	2
#define MAP_SHARED	1
#define MAP_PRIVATE	2
#define MAP_ANONYMOUS	0x20

#define AF_INET		2
#define SOCK_STREAM	1
#define SOCK_DGRAM	2
#define SOL_SOCKET	1
#define SO_REUSEADDR	2
#define SO_BROADCAST	6
#define SO_SNDBUF	7
#define IPPROTO_TCP	6
#define TCP_NODELAY	1
#define MSG_NOSIGNAL	0x4000
#define MSG_DONTWAIT	0x40

#define POLLIN		0x0001
#define POLLOUT		0x0004
#define POLLERR		0x0008
#define POLLHUP		0x0010

#define EAGAIN		11
#define EPIPE		32
#define EINTR		4

#define CLOCK_MONOTONIC	1
#define CLOCK_REALTIME	0

struct pollfd {
	int fd;
	short events;
	short revents;
};

struct timespec32 {
	int32_t tv_sec;
	int32_t tv_nsec;
};

struct in_addr {
	uint32_t s_addr;
};

struct sockaddr {
	uint16_t sa_family;
	char sa_data[14];
};

struct sockaddr_in {
	uint16_t sin_family;
	uint16_t sin_port;
	struct in_addr sin_addr;
	uint8_t sin_zero[8];
};

struct statfs64_arm {
	uint32_t f_type;
	uint32_t f_bsize;
	uint64_t f_blocks;
	uint64_t f_bfree;
	uint64_t f_bavail;
	uint64_t f_files;
	uint64_t f_ffree;
	uint32_t f_fsid[2];
	uint32_t f_namelen;
	uint32_t f_frsize;
	uint32_t f_flags;
	uint32_t f_spare[4];
};

struct linux_dirent64 {
	uint64_t d_ino;
	int64_t d_off;
	uint16_t d_reclen;
	uint8_t d_type;
	char d_name[];
};

static inline int32_t sc1(int32_t nr, int32_t a)
{
	register int32_t r7 asm("r7") = nr;
	register int32_t r0 asm("r0") = a;
	asm volatile("swi 0" : "+r"(r0) : "r"(r7) : "memory");
	return r0;
}

static inline int32_t sc2(int32_t nr, int32_t a, int32_t b)
{
	register int32_t r7 asm("r7") = nr;
	register int32_t r0 asm("r0") = a;
	register int32_t r1 asm("r1") = b;
	asm volatile("swi 0" : "+r"(r0) : "r"(r7), "r"(r1) : "memory");
	return r0;
}

static inline int32_t sc3(int32_t nr, int32_t a, int32_t b, int32_t c)
{
	register int32_t r7 asm("r7") = nr;
	register int32_t r0 asm("r0") = a;
	register int32_t r1 asm("r1") = b;
	register int32_t r2 asm("r2") = c;
	asm volatile("swi 0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2) : "memory");
	return r0;
}

static inline int32_t sc5(int32_t nr, int32_t a, int32_t b, int32_t c,
			  int32_t d, int32_t e)
{
	register int32_t r7 asm("r7") = nr;
	register int32_t r0 asm("r0") = a;
	register int32_t r1 asm("r1") = b;
	register int32_t r2 asm("r2") = c;
	register int32_t r3 asm("r3") = d;
	register int32_t r4 asm("r4") = e;
	asm volatile("swi 0"
		     : "+r"(r0)
		     : "r"(r7), "r"(r1), "r"(r2), "r"(r3), "r"(r4)
		     : "memory");
	return r0;
}

static inline int32_t sc6(int32_t nr, int32_t a, int32_t b, int32_t c,
			  int32_t d, int32_t e, int32_t f)
{
	register int32_t r7 asm("r7") = nr;
	register int32_t r0 asm("r0") = a;
	register int32_t r1 asm("r1") = b;
	register int32_t r2 asm("r2") = c;
	register int32_t r3 asm("r3") = d;
	register int32_t r4 asm("r4") = e;
	register int32_t r5 asm("r5") = f;
	asm volatile("swi 0"
		     : "+r"(r0)
		     : "r"(r7), "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5)
		     : "memory");
	return r0;
}

static inline int sys_open(const char *p, int f, int m) { return sc3(__NR_open, (int32_t)p, f, m); }
static inline int sys_close(int fd) { return sc1(__NR_close, fd); }
static inline int sys_mkdir(const char *p, int m) { return sc2(__NR_mkdir, (int32_t)p, m); }
static inline int32_t sys_lseek(int fd, int32_t off, int whence) { return sc3(__NR_lseek, fd, off, whence); }
static inline int sys_fsync(int fd) { return sc1(__NR_fsync, fd); }
static inline ssize_t sys_read(int fd, void *b, size_t n) { return sc3(__NR_read, fd, (int32_t)b, n); }
static inline ssize_t sys_write(int fd, const void *b, size_t n) { return sc3(__NR_write, fd, (int32_t)b, n); }
static inline int sys_ioctl(int fd, uint32_t req, void *arg) { return sc3(__NR_ioctl, fd, (int32_t)req, (int32_t)arg); }
static inline int sys_fcntl(int fd, int cmd, int arg) { return sc3(__NR_fcntl, fd, cmd, arg); }
static inline int sys_poll(struct pollfd *fds, uint32_t nfds, int timeout) { return sc3(__NR_poll, (int32_t)fds, nfds, timeout); }
static inline void *sys_mmap(void *addr, size_t len, int prot, int flags, int fd, uint32_t pgoff)
{
	return (void *)sc6(__NR_mmap2, (int32_t)addr, len, prot, flags, fd, pgoff);
}
static inline int sys_munmap(void *addr, size_t len) { return sc2(__NR_munmap, (int32_t)addr, len); }
static inline int sys_socket(int dom, int type, int proto) { return sc3(__NR_socket, dom, type, proto); }
static inline int sys_bind(int fd, const struct sockaddr *sa, uint32_t len) { return sc3(__NR_bind, fd, (int32_t)sa, len); }
static inline int sys_listen(int fd, int backlog) { return sc2(__NR_listen, fd, backlog); }
static inline int sys_accept(int fd, struct sockaddr *sa, uint32_t *len) { return sc3(__NR_accept, fd, (int32_t)sa, (int32_t)len); }
static inline int sys_getsockname(int fd, struct sockaddr *sa, uint32_t *len) { return sc3(__NR_getsockname, fd, (int32_t)sa, (int32_t)len); }
static inline ssize_t sys_sendto(int fd, const void *b, size_t n, int fl, const struct sockaddr *sa, uint32_t sl)
{
	return sc6(__NR_sendto, fd, (int32_t)b, n, fl, (int32_t)sa, sl);
}
static inline ssize_t sys_recvfrom(int fd, void *b, size_t n, int fl, struct sockaddr *sa, uint32_t *sl)
{
	return sc6(__NR_recvfrom, fd, (int32_t)b, n, fl, (int32_t)sa, (int32_t)sl);
}
static inline int sys_setsockopt(int fd, int lvl, int opt, const void *val, uint32_t len)
{
	return sc5(__NR_setsockopt, fd, lvl, opt, (int32_t)val, len);
}
static inline int sys_statfs64(const char *p, struct statfs64_arm *st)
{
	return sc3(__NR_statfs64, (int32_t)p, sizeof(*st), (int32_t)st);
}
static inline int sys_getdents64(int fd, void *buf, uint32_t cnt)
{
	return sc3(__NR_getdents64, fd, (int32_t)buf, cnt);
}

static inline uint64_t sys_now_ms(void)
{
	struct timespec32 ts;
	sc2(__NR_clock_gettime, CLOCK_MONOTONIC, (int32_t)&ts);
	return (uint64_t)(uint32_t)ts.tv_sec * 1000ULL + (uint32_t)ts.tv_nsec / 1000000U;
}

static inline uint32_t sys_epoch_sec(void)
{
	struct timespec32 ts;
	sc2(__NR_clock_gettime, CLOCK_REALTIME, (int32_t)&ts);
	return (uint32_t)ts.tv_sec;
}

static inline uint16_t htons(uint16_t x) { return (uint16_t)((x >> 8) | (x << 8)); }
static inline uint16_t ntohs(uint16_t x) { return htons(x); }
static inline uint32_t htonl(uint32_t x)
{
	return ((x & 0xff) << 24) | ((x & 0xff00) << 8) |
	       ((x >> 8) & 0xff00) | ((x >> 24) & 0xff);
}
static inline uint32_t ntohl(uint32_t x) { return htonl(x); }

#else
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#endif

static inline void mem_zero(void *p, size_t n)
{
	uint8_t *b = (uint8_t *)p;
	while (n--) *b++ = 0;
}

static inline void mem_copy(void *dst, const void *src, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;
	while (n--) *d++ = *s++;
}

static inline int mem_cmp(const void *a, const void *b, size_t n)
{
	const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
	while (n--) {
		if (*x != *y) return (int)*x - (int)*y;
		x++; y++;
	}
	return 0;
}

static inline size_t str_len(const char *s)
{
	size_t n = 0;
	while (s[n]) n++;
	return n;
}

static inline int str_cmp(const char *a, const char *b)
{
	while (*a && *a == *b) { a++; b++; }
	return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

static inline int str_ncmp(const char *a, const char *b, size_t n)
{
	while (n && *a && *a == *b) { a++; b++; n--; }
	return n ? ((int)(uint8_t)*a - (int)(uint8_t)*b) : 0;
}

static inline int str_ncasecmp(const char *a, const char *b, size_t n)
{
	while (n && *a && *b) {
		char ca = (*a >= 'A' && *a <= 'Z') ? (*a + 32) : *a;
		char cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b;
		if (ca != cb) return ca - cb;
		a++; b++; n--;
	}
	if (!n) return 0;
	return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

static inline const char *str_find(const char *hay, const char *needle)
{
	size_t nl = str_len(needle);
	if (!nl) return hay;
	for (; *hay; hay++) {
		if (*hay == *needle && str_ncmp(hay, needle, nl) == 0)
			return hay;
	}
	return NULL;
}

static inline const char *str_find_ci(const char *hay, const char *needle)
{
	size_t nl = str_len(needle);
	if (!nl) return hay;
	for (; *hay; hay++) {
		if (str_ncasecmp(hay, needle, nl) == 0)
			return hay;
	}
	return NULL;
}

static inline uint32_t str_to_u32(const char *s)
{
	uint32_t v = 0;
	while (*s == ' ' || *s == '\t') s++;
	while (*s >= '0' && *s <= '9') v = v * 10 + (uint32_t)(*s++ - '0');
	return v;
}

static inline int32_t str_to_i32(const char *s)
{
	int neg = 0;
	while (*s == ' ' || *s == '\t') s++;
	if (*s == '-') { neg = 1; s++; }
	int32_t v = (int32_t)str_to_u32(s);
	return neg ? -v : v;
}

/* Tiny append buffer helpers */
struct strbuf {
	char *buf;
	size_t cap;
	size_t len;
};

static inline void sb_init(struct strbuf *sb, char *buf, size_t cap)
{
	sb->buf = buf;
	sb->cap = cap;
	sb->len = 0;
	if (cap) buf[0] = 0;
}

static inline void sb_putc(struct strbuf *sb, char c)
{
	if (sb->len + 1 < sb->cap) {
		sb->buf[sb->len++] = c;
		sb->buf[sb->len] = 0;
	}
}

static inline void sb_puts(struct strbuf *sb, const char *s)
{
	while (*s && sb->len + 1 < sb->cap)
		sb->buf[sb->len++] = *s++;
	if (sb->cap)
		sb->buf[sb->len] = 0;
}

static inline void sb_putu(struct strbuf *sb, uint32_t v)
{
	char tmp[16];
	int i = 0;
	if (!v) { sb_putc(sb, '0'); return; }
	while (v) { tmp[i++] = (char)('0' + (v % 10)); v /= 10; }
	while (i--) sb_putc(sb, tmp[i]);
}

static inline void sb_putu2(struct strbuf *sb, uint32_t v)
{
	sb_putc(sb, (char)('0' + (v / 10) % 10));
	sb_putc(sb, (char)('0' + (v % 10)));
}

static inline void sb_puti(struct strbuf *sb, int32_t v)
{
	if (v < 0) { sb_putc(sb, '-'); sb_putu(sb, (uint32_t)(-v)); }
	else sb_putu(sb, (uint32_t)v);
}

static inline void sb_putip(struct strbuf *sb, uint32_t ip_be)
{
	const uint8_t *b = (const uint8_t *)&ip_be;
	sb_putu(sb, b[0]); sb_putc(sb, '.');
	sb_putu(sb, b[1]); sb_putc(sb, '.');
	sb_putu(sb, b[2]); sb_putc(sb, '.');
	sb_putu(sb, b[3]);
}

#ifdef __arm__
static inline void log_str(const char *s)
{
	sys_write(1, s, str_len(s));
}
static inline void log_u32(uint32_t v)
{
	char b[16];
	struct strbuf sb;
	sb_init(&sb, b, sizeof(b));
	sb_putu(&sb, v);
	log_str(b);
}
#else
static inline void log_str(const char *s) { fputs(s, stdout); }
static inline void log_u32(uint32_t v) { printf("%u", v); }
#endif

#endif /* CAMD_SYS_H */
