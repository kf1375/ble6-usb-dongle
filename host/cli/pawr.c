// SPDX-License-Identifier: GPL-2.0-or-later
/* One foreground PA socket per process. Only libc and Linux sockets. */
#include <ctype.h>
#include <errno.h>
#include <linux/types.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <stddef.h>

typedef struct {
	uint8_t b[6];
} bdaddr_t;
#ifdef USE_KERNEL_PA
#include "pa.h"
#else
#include "pa-abi.h"
#endif
#define BTPROTO_PA 9
#define BT_PA_PARAMS 23
#define BT_PA_ADV_DATA 24
#define PUBLIC 1
#define RANDOM 2
_Static_assert(sizeof(struct sockaddr_pa) == 10 &&
		       sizeof(struct bt_pa_params) == 20,
	       "unexpected PA ABI");

static const char help[] =
	"pawr enable | list\n"
	"pawr -i hciN power on|off\n"
	"pawr -i hciN|ADDRESS [-r] capabilities\n"
	"pawr -i LOCAL [-r] [-d MIN_MS[:MAX_MS]] start SID INTERVAL COUNT SUBINTERVAL DELAY SPACING SLOTS [AD_HEX]\n"
	"pawr -i LOCAL [-r] [-d MIN_MS[:MAX_MS]] advertise SID INTERVAL HEX [AD_HEX]\n"
	"pawr -i LOCAL [-r] sync ADDRESS public|random SID SUB|plain direct|past [SLOT REPLY_HEX]\n"
	"LOCAL defaults to hci0. -r selects a random local address. Timing is in HCI ticks.\n"
	"Live commands: data SUB FIRST SLOTS HEX | transfer ADDRESS public|random | send HEX\n"
	"               reply EVENT REQUEST_SUB RESPONSE_SUB SLOT HEX | status | stats [SUB SLOT] | stop\n"
	"Use - for empty hex. EOF detaches input. Ctrl+C or SIGTERM closes the session.";

static volatile sig_atomic_t stopping;
static void stop(int sig)
{
	(void)sig;
	stopping = 1;
}

static void fail(const char *what)
{
	perror(what);
	exit(1);
}

static void usage(void)
{
	fprintf(stderr, "%s\n", help);
	exit(2);
}

static int number(const char *s, int max)
{
	char *end;
	if (!s || !isdigit((unsigned char)*s))
		return -1;
	errno = 0;
	unsigned long n = strtoul(s, &end, 10);
	return errno || *end || n > (unsigned)max ? -1 : (int)n;
}

static int hex(const char *s, uint8_t *out, size_t cap)
{
	if (!strcmp(s, "-"))
		return 0;
	size_t n = strlen(s);
	if (!n || n % 2 || n > cap * 2)
		return -1;
	for (size_t i = 0; i < n; i += 2) {
		if (!isxdigit((unsigned char)s[i]) ||
		    !isxdigit((unsigned char)s[i + 1]))
			return -1;
		out[i / 2] = strtoul((char[]){ s[i], s[i + 1], 0 }, NULL, 16);
	}
	return n / 2;
}

static int address(struct sockaddr_pa *sa, const char *s, const char *type)
{
	int kind = !strcmp(type, "public") ? PUBLIC :
		   !strcmp(type, "random") ? RANDOM :
					     0;
	if (!kind || strlen(s) != 17)
		return -1;
	*sa = (struct sockaddr_pa){ .pa_family = AF_BLUETOOTH,
				    .pa_bdaddr_type = kind };
	for (int i = 0; i < 6; i++) {
		if (i)
			s += 3;
		if ((i < 5 && s[2] != ':') ||
		    hex((char[]){ s[0], s[1], 0 }, &sa->pa_bdaddr.b[5 - i],
			1) != 1)
			return -1;
	}
	return memcmp(sa->pa_bdaddr.b, (uint8_t[6]){ 0 }, 6) ? 0 : -1;
}

static unsigned le16(const uint8_t *p)
{
	return p[0] | p[1] << 8;
}

static int64_t now_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* Linux HCI control channel. Filter asynchronous MGMT events by index/opcode. */
enum {
	READ_INDEX_LIST = 3,
	READ_INFO = 4,
	SET_POWERED = 5,
	SET_LE = 13,
	SET_EXP_FEATURE = 0x4a
};
static int mgmt(unsigned index, unsigned op, const uint8_t *data, size_t len,
		uint8_t *out, size_t cap)
{
	struct {
		sa_family_t family;
		uint16_t device, channel;
	} ctl = { AF_BLUETOOTH, 0xffff, 3 };
	uint8_t command[23] = { op, op >> 8, index, index >> 8, len, len >> 8 },
		buf[4096];
	int fd = socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, 1);
	if (fd < 0)
		fail("MGMT socket");
	if (bind(fd, (void *)&ctl, sizeof ctl))
		fail("MGMT bind (CAP_NET_ADMIN required)");
	if (len > sizeof(command) - 6)
		usage();
	if (len)
		memcpy(command + 6, data, len);
	if (write(fd, command, len + 6) != (ssize_t)len + 6)
		fail("MGMT write");
	int64_t until = now_ms() + 10000;
	for (;;) {
		struct pollfd watch = { fd, POLLIN, 0 };
		int wait = until - now_ms();
		int ready = wait > 0 ? poll(&watch, 1, wait) : 0;
		if (ready < 0)
			fail("MGMT poll");
		if (!ready) {
			errno = ETIMEDOUT;
			fail("MGMT");
		}
		ssize_t n = recv(fd, buf, sizeof buf, MSG_DONTWAIT);
		if (n < 0)
			fail("MGMT read");
		if (n < 9 || le16(buf + 2) != index || le16(buf + 6) != op ||
		    (le16(buf) != 1 && le16(buf) != 2))
			continue;
		if (buf[8]) {
			fprintf(stderr,
				"MGMT op=0x%04x index=%u status=0x%02x\n", op,
				index, buf[8]);
			exit(1);
		}
		if (le16(buf + 4) != n - 6 || (size_t)n - 9 > cap) {
			errno = EPROTO;
			fail("MGMT reply");
		}
		if (out)
			memcpy(out, buf + 9, n - 9);
		close(fd);
		return n - 9;
	}
}

static void enable(void)
{
	/* 8268b0a5-0073-4844-8342-88faa9d82204 in MGMT byte order */
	uint8_t feature[] = { 4,    0x22, 0xd8, 0xa9, 0xfa, 0x88,
			      0x42, 0x83, 0x44, 0x48, 0x73, 0,
			      0xa5, 0xb0, 0x68, 0x82, 1 };
	uint8_t reply[20];
	if (mgmt(0xffff, SET_EXP_FEATURE, feature, sizeof feature, reply,
		 sizeof reply) != 20 ||
	    memcmp(feature, reply, 16) || !(reply[16] & 1)) {
		errno = EPROTO;
		fail("PA feature");
	}
	puts("PA socket enabled");
}

static unsigned info(unsigned id, bdaddr_t *addr, bool show)
{
	uint8_t b[512];
	if (mgmt(id, READ_INFO, NULL, 0, b, sizeof b) < 17) {
		errno = EPROTO;
		fail("adapter info");
	}
	unsigned flags = le16(b + 13);
	memcpy(addr, b, 6);
	if (show)
		printf("hci%u %02X:%02X:%02X:%02X:%02X:%02X powered=%u le=%u\n",
		       id, b[5], b[4], b[3], b[2], b[1], b[0], flags & 1,
		       (flags >> 9) & 1);
	return flags;
}

static void list(void)
{
	uint8_t b[4096];
	bdaddr_t addr;
	int n = mgmt(0xffff, READ_INDEX_LIST, NULL, 0, b, sizeof b);
	if (n < 2 || n != 2 + 2 * (int)le16(b)) {
		errno = EPROTO;
		fail("adapter list");
	}
	for (int i = 2; i < n; i += 2)
		info(le16(b + i), &addr, true);
}

static void power(int id, bool on)
{
	bdaddr_t addr;
	uint8_t val = on;
	unsigned flags = info(id, &addr, false);
	if (on && !(flags & 512))
		mgmt(id, SET_LE, &val, 1, NULL, 4);
	if ((flags & 1) != on)
		mgmt(id, SET_POWERED, &val, 1, NULL, 4);
	printf("hci%d powered %s\n", id, on ? "on" : "off");
}

struct sample {
	unsigned complete, incomplete;
	int power, rssi;
	int64_t last, gap;
};
struct frame {
	uint8_t b[254];
	int len;
};
struct session {
	int fd, count, slots, sub, auto_slot;
	bool rx, plain, synced, seen;
	unsigned event, gaps, errors, queued, sent, missed, requests;
	struct frame data[128], automatic;
	uint8_t pending[128];
	unsigned head, used;
	struct sample total, slot[128][256];
};
static struct session session;
static void observe(struct sample *r, const uint8_t *radio, unsigned status)
{
	int64_t t = now_ms();
	if (status)
		r->incomplete++;
	else
		r->complete++;
	if (r->last)
		r->gap = t - r->last;
	r->last = t;
	r->power = (int8_t)radio[0];
	r->rssi = (int8_t)radio[1];
}

static void stats(struct session *s, struct sample *r)
{
	printf("stats ");
	if (r == &s->total)
		printf("requests=%u queued=%u errors=%u tx=%u skipped=%u gaps=%u ",
		       s->requests, s->queued, s->errors, s->sent, s->missed,
		       s->gaps);
	printf("complete=%u incomplete=%u", r->complete, r->incomplete);
	if (r->last && r->power != 127)
		printf(" tx_power=%d", r->power);
	if (r->last && r->rssi != 127)
		printf(" rssi=%d", r->rssi);
	if (r->complete + r->incomplete > 1)
		printf(" gap_ms=%lld", (long long)r->gap);
	putchar('\n');
}

static int transmit(struct session *s, const uint8_t *b, int n)
{
	ssize_t ret;
	do
		ret = send(s->fd, b, n, MSG_NOSIGNAL | MSG_DONTWAIT);
	while (ret < 0 && errno == EINTR);
	if (ret == n) {
		s->queued++;
		return 0;
	}
	return ret < 0 ? -errno : -EIO;
}

static int respond(struct session *s, unsigned event, int req, int sub,
		   int slot, const uint8_t *bytes, int n)
{
	if (!s->rx || s->plain || !s->seen || req != s->sub || sub < 0 ||
	    sub > 127 || slot < 0 || slot > 255 || n < 0 || n > 247)
		return -EINVAL;
	if (event != s->event)
		return -ESTALE;
	uint8_t b[253] = { event, event >> 8, req, sub, slot, n };
	memcpy(b + 6, bytes, n);
	int err = transmit(s, b, n + 6);
	if (!err)
		printf("reply queued event=%u subevent=%d slot=%d\n", event,
		       sub, slot);
	return err;
}
/* Only advertiser requests can wait for writability. Keep their order and
 * look up the latest cached frame on retry. Never defer a responder write. */
static int flush(struct session *s)
{
	while (s->used) {
		struct frame *f = &s->data[s->pending[s->head]];
		int err = transmit(s, f->b, f->len);
		if (err == -EAGAIN)
			return 0;
		if (err)
			return err;
		s->head = (s->head + 1) % s->count;
		s->used--;
	}
	return 0;
}

static void dump(const uint8_t *b, int n)
{
	for (int i = 0; i < n; i++)
		printf("%02x", b[i]);
	putchar('\n');
}

static int receive_packet(struct session *s, const uint8_t *p, int n)
{
	if (n < 1)
		return -EPROTO;
	switch (p[0]) {
	case BT_PA_SUBEVENT_DATA_REQ:
		if (n != 3 || s->rx || p[1] >= s->count || p[2] > s->count)
			return -EPROTO;
		s->requests++;
		for (int i = 0; i < p[2]; i++) {
			int idx = (p[1] + i) % s->count;
			if (!s->data[idx].len)
				continue;
			unsigned j = 0;
			while (j < s->used &&
			       s->pending[(s->head + j) % s->count] != idx)
				j++;
			if (j == s->used) {
				s->pending[(s->head + j) % s->count] = idx;
				s->used++;
			}
		}
		return flush(s);
	case BT_PA_RESPONSE_REPORT: {
		if (n < 4 || s->rx || p[1] >= s->count)
			return -EPROTO;
		int sub = p[1], count = p[3];
		if (p[2])
			s->missed++;
		else
			s->sent++;
		printf("transmit subevent=%d status=%u responses=%d\n", sub,
		       p[2], count);
		p += 4;
		n -= 4;
		for (int i = 0; i < count; i++) {
			if (n < 6 || p[5] > n - 6)
				return -EPROTO;
			observe(&s->total, p, p[4]);
			observe(&s->slot[sub][p[3]], p, p[4]);
			printf("response subevent=%d slot=%u status=%u data=",
			       sub, p[3], p[4]);
			dump(p + 6, p[5]);
			n -= 6 + p[5];
			p += 6 + p[5];
		}
		return n ? -EPROTO : 0;
	}
	case BT_PA_LISTENING:
		if (!s->rx || n != 1)
			return -EPROTO;
		puts("listening");
		return 0;
	case BT_PA_SYNCED:
		if (!s->rx || n != 3)
			return -EPROTO;
		s->synced = true;
		printf("synchronized handle=%u\n", le16(p + 1));
		return 0;
	case BT_PA_PERIODIC_REPORT:
		if (!s->rx || !s->plain || n < 6 || p[5] != n - 6)
			return -EPROTO;
		observe(&s->total, p + 1, p[4]);
		printf("periodic status=%u data=", p[4]);
		dump(p + 6, p[5]);
		return 0;
	case BT_PA_REPORT: {
		if (!s->rx || s->plain || n < 9 || p[8] != n - 9 ||
		    p[6] != s->sub)
			return -EPROTO;
		unsigned event = le16(p + 4);
		uint16_t delta = event - s->event;
		if (s->seen && delta > 1 && delta < 0x8000)
			s->gaps += delta - 1;
		bool fresh = !s->seen || delta;
		s->seen = true;
		s->event = event;
		observe(&s->total, p + 1, p[7]);
		if (s->auto_slot >= 0 && fresh && !p[7]) {
			int err = respond(s, event, s->sub, s->sub,
					  s->auto_slot, s->automatic.b,
					  s->automatic.len);
			if (err) {
				s->errors++;
				fprintf(stderr, "reply event=%u: %s\n", event,
					strerror(-err));
			}
		}
		printf("report event=%u subevent=%u status=%u data=", event,
		       p[6], p[7]);
		dump(p + 9, p[8]);
		return 0;
	}
	case BT_PA_SEND_ERROR:
		if (n != 2)
			return -EPROTO;
		s->errors++;
		fprintf(stderr, "send error=%u\n", p[1]);
		return 0;
	default:
		return -EPROTO;
	}
}

static int command(struct session *s, char *line)
{
	char *a[7];
	int n = 0;
	for (char *t = strtok(line, " \r\t"); t; t = strtok(NULL, " \r\t")) {
		if (n == 7)
			return -EINVAL;
		a[n++] = t;
	}
	if (!n)
		return 0;
	if (n == 1 && !strcmp(a[0], "stop")) {
		stopping = 1;
		return 0;
	}
	if (n == 1 && !strcmp(a[0], "status")) {
		puts(!s->rx    ? "advertising" :
		     s->synced ? "synchronized" :
				 "synchronizing");
		return 0;
	}
	if (n == 1 && !strcmp(a[0], "stats")) {
		stats(s, &s->total);
		return 0;
	}
	if (n == 3 && !strcmp(a[0], "stats") && s->count) {
		int sub = number(a[1], s->count - 1),
		    slot = number(a[2], s->slots - 1);
		if (sub < 0 || slot < 0)
			return -EINVAL;
		stats(s, &s->slot[sub][slot]);
		return 0;
	}
	if (n == 5 && !strcmp(a[0], "data") && s->count) {
		int sub = number(a[1], s->count - 1), first = number(a[2], 255),
		    count = number(a[3], 255);
		struct frame f = { .b = { 1, sub, first, count } };
		int len = hex(a[4], f.b + 5, 249);
		if (sub < 0 || first < 0 || count < 0 ||
		    first + count > s->slots || len < 0)
			return -EINVAL;
		f.b[4] = len;
		f.len = len + 5;
		s->data[sub] = f;
		printf("cached subevent=%d bytes=%d\n", sub, len);
		return 0;
	}
	if (n == 3 && !strcmp(a[0], "transfer") && !s->rx) {
		struct sockaddr_pa peer;
		if (address(&peer, a[1], a[2]))
			return -EINVAL;
		if (setsockopt(s->fd, SOL_BLUETOOTH, BT_PA_TRANSFER, &peer,
			       sizeof peer))
			return -errno;
		puts("transfer queued");
		return 0;
	}
	uint8_t bytes[252];
	if (n == 2 && !strcmp(a[0], "send") && !s->rx && s->plain) {
		int len = hex(a[1], bytes, sizeof bytes);
		return len < 0 ? -EINVAL : transmit(s, bytes, len);
	}
	if (n == 6 && !strcmp(a[0], "reply")) {
		int event = number(a[1], 65535), len = hex(a[5], bytes, 247);
		if (event < 0)
			return -EINVAL;
		return respond(s, event, number(a[2], 127), number(a[3], 127),
			       number(a[4], 255), bytes, len);
	}
	return -EINVAL;
}

static int run(struct session *s)
{
	int input = STDIN_FILENO;
	char line[1024];
	size_t used = 0;
	bool bad = false;
	while (!stopping) {
		struct pollfd fds[] = { { s->fd,
					  (s->plain && !s->rx ? 0 : POLLIN) |
						  (s->used ? POLLOUT : 0),
					  0 },
					{ input, POLLIN, 0 } };
		int ready = poll(fds, 2, 500);
		if (ready < 0 && errno == EINTR)
			continue;
		if (ready < 0)
			return -errno;
		if (fds[0].revents & POLLIN) {
			uint8_t b[512];
			ssize_t n = recv(s->fd, b, sizeof b, MSG_DONTWAIT);
			if (n < 0 && (errno == EAGAIN || errno == EINTR))
				continue;
			if (n <= 0)
				return n ? -errno : -ENOLINK;
			int err = receive_packet(s, b, n);
			if (err)
				return err;
		} else if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
			int err = 0;
			socklen_t size = sizeof err;
			if (getsockopt(s->fd, SOL_SOCKET, SO_ERROR, &err,
				       &size))
				return -errno;
			return err ? -err : -ENOLINK;
		}
		if (fds[0].revents & POLLOUT) {
			int err = flush(s);
			if (err)
				return err;
		}
		if (fds[1].revents) {
			char chunk[1024];
			ssize_t n = read(input, chunk, sizeof chunk);
			if (n < 0 && (errno == EINTR || errno == EAGAIN))
				continue;
			if (n < 0)
				return -errno;
			if (!n)
				input = -1;
			for (ssize_t i = 0; i < n || (!n && used); i++) {
				char c = n ? chunk[i] : '\n';
				if (c != '\n') {
					if (!c || used == sizeof line - 1)
						return -EINVAL;
					line[used++] = c;
					continue;
				}
				line[used] = 0;
				used = 0;
				int err = command(s, line);
				if (err) {
					fprintf(stderr, "command: %s\n",
						strerror(-err));
					bad = true;
				}
				if (stopping)
					break;
			}
		}
	}
	return bad || s->errors ? -EIO : 0;
}

static void interval(struct bt_pa_params *p, char *arg)
{
	char *sep = strchr(arg, ':');
	if (sep)
		*sep++ = 0;
	int min = number(arg, 10485000),
	    max = sep ? number(sep, 10485000) : min;
	if (min < 20 || min > max)
		usage();
	p->version = 2;
	p->adv_min_interval = min * 8 / 5;
	p->adv_max_interval = max * 8 / 5;
}

static int timing(struct bt_pa_params *p, char **a)
{
	int period = number(a[0], 65535), count = number(a[1], 128),
	    step = number(a[2], 255);
	int delay = number(a[3], 254), spacing = number(a[4], 255),
	    slots = number(a[5], 255);
	if (period < 6 || count < 1 || step < 0 || delay < 1 || spacing < 0 ||
	    slots < 1)
		return -1;
	if (count > 1 && (step < 6 || count * step > period))
		return -1;
	int window = count == 1 ? period : step;
	if (delay >= window ||
	    (slots > 1 &&
	     (spacing < 2 || slots * spacing > 10 * (window - delay))))
		return -1;
	p->min_interval = p->max_interval = period;
	p->num_subevents = count;
	p->subevent_interval = step;
	p->response_slot_delay = delay;
	p->response_slot_spacing = spacing;
	p->num_response_slots = slots;
	return 0;
}

int main(int argc, char **argv)
{
	struct session *s = &session;
	struct sockaddr_pa local = { .pa_family = AF_BLUETOOTH,
				     .pa_bdaddr_type = PUBLIC },
			   peer = local;
	struct bt_pa_params params = { .version = 1 };
	const char *dev = "hci0";
	uint8_t ad[251], plain[252], rx[2] = { 0 };
	int opt, sid = 0, adlen = 0, len = 0;
	s->auto_slot = -1;
	setbuf(stdout, NULL);
	if (argc == 2 && !strcmp(argv[1], "--help")) {
		puts(help);
		return 0;
	}
	while ((opt = getopt(argc, argv, "+hi:rd:")) != -1) {
		switch (opt) {
		case 'h':
			puts(help);
			return 0;
		case 'i':
			dev = optarg;
			break;
		case 'r':
			local.pa_bdaddr_type = RANDOM;
			break;
		case 'd':
			interval(&params, optarg);
			break;
		default:
			usage();
		}
	}
	int n = argc - optind;
	char **a = argv + optind;
	if (!n)
		usage();
	if (n == 1 && !strcmp(a[0], "enable")) {
		enable();
		return 0;
	}
	if (n == 1 && !strcmp(a[0], "list")) {
		list();
		return 0;
	}
	int id = -1;
	if (!strncmp(dev, "hci", 3)) {
		id = number(dev + 3, 65534);
		if (id < 0)
			usage();
	} else if (address(&local, dev,
			   local.pa_bdaddr_type == RANDOM ? "random" :
							    "public"))
		usage();
	if (n == 2 && !strcmp(a[0], "power") && id >= 0) {
		if (strcmp(a[1], "on") && strcmp(a[1], "off"))
			usage();
		power(id, !strcmp(a[1], "on"));
		return 0;
	}
	bool caps = n == 1 && !strcmp(a[0], "capabilities");
	if ((n == 8 || n == 9) && !strcmp(a[0], "start")) {
		sid = number(a[1], 15);
		if (timing(&params, a + 2))
			usage();
		s->count = params.num_subevents;
		s->slots = params.num_response_slots;
		if (n == 9)
			adlen = hex(a[8], ad, sizeof ad);
	} else if ((n == 4 || n == 5) && !strcmp(a[0], "advertise")) {
		sid = number(a[1], 15);
		int period = number(a[2], 65535);
		if (period < 6 || (len = hex(a[3], plain, sizeof plain)) < 0)
			usage();
		params.min_interval = params.max_interval = period;
		s->plain = true;
		if (n == 5)
			adlen = hex(a[4], ad, sizeof ad);
	} else if ((n == 6 || n == 8) && !strcmp(a[0], "sync")) {
		if (params.version != 1 || address(&peer, a[1], a[2]))
			usage();
		sid = number(a[3], 15);
		s->rx = true;
		s->plain = !strcmp(a[4], "plain");
		s->sub = s->plain ? BT_PA_NO_SUBEVENT : number(a[4], 127);
		if (s->sub < 0 ||
		    (strcmp(a[5], "direct") && strcmp(a[5], "past")))
			usage();
		rx[0] = s->sub;
		rx[1] = !strcmp(a[5], "past");
		if (n == 8) {
			s->auto_slot = number(a[6], 255);
			s->automatic.len = hex(a[7], s->automatic.b, 247);
			if (s->plain || s->auto_slot < 0 ||
			    s->automatic.len < 0)
				usage();
		}
	} else if (!caps)
		usage();
	if (sid < 0 || adlen < 0)
		usage();
	local.pa_sid = sid;
	if (id >= 0) {
		info(id, &local.pa_bdaddr, false);
		if (!memcmp(local.pa_bdaddr.b, (uint8_t[6]){ 0 }, 6)) {
			fprintf(stderr,
				"No identity address for %s, supply -i ADDRESS explicitly\n",
				dev);
			return 1;
		}
	}
	int fd = s->fd = socket(AF_BLUETOOTH,
				SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC,
				BTPROTO_PA);
	if (fd < 0)
		fail("PA socket (check patched kernel and pawr enable)");
	if (bind(fd, (void *)&local, sizeof local))
		fail("bind PA");
	if (caps) {
		struct bt_pa_caps c = { 0 };
		socklen_t size = sizeof c;
		if (getsockopt(fd, SOL_BLUETOOTH, BT_PA_CAPS, &c, &size))
			fail("BT_PA_CAPS");
		if (size != sizeof c) {
			errno = EPROTO;
			fail("BT_PA_CAPS");
		}
		printf("advertiser=%d responder=%d past_send=%d past_recv=%d receiver=%d sets=%u\n",
		       !!(c.flags & BT_PA_CAP_ADVERTISER),
		       !!(c.flags & BT_PA_CAP_RESPONDER),
		       !!(c.flags & BT_PA_CAP_PAST_SEND),
		       !!(c.flags & BT_PA_CAP_PAST_RECV),
		       !!(c.flags & BT_PA_CAP_RECEIVER), c.adv_sets);
		close(fd);
		return 0;
	}
	if (s->rx) {
		if (setsockopt(fd, SOL_BLUETOOTH, BT_PA_RX, rx, sizeof rx))
			fail("BT_PA_RX");
	} else {
		size_t size = params.version == 1 ?
				      offsetof(struct bt_pa_params,
					       adv_min_interval) :
				      sizeof params;
		if (setsockopt(fd, SOL_BLUETOOTH, BT_PA_PARAMS, &params, size))
			fail("BT_PA_PARAMS");
		if (adlen &&
		    setsockopt(fd, SOL_BLUETOOTH, BT_PA_ADV_DATA, ad, adlen))
			fail("BT_PA_ADV_DATA");
	}
	struct sigaction action = { .sa_handler = stop };
	sigaction(SIGTERM, &action, NULL);
	sigaction(SIGINT, &action, NULL);
	if (connect(fd, (void *)&peer, sizeof peer) && errno != EINPROGRESS)
		fail("connect PA");
	if (!s->rx) {
		struct pollfd f = { fd, POLLOUT, 0 };
		int ret = poll(&f, 1, 20000), err = 0;
		socklen_t size = sizeof err;
		if (stopping) {
			close(fd);
			return 0;
		}
		if (!ret) {
			errno = ETIMEDOUT;
			fail("advertiser startup");
		}
		if (ret < 0 ||
		    getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &size))
			fail("advertiser startup");
		if (err || !(f.revents & POLLOUT)) {
			errno = err ? err : ENOTCONN;
			fail("advertiser startup");
		}
		if (s->plain && (err = transmit(s, plain, len))) {
			errno = -err;
			fail("periodic data");
		}
		puts("advertising");
	} else
		puts("synchronizing");
	int err = run(s);
	close(fd);
	stats(s, &s->total);
	puts("stopped");
	if (err) {
		errno = -err;
		fail("PA session");
	}
	return 0;
}
