#include <errno.h>
#include <zephyr/bluetooth/controller.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/init.h>
#include <zephyr/sys/util.h>

/* Prototype identity for hosts that expect a nonzero Read BD_ADDR.
 * Replace with an allocated per-unit public address before production.
 */
static int init_identity(void)
{
	uint8_t id[8];

	if (hwinfo_get_device_id(id, sizeof(id)) != sizeof(id)) {
		return -EIO;
	}

	/* Little-endian address, locally administered unicast for lab use. */
	id[5] = (id[5] & 0xfc) | 0x02;
	bt_ctlr_set_public_addr(id);
	return 0;
}

/* After controller initialization, before either transport opens raw HCI. */
SYS_INIT(init_identity, APPLICATION, 0);
