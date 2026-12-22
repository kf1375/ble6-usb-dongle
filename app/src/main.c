#include <zephyr/drivers/gpio.h>
#include <zephyr/usb/usbd.h>

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

USBD_DEVICE_DEFINE(dongle, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)),
		   CONFIG_DONGLE_USB_VID, CONFIG_DONGLE_USB_PID);
USBD_DESC_LANG_DEFINE(lang);
USBD_DESC_MANUFACTURER_DEFINE(manufacturer, "Xennic");
USBD_DESC_PRODUCT_DEFINE(product, "BLE 6 USB Dongle");
USBD_DESC_SERIAL_NUMBER_DEFINE(serial_number);

/* Bus powered, 100 mA in units of 2 mA. */
USBD_CONFIGURATION_DEFINE(fs_config, 0, 50, NULL);
USBD_CONFIGURATION_DEFINE(hs_config, 0, 50, NULL);

static void usb_event(struct usbd_context *ctx, const struct usbd_msg *msg)
{
	ARG_UNUSED(ctx);

	switch (msg->type) {
	case USBD_MSG_CONFIGURATION:
		gpio_pin_set_dt(&led, msg->status != 0);
		break;
	case USBD_MSG_RESET:
	case USBD_MSG_VBUS_REMOVED:
		gpio_pin_set_dt(&led, 0);
		break;
	default:
		break;
	}
}

static int add_hci(enum usbd_speed speed, struct usbd_config_node *config)
{
	int err = usbd_add_configuration(&dongle, speed, config);

	if (err) {
		return err;
	}

	err = usbd_register_class(&dongle, "bt_hci_0", speed, 1);
	if (err) {
		return err;
	}

	/* Standard Bluetooth HCI class so Linux can bind btusb by class. */
	return usbd_device_set_code_triple(&dongle, speed, USB_BCC_WIRELESS_CONTROLLER,
					   0x01, 0x01);
}

int main(void)
{
	struct usbd_desc_node *const descriptors[] = {
		&lang, &manufacturer, &product, &serial_number,
	};
	int err;

	if (!gpio_is_ready_dt(&led)) {
		return -ENODEV;
	}
	err = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	if (err) {
		return err;
	}

	for (size_t i = 0; i < ARRAY_SIZE(descriptors); i++) {
		err = usbd_add_descriptor(&dongle, descriptors[i]);
		if (err) {
			return err;
		}
	}

	if (USBD_SUPPORTS_HIGH_SPEED && usbd_caps_speed(&dongle) == USBD_SPEED_HS) {
		err = add_hci(USBD_SPEED_HS, &hs_config);
		if (err) {
			return err;
		}
	}
	err = add_hci(USBD_SPEED_FS, &fs_config);
	if (err) {
		return err;
	}

	usbd_self_powered(&dongle, false);
	err = usbd_msg_register_cb(&dongle, usb_event);
	if (err) {
		return err;
	}
	err = usbd_init(&dongle);
	if (err) {
		return err;
	}
	return usbd_enable(&dongle);
}
