# Test the Linux responder with an nRF54L15 badge advertiser

Use a separate J-Link on the nRF54L15 badge. Keep the DK running its HCI
firmware. This test interrupts the badge application and replaces volatile
state. It requires an accessible SWD port. Stop if the probe cannot identify
the expected target or reports protection. Do not recover, erase or flash.

## Build and inspect

This optional test requires an external nRF54L15 badge board definition
and device tree files, which are not included here. The overlay and RAM
layout are specific to the test badge. Verify the memory map before use.
In an NCS v3.4.3 toolchain terminal, set BADGE_APP to the external app's
absolute path and BADGE_BOARD to its Zephyr board target. Start in the
dongle repository.

```sh
peer=$PWD/host/peer
lab=$(realpath ../pawr-lab)
cd ~/ncs/v3.4.3
west build --no-sysbuild -b "${BADGE_BOARD:?Set BADGE_BOARD}" \
  -d "$lab/peer-build" "$peer" -- -DBOARD_ROOT="$BADGE_APP" \
  -DDTS_ROOT="$BADGE_APP" -DDTC_OVERLAY_FILE="$peer/app.overlay"
cd "$lab"
readelf -lW peer-build/zephyr/zephyr.elf
"$peer/ram-commands" peer-build/zephyr/zephyr.bin
```

Check that all file-backed LOAD segments fit in 0x20001000 through
0x2003feff. The command generator checks the binary size and vectors and
prints J-Link commands. It does not connect to a device. Select the badge
probe by serial number with JLinkExe, target nRF54L15_M33, SWD at 400 kHz.
Verify the badge identity first. Run the printed commands in order, stopping
on any error. Reset or power cycle the badge after testing to reboot its
installed firmware. Confirm its normal advertisements return.

## Run over the air

From the lab, with DK_SERIAL exported, run

```sh
./mkguest smoke radio-test "$peer/test-responder"
./dk-vm interactive
```

In the guest, replace ADDRESS with the random static address of PAwR-Lab.

```sh
bluetoothctl power on
bluetoothctl --timeout 8 scan le
test-responder ADDRESS direct
test-responder ADDRESS past
exit
```

The train uses SID 5 and a 250 ms interval. For PAST the badge attempts
sync transfer every two seconds while connected. Subevent 0 carries
`a5 00`, a little-endian 32-bit receive counter and the last three bytes
received in slot 1. The test checks the counter and echo for one response
of `010203`, multiple responses of `040506`, then fresh reports with a
stable count after clearing the reply. Inspect /tmp/peer-events in the
guest before starting another run or exiting.

## Physical test notes

The sample services the badge's existing WDT31 channel 0 if active and
requests a reboot after about two minutes. Start the tests promptly.
Run direct first because the PAST test also opens an LE connection.

With an nRF54L15 DK in QEMU both modes returned one single reply and
eight repeated replies each. The badge counter reached 18 and agreed
with the echoes. An earlier PAST run hit HCI status 0x46 (Too Late)
during a connection parameter update. The test waits six seconds after
connecting to avoid that overlap. This is a timing workaround in the
test, not a guarantee of response delivery under contention.
