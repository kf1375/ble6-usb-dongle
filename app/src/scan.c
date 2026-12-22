#include <string.h>
#include <zephyr/bluetooth/hci_types.h>
#include <sdc_hci_cmd_le.h>

typedef sdc_hci_cmd_le_set_ext_scan_params_t scan_params_t;
typedef sdc_hci_le_set_ext_scan_params_array_params_t scan_phy_t;

uint8_t __real_sdc_hci_cmd_le_set_ext_scan_params(const scan_params_t *params);

uint8_t __wrap_sdc_hci_cmd_le_set_ext_scan_params(const scan_params_t *params)
{
	uint8_t status = __real_sdc_hci_cmd_le_set_ext_scan_params(params);
	const uint8_t both = BT_HCI_LE_EXT_SCAN_PHY_1M | BT_HCI_LE_EXT_SCAN_PHY_CODED;

	if (status != BT_HCI_ERR_UNSUPP_FEATURE_PARAM_VAL || params->scanning_phys != both) {
		return status;
	}

	/* Linux requests three times the 1M interval and window on LE Coded.
	 * Retry only that pattern with matching timings, retaining both PHYs.
	 */
	const scan_phy_t *phy = params->array_params;

	if (phy[1].scan_interval != 3U * phy[0].scan_interval ||
	    phy[1].scan_window != 3U * phy[0].scan_window) {
		return status;
	}

	uint8_t copy[sizeof(scan_params_t) + 2 * sizeof(scan_phy_t)];
	scan_params_t *retry = (void *)copy;

	memcpy(copy, params, sizeof(copy));
	retry->array_params[1].scan_interval = phy[0].scan_interval;
	retry->array_params[1].scan_window = phy[0].scan_window;
	return __real_sdc_hci_cmd_le_set_ext_scan_params(retry);
}
