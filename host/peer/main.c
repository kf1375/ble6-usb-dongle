/* SPDX-License-Identifier: Apache-2.0 */
/* RAM-only radio peer for the Linux PAwR responder. */
#include <zephyr/kernel.h>
#include <hal/nrf_wdt.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/sys/byteorder.h>

BUILD_ASSERT(!IS_ENABLED(CONFIG_XIP) && !IS_ENABLED(CONFIG_FLASH));

#define SUBEVENTS 2
#define SLOTS 4
#define TEST_SLOT 1

static struct bt_le_ext_adv *train;
static const struct bt_data announcement[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};
static const struct bt_le_per_adv_param timing = {
	.interval_min = 200, .interval_max = 200,
	.num_subevents = SUBEVENTS, .subevent_interval = 80,
	.response_slot_delay = 40, .response_slot_spacing = 32,
	.num_response_slots = SLOTS,
};

/* Echo only the three-byte test reply from subevent zero, slot one.
 * The counter distinguishes one reply from repeated identical replies.
 */
static struct k_spinlock lock;
static uint8_t last[3];
static uint32_t replies;
static uint8_t packets[SUBEVENTS][9];
static struct net_buf_simple buffers[SUBEVENTS];
static struct bt_le_per_adv_subevent_data_params frames[SUBEVENTS];
static volatile int data_error, past_error, startup_error;

static void requested(struct bt_le_ext_adv *adv, const struct bt_le_per_adv_data_request *req)
{
	uint8_t n = MIN(req->count, SUBEVENTS);

	for (uint8_t i = 0; i < n; i++) {
		uint8_t sub = (req->start + i) % SUBEVENTS;
		uint8_t *p = packets[i];

		p[0] = 0xa5;
		p[1] = sub;
		k_spinlock_key_t key = k_spin_lock(&lock);
		sys_put_le32(replies, p + 2);
		memcpy(p + 6, last, sizeof(last));
		k_spin_unlock(&lock, key);
		net_buf_simple_init_with_data(&buffers[i], p, sizeof(packets[i]));
		frames[i] = (struct bt_le_per_adv_subevent_data_params) {
			.subevent = sub, .response_slot_start = 0,
			.response_slot_count = SLOTS, .data = &buffers[i],
		};
	}
	data_error = bt_le_per_adv_set_subevent_data(adv, n, frames);
}

static void response(struct bt_le_ext_adv *adv, struct bt_le_per_adv_response_info *info,
		     struct net_buf_simple *buf)
{
	if (!buf || info->subevent || info->response_slot != TEST_SLOT ||
	    buf->len != sizeof(last)) {
		return;
	}
	k_spinlock_key_t key = k_spin_lock(&lock);
	memcpy(last, buf->data, sizeof(last));
	replies++;
	k_spin_unlock(&lock, key);
}

static const struct bt_le_ext_adv_cb callbacks = {
	.pawr_data_request = requested, .pawr_response = response,
};

static void transfer(struct bt_conn *conn, void *unused)
{
	struct bt_conn_info info;

	if (!bt_conn_get_info(conn, &info) && info.state == BT_CONN_STATE_CONNECTED) {
		past_error = bt_le_per_adv_set_info_transfer(train, conn, 0x54);
	}
}

static int start(void)
{
	struct bt_le_adv_param params = *BT_LE_EXT_ADV_NCONN_IDENTITY;
	int err = bt_enable(NULL);

	if (err) {
		return err;
	}
	params.sid = 5;
	err = bt_le_ext_adv_create(&params, &callbacks, &train);
	if (!err) {
		err = bt_le_ext_adv_set_data(train, announcement, ARRAY_SIZE(announcement), NULL, 0);
	}
	if (!err) {
		err = bt_le_per_adv_set_param(train, &timing);
	}
	if (!err) {
		err = bt_le_per_adv_start(train);
	}
	if (!err) {
		err = bt_le_ext_adv_start(train, BT_LE_EXT_ADV_START_DEFAULT);
	}
	return err;
}

int main(void)
{
	startup_error = start();
	if (startup_error) {
		return startup_error;
	}
	/* Connectable advertisement for the optional PAST test. */
	const struct bt_le_adv_param *conn = BT_LE_ADV_PARAM(
		BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_IDENTITY,
		BT_GAP_ADV_FAST_INT_MIN_2, BT_GAP_ADV_FAST_INT_MAX_2, NULL);

	past_error = bt_le_adv_start(conn, announcement, ARRAY_SIZE(announcement), NULL, 0);
	/* A debugger reset can leave the badge watchdog running. Keep it
	 * serviced for a bounded test window without reconfiguring it.
	 */
	for (int i = 0; i < 60; i++) {
		if (nrf_wdt_started_check(NRF_WDT31) &&
		    nrf_wdt_reload_request_enable_check(NRF_WDT31, NRF_WDT_RR0)) {
			nrf_wdt_reload_request_set(NRF_WDT31, NRF_WDT_RR0);
		}
		k_sleep(K_SECONDS(2));
		bt_conn_foreach(BT_CONN_TYPE_LE, transfer, NULL);
	}
	sys_reboot(SYS_REBOOT_COLD);
}
