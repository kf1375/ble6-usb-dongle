// SPDX-License-Identifier: GPL-2.0-or-later
/* Exercise the exact record parser and writer on a sequenced-packet pair. */
#define main cli_main
#include "pawr.c"
#undef main
#include <assert.h>

#define INPUT(...)                                                \
	do {                                                      \
		const uint8_t bytes[] = { __VA_ARGS__ };          \
		assert(!receive_packet(s, bytes, sizeof(bytes))); \
	} while (0)

#define EXPECT(...)                                                     \
	do {                                                            \
		const uint8_t expected[] = { __VA_ARGS__ };             \
		uint8_t got[256];                                       \
		assert(recv(pair[1], got, sizeof(got), MSG_DONTWAIT) == \
		       sizeof(expected));                               \
		assert(!memcmp(expected, got, sizeof(expected)));       \
	} while (0)

static int line(const char *text)
{
	char buf[1024];

	assert(strlen(text) < sizeof(buf));
	strcpy(buf, text);
	return command(&session, buf);
}

int main(void)
{
	struct session *s = &session;
	int pair[2];
	uint8_t scratch[256];
	struct sockaddr_pa peer;
	struct bt_pa_params p = {};

	assert(socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, pair) ==
	       0);
	assert(!address(&peer, "01:02:03:04:05:06", "random"));
	assert(peer.pa_bdaddr.b[0] == 6 && peer.pa_bdaddr_type == 2);
	assert(address(&peer, "00:00:00:00:00:00", "public"));
	assert(address(&peer, "01:02:03:04:05:0g", "public"));
	assert(!timing(&p, (char *[]){ "160", "2", "64", "8", "32", "4" }));
	assert(timing(&p, (char *[]){ "120", "2", "64", "8", "32", "4" }));
	assert(timing(&p, (char *[]){ "160", "2", "64", "63", "32", "4" }));
	interval(&p, (char[]){ "100:200" });
	assert(p.version == 2 && p.adv_min_interval == 160 &&
	       p.adv_max_interval == 320);

	*s = (struct session){
		.fd = pair[0], .count = 2, .slots = 4, .auto_slot = -1
	};
	assert(line("data 2 0 4 0102") == -EINVAL);
	assert(line("data 0 1 4 0102") == -EINVAL);
	assert(line("data 0 0 4 0z") == -EINVAL);
	assert(!line("data 0 0 4 0102"));
	assert(!line("data 1 0 4 03"));
	/* Force EAGAIN, then replace the queued payload before retry. */
	while (send(pair[0], "x", 1, 0) == 1) {
	}
	assert(errno == EAGAIN);
	INPUT(1, 1, 2);
	INPUT(1, 1, 2);
	assert(s->used == 2 && !s->queued);
	assert(!line("data 1 0 4 aabb"));
	while (recv(pair[1], scratch, sizeof(scratch), 0) > 0) {
	}
	assert(!flush(s) && s->queued == 2 && !s->used);
	EXPECT(1, 1, 0, 4, 2, 0xaa, 0xbb);
	EXPECT(1, 0, 0, 4, 2, 1, 2);
	INPUT(2, 1, 0, 2, 0xf8, 0xc4, 0xff, 1, 0, 1, 3, 0, 0, 0, 2, 1, 0);
	assert(s->slot[1][1].complete == 1 && s->slot[1][1].rssi == -60);
	assert(s->total.incomplete == 1 && s->sent == 1);
	assert(receive_packet(s, (uint8_t[]){ 2, 1, 0, 1 }, 4) == -EPROTO);
	assert(receive_packet(s, (uint8_t[]){ 1, 2, 1 }, 3) == -EPROTO);

	*s = (struct session){
		.fd = pair[0], .rx = true, .sub = 2, .auto_slot = -1
	};
	INPUT(6);
	INPUT(3, 0x42, 0);
	INPUT(4, 0xf8, 0xc4, 0xff, 0xff, 0xff, 2, 0, 2, 0xaa, 0xbb);
	assert(s->synced && s->total.power == -8 && s->total.rssi == -60);
	assert(line("reply 65534 2 2 1 ccdd") == -ESTALE);
	assert(line("reply 65535 1 2 1 ccdd") == -EINVAL);
	assert(!line("reply 65535 2 2 1 ccdd"));
	EXPECT(0xff, 0xff, 2, 2, 1, 2, 0xcc, 0xdd);
	s->auto_slot = 1;
	s->automatic.b[0] = 42;
	s->automatic.len = 1;
	INPUT(4, 0, 0, 0, 1, 0, 2, 0, 0);
	EXPECT(1, 0, 2, 2, 1, 1, 42);
	assert(s->gaps == 1);
	INPUT(4, 0, 0, 0, 1, 0, 2, 0, 0);
	assert(recv(pair[1], scratch, sizeof(scratch), 0) < 0 &&
	       errno == EAGAIN);
	assert(receive_packet(s, (uint8_t[]){ 4, 0, 0, 0, 0, 0, 2, 0, 1 }, 9) ==
	       -EPROTO);
	INPUT(5, 22);
	assert(s->errors == 1);
	s->plain = true;
	INPUT(7, 0xf8, 0xc4, 0xff, 1, 2, 0x11, 0x22);
	assert(s->total.incomplete == 1 && s->total.rssi == -60);
	assert(line("reply 1 2 2 1 ccdd") == -EINVAL);
	close(pair[0]);
	close(pair[1]);
	puts("CLI RECORD TESTS PASSED");
	return 0;
}
