/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Socket layout for RFC v4 plus the local responder and ordinary RX patches.
 * The guest build uses the patched kernel's own pa.h instead. */
struct sockaddr_pa {
	sa_family_t pa_family;
	bdaddr_t pa_bdaddr;
	uint8_t pa_bdaddr_type, pa_sid;
};
struct bt_pa_params {
	uint16_t version, min_interval, max_interval;
	uint8_t num_subevents, subevent_interval, response_slot_delay;
	uint8_t response_slot_spacing, num_response_slots, reserved;
	uint32_t adv_min_interval, adv_max_interval;
};
struct bt_pa_caps {
	uint8_t flags, adv_sets;
};

#define BT_PA_RX 25
#define BT_PA_TRANSFER 26
#define BT_PA_CAPS 27
#define BT_PA_NO_SUBEVENT 0xff

#define BT_PA_CAP_ADVERTISER 0x01
#define BT_PA_CAP_RESPONDER 0x02
#define BT_PA_CAP_PAST_SEND 0x04
#define BT_PA_CAP_PAST_RECV 0x08
#define BT_PA_CAP_RECEIVER 0x10

#define BT_PA_SUBEVENT_DATA_REQ 1
#define BT_PA_RESPONSE_REPORT 2
#define BT_PA_SYNCED 3
#define BT_PA_REPORT 4
#define BT_PA_SEND_ERROR 5
#define BT_PA_LISTENING 6
#define BT_PA_PERIODIC_REPORT 7
