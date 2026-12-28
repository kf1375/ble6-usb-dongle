// SPDX-License-Identifier: GPL-2.0-or-later
/* Exercise the RFC v4 advertiser ABI without starting a train. */
#include <errno.h>
#include <linux/types.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

typedef struct { uint8_t b[6]; } bdaddr_t;
#include "linux/include/net/bluetooth/pa.h"

#define BTPROTO_PA 9
#define BT_PA_PARAMS 23
#define BT_PA_ADV_DATA 24
#define BDADDR_LE_PUBLIC 1
#define CHECK(expr) do { if (!(expr)) { perror(#expr); return 1; } } while (0)

int main(void)
{
	struct sockaddr_pa any = {
		.pa_family = AF_BLUETOOTH, .pa_bdaddr_type = BDADDR_LE_PUBLIC,
	};
	struct bt_pa_params params = {
		.version = BT_PA_PARAMS_VERSION_1,
		.min_interval = 160, .max_interval = 160,
	};
	uint8_t bad_ad[] = { 2, 1 };
	uint8_t buf;
	int fd = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_PA);

	CHECK(fd >= 0);
	CHECK(!bind(fd, (void *)&any, sizeof(any)));
	CHECK(recv(fd, &buf, 1, MSG_DONTWAIT) < 0 && errno == ENOTCONN);
	CHECK(setsockopt(fd, SOL_BLUETOOTH, BT_PA_ADV_DATA, bad_ad,
			 sizeof(bad_ad)) < 0 && errno == EINVAL);
	CHECK(!setsockopt(fd, SOL_BLUETOOTH, BT_PA_PARAMS, &params, sizeof(params)));
#ifdef BT_PA_PARAMS_VERSION_2
	params.adv_min_interval = 160;
	CHECK(setsockopt(fd, SOL_BLUETOOTH, BT_PA_PARAMS, &params,
			 sizeof(params)) < 0 && errno == E2BIG);
#endif
	any.pa_bdaddr_type = 0;
	CHECK(connect(fd, (void *)&any, sizeof(any)) < 0 && errno == EINVAL);
	any.pa_bdaddr_type = BDADDR_LE_PUBLIC;
	CHECK(!setuid(65534));
	CHECK(connect(fd, (void *)&any, sizeof(any)) < 0 && errno == EPERM);
	close(fd);
	puts("PA ABI PASSED");
	return 0;
}
