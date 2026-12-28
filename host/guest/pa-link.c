// SPDX-License-Identifier: GPL-2.0-or-later
/* Keep an LE ACL open for PAST in the isolated single-controller guest. */
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <stdint.h>
#include <endian.h>

/* Linux L2CAP fixed ATT channel. No host profile or ATT transactions. */
struct sockaddr_l2 {
	sa_family_t l2_family;
	uint16_t l2_psm;
	struct {
		uint8_t b[6];
	} l2_bdaddr;
	uint16_t l2_cid;
	uint8_t l2_bdaddr_type;
};

int main(int argc, char **argv)
{
	struct sockaddr_l2 addr = { .l2_family = AF_BLUETOOTH,
				    .l2_cid = htole16(4),
				    .l2_bdaddr_type = 1 };
	int fd = socket(AF_BLUETOOTH, SOCK_SEQPACKET, 0);
	if (bind(fd, (void *)&addr, sizeof(addr))) {
		perror("bind ATT");
		return 1;
	}

	if (argc == 1) {
		if (listen(fd, 1) || accept(fd, NULL, NULL) < 0) {
			perror("listen ATT");
			return 1;
		}
	} else {
		if (argc != 3 ||
		    (strcmp(argv[2], "public") && strcmp(argv[2], "random")) ||
		    strlen(argv[1]) != 17 ||
		    strspn(argv[1], "0123456789abcdefABCDEF:") != 17 ||
		    sscanf(argv[1], "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
			   &addr.l2_bdaddr.b[5], &addr.l2_bdaddr.b[4],
			   &addr.l2_bdaddr.b[3], &addr.l2_bdaddr.b[2],
			   &addr.l2_bdaddr.b[1], &addr.l2_bdaddr.b[0]) != 6)
			return 2;
		if (!strcmp(argv[2], "random"))
			addr.l2_bdaddr_type = 2;
		if (connect(fd, (void *)&addr, sizeof(addr))) {
			perror("connect ATT");
			return 1;
		}
	}
	puts("ACL connected");
	fflush(stdout);
	pause();
	return 0;
}
