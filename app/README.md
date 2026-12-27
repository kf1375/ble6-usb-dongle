# BLE 6 dongle firmware

The Nordic SoftDevice Controller runs on the radio SoC. Linux and BlueZ handle
pairing, bonding, GATT and application profiles. This is an LE-only adapter.
Both builds enable scanning and advertising, six central and two peripheral
connection slots, LE 1M and LE 2M PHYs, 251-byte data length, two extended
advertising sets, periodic advertising and synchronization. Both PAwR
roles and periodic advertising sync transfer (PAST) are enabled in the
same image. LE Coded PHY and Channel Sounding are disabled. The controller
scans on LE 1M and cannot discover advertisers that use only LE Coded.
The firmware passes scan parameters to the Nordic controller unchanged.

On the nRF54L15 DK with NCS v3.4.3, the SoftDevice Controller rejected
LE Set Extended Scan Parameters (0x2041) with status 0x11 when Linux
requested different scan intervals for LE 1M and LE Coded. This also
reproduced with the SDK HCI UART sample. Equal intervals with different
windows succeeded. Disabling LE Coded keeps Linux discovery on LE 1M
while retaining LE 2M for secondary advertising and connections.

## Experimental Linux PAwR support

The firmware exposes standard HCI commands. Linux owns all train and
response state. The PAwR commands below require the local experimental
Linux and BlueZ patches. Stock BlueZ 5.88 does not provide this menu.

With the patched daemon running, select the intended controller and try
the following in the patched `bluetoothctl`. This example uses a 200 ms
train, two subevents and four response slots.

```text
power on
pawr.start 1 160 2 64 8 32 4 020106
pawr.data 0 0 4 020106
pawr.data 1 0 4 020104
pawr.status
pawr.stop
```

The train continues after the client exits. Stop it explicitly before
other advertising or switching roles. The example uses generic test
bytes. A successful command means the daemon accepted the request.
Check response reports on the advertiser and payloads at the peer to
verify delivery. The default Nordic advertising buffer allows 73 bytes
per subevent. The experimental socket supports one train per adapter.

The [Linux lab guide](../host/README.md) covers the VM, responder,
PAST and patch sources.

## Build

Open an NCS v3.4.3 toolchain terminal in the repository root. With an existing
SDK workspace at `~/ncs/v3.4.3`, run the following. Change the SDK path for
other installations. The application manifest also pins v3.4.3 for a local
west workspace.

```sh
APP="$PWD/app"
cd "$HOME/ncs/v3.4.3"
west build -b ble6_dongle/nrf54lm20a/cpuapp -d "$APP/build" "$APP" -- -DBOARD_ROOT="$APP"
west build -b nrf54l15dk/nrf54l15/cpuapp -d "$APP/build_dk" "$APP" -- -DBOARD_ROOT="$APP"
```

The board-specific fragments and DK overlay load automatically. Use the same
terminal for the flash commands below. Each image is a standalone application
with no bootloader. Flashing replaces the existing application on the target.
When multiple probes are connected, specify the intended probe with
`--dev-id <serial>`.

## nRF54L15 DK

Connect the DK debugger USB port. The DK build uses the SDK's HCI UART
transport on UART20 with 1 Mbaud, 8N1 and RTS/CTS. The DK routes TX, RX,
RTS and CTS to P1.04 through P1.07 respectively. Keep the VCOM port free
of serial terminals. On the tested PCA10156, UART20 uses VCOM1. Enable
hardware flow control for VCOM1 in the DK board controller settings
(`vcom1-hwfc`). With this routing disabled, HCI commands can time out.

```sh
west flash -d "$APP/build_dk"
nrfutil device list
sudo btattach -B /dev/ttyACM1 -P h4 -S 1000000
```

Replace `/dev/ttyACM1` with the port marked `vcom: 1` for your DK. Leave `btattach`
running and use another terminal for BlueZ. Stop it with Ctrl+C to detach.
This exercises the BLE controller and host integration. The debugger bridge
cannot test native USB enumeration, USB throughput or the custom RF circuit.

## nRF54LM20A PCB

Fit the antenna and use the power arrangement in the [PCB notes](../pcb/README.md).
Program J3 with an SWD probe. The generated images are
`build/app/zephyr/zephyr.hex` for the PCB and `build_dk/app/zephyr/zephyr.hex`
for the DK. Keep them separate.

```sh
west flash -d "$APP/build"
```

Reconnect J1 to Linux. D1 indicates power. D2 lights when the USB host selects
a configuration. Check `lsusb -t` for `Driver=btusb`. No serial attachment
step is needed. J4 is disabled in this build.

The USB manufacturer is `Xennic`. The USB class is E0/01/01. The prototype VID/PID is `ffff:5406`. Replace
`CONFIG_DONGLE_USB_VID` and `CONFIG_DONGLE_USB_PID` with assigned values
before distribution. The serial number and development Bluetooth identity
come from the SoC hardware ID. The locally derived address presented as
BD_ADDR must be replaced with an allocated per-unit public address for
production. Check address stability across resets and unplug/replug.

The initial internal crystal capacitor settings are 15 pF for X1 and 17 pF
for X2. Check oscillator startup and frequency offset on the assembled PCB.

## Linux bring-up

Run `sudo btmon` in a separate terminal before attaching the controller.
Use `bluetoothctl` interactively and select the new controller address from
`list` so the computer's built-in radio does not mask a failure.

```text
list
select <controller-address>
power on
show
scan le
scan off
```

Confirm LE support and a stable nonzero address with `sudo btmgmt info`.
Pair a known test peripheral, read and write a characteristic, subscribe to
notifications and reconnect after a power cycle. Test `advertise on` with
a second scanner, then `advertise off`. Verify concurrent connections,
PHY changes and data lengths in the HCI trace. On the PCB, repeat after
USB suspend/resume and unplug/replug.
