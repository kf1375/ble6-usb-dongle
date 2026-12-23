# Test PAwR on Linux with two controllers

Use a second DK or USB dongle to advertise and the first DK to respond.
Both controllers need PAwR support. Run the [patched Linux kernel and
BlueZ](../README.md) on both sides. The commands below run in bluetoothctl.

## Select the controllers

- **Two DKs** — Open two terminals in the prepared lab. Run
  `DK_SERIAL=YOUR_DK_SERIAL ./dk-vm interactive` in each, using a different
  [DK serial number](../README.md#single-dk-smoke-test) for each guest.
  After `READY`, start `bluetoothctl` in both guests.
- **USB dongle** — Use a patched Linux system with the dongle attached
  through `btusb`. The [firmware guide](../../app/README.md) covers USB and
  UART setup. The `dk-vm` helper expects a DK with a J-Link serial port.

If both controllers share one Linux system, open two bluetoothctl sessions.
In each session run `list`, then `select ADDRESS` for the intended local
controller. Run these commands on both sides and check the selected address
and supported roles.

```text
power on
show
pawr.capabilities
```

## Start the advertiser

On the second DK or dongle, start a 200 ms train with SID 1. Wait for
`advertising` before setting the payload for subevent 0.

```text
pawr.start 1 160 2 64 8 32 4 020106
pawr.status
pawr.data 0 0 4 020106
```

## Synchronize the responder

On the first DK, replace `ADDRESS` with the advertiser's over-the-air
address. Use `random` instead of `public` for a random address. If unsure,
run `scan le` on the responder, identify the advertiser and run `scan off`
before synchronizing.

```text
pawr.sync ADDRESS public 1 0 direct
pawr.status
```

Wait for `synchronized` and a report containing `020106`. Send one reply
in slot 1.

```text
pawr.reply 1 once 010203
```

Check the **advertiser** terminal for `010203` in slot 1. Then run
`pawr.reply 1 repeat 040506` on the responder and confirm that the
advertiser receives multiple `040506` replies. A locally accepted reply
alone does not confirm radio delivery.

## Swap roles

Run `pawr.clear` and `pawr.stop` on the responder, then `pawr.stop` on
the advertiser. Repeat the test with the controllers swapped and use the
new advertiser's address. Stop both sessions before exiting.
