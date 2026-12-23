# PAwR on Linux and BlueZ

Run this prototype inside an isolated x86-64 QEMU/KVM guest. The host can
keep its normal kernel and Bluetooth service. The default guest has two
virtual controllers and no network. Only the optional hardware tests use radios.

The Linux base includes [Roland Schober's December 23 PA socket RFC v2](https://lore-kernel.gnuweeb.org/linux-bluetooth/20261223124020.355308-1-rolandschober1968@gmail.com/)
applied on top of bluetooth-next. The [local patches](patches/) extend the
socket for responder operation and sync transfer, add BlueZ daemon and
client support, and extend the test emulator. These additions are experimental
proposals. Stock bluetoothctl cannot run these commands.

For a first build, follow [Rebuild in a new directory](#rebuild-in-a-new-directory).
The examples use `../pawr-v2`. Build in a fresh directory if you already
have a lab based on RFC v1.

## Try the prepared lab

From the dongle repository with the sibling lab already built, run

```sh
cd ../pawr-v2
./run-smoke
./test-controls
./vm tests
./vm interactive
```

Look for two `PAWR TEST PASSED` markers and the management test summary
with zero failures and zero skipped tests. Guest shutdown alone does not
indicate success. The smoke tests use bluetoothctl and D-Bus. They cover
direct sync, PAST over an LE connection, one-shot and repeated replies,
role reversal and loss of the train. See `direct.log` and `past.log`.

After READY in the interactive guest, enter the following one line at a
time. Wait for power and advertising to complete before proceeding.

```text
bluetoothctl
list
select 00:AA:01:00:00:00
power on
pawr.capabilities
pawr.interval 100
pawr.start 1 160 2 64 8 32 4 020106
pawr.data 0 0 4 020106
pawr.status
select 00:AA:01:01:00:01
power on
pawr.sync 00:AA:01:00:00:00 public 1 0 direct
pawr.status
```

Wait for `synchronized` and a report. Allow one more report between the
two reply commands. The client shows live events only for the selected
controller, so switch back to the advertiser while repeated replies are
active. The [smoke test](guest/smoke) checks the one-shot reply as well.

```text
pawr.reply 1 once 010203
pawr.reply 1 repeat 040506
select 00:AA:01:00:00:00
pawr.status
```

The expected response bytes are `010203` once and `040506` repeatedly.
A one-shot is consumed when queued locally. Confirm delivery at the other
controller. To disarm and stop both sessions, then shut down the guest, run

```text
select 00:AA:01:01:00:01
pawr.clear
pawr.stop
select 00:AA:01:00:00:00
pawr.stop
quit
exit
```

For PAST, establish an LE connection before starting the train.
See [the smoke test](guest/smoke) for the connection sequence. Replace
direct sync on the responder with `pawr.sync 00:AA:01:00:00:00 public 1 0 past`.
Wait for `listening`, select the advertiser and run
`pawr.transfer 00:AA:01:01:00:01 public`. Check for `synchronized` on
the responder before arming replies. The SID argument is ignored for PAST.

## Control discovery, payloads and monitoring

Use the following in the guest's interactive bluetoothctl with the advertiser
selected and powered. Start from a stopped session. Wait for advertising
before setting data.

```text
pawr.capabilities
pawr.interval 100
pawr.start 1 160 2 64 8 32 4 020106
pawr.data 0 0 4 020106
pawr.data 0 0 4 aabbcc
pawr.stats 0 0
pawr.data 0 0 4 112233
pawr.stats
pawr.stop
pawr.interval 0
```

- `pawr.interval MIN [MAX]` sets the discovery advertising interval in
  milliseconds for subsequent trains on this adapter. A single value sets
  both limits. Zero restores the kernel default. This setting survives
  `pawr.stop` until the interface is removed. No debugfs writes are needed.
  The example still uses a separate 200 ms periodic interval.
- `pawr.data SUB FIRST SLOT_COUNT HEX` replaces the current data for one
  subevent. The third argument specifies the number of response slots.
  The daemon supplies the latest payload until replaced or stopped, even
  after the client exits. The application decides when to change the data,
  restore an earlier payload or retry. Two successive calls cannot guarantee
  an exact number of radio transmissions.
- `pawr.stats` reports session totals. `pawr.stats SUB SLOT` shows reception
  counts for one slot. Statistics
  reset on stop. RSSI and transmit power are in dBm when available.
  LastGapMs is the host time between reports. TxReported and TxSkipped
  count only explicit controller reports. A silent slot does not prove a
  lost packet. EventGaps uses the responder's periodic event counter.
- Interactive bluetoothctl displays events automatically. From the guest
  shell, `bluetoothctl pawr.monitor` keeps a standalone listener open.
  `bluetoothctl pawr.monitor >/tmp/events 2>&1 &` allows other shell commands.
- `pawr.capabilities` reads controller feature bits and the advertising set
  count from the powered adapter. The count covers all advertising sets.
  One PA session per adapter is supported. There is no inferred per-subevent
  byte limit from that count.

Run `DK_SERIAL=YOUR_DK_SERIAL ./test-controls radio` in the lab to check the
100 ms interval and verify that each payload persists until the next
explicit update or stop in the DK's HCI trace. See `dk-controls.log`.

### Upstream basis

The lab applies all six patches from Roland Schober's advertiser RFC v2.
The RFC still uses version 1 of `bt_pa_params` and requires a zero reserved
byte. The default discovery interval uses that layout. Selecting an explicit
interval uses a local version 2 extension with two 32-bit values in 0.625 ms
units. The capability query, responder, PAST and D-Bus API are local additions.

The socket queues one send at a time. If it is busy, bluetoothd waits for
writability and sends the latest configured data for each pending subevent.
A responder retries a busy send on the next complete report so the reply
uses a fresh event counter.

The conversion follows [BlueZ LEAdvertisement](https://github.com/bluez/bluez/blob/fc302ab6774cbf2ad20bd7a020bb0eff353863de/doc/org.bluez.LEAdvertisement.rst)
and the [management protocol](https://github.com/bluez/bluez/blob/fc302ab6774cbf2ad20bd7a020bb0eff353863de/doc/mgmt-protocol.rst).
Timing validation and report fields follow the
[Bluetooth HCI specification](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core_v6.3/out/en/host-controller-interface/host-controller-interface-functional-specification.html).

## Shut down with a train running

Use `quit` to leave bluetoothctl, then `exit` or `poweroff` at the guest
shell. Leaving bluetoothctl alone keeps the train running. On guest exit,
the [shutdown script](guest/shutdown) asks bluetoothd to stop each PAwR
session and waits for each adapter to power off before releasing the DK.
The guest's `halt` and `reboot` commands follow the same path since QEMU
runs with `-no-reboot`. A forced QEMU kill or host crash bypasses cleanup.
Reset the DK if the VM was killed with a train active.

To retest on an available DK, run `DK_SERIAL=YOUR_DK_SERIAL ./test-shutdown`
from the rebuilt lab with your serial. This starts a generic train and
lets the guest shut down automatically. The test checks the HCI disable
completion and saves the console output in `shutdown-test.log`.

## Interface and limits

bluetoothctl calls `org.bluez.ExperimentalPAwR1` on `/org/bluez/hciN`.
bluetoothd owns one session per adapter, shared across clients, and keeps
it alive after client exit. Stop a session before changing roles. Stop
ordinary advertising before starting a train. The guest uses a private
root-only bus and starts bluetoothd with `-E --kernel=8268b0a5-0073-4844-8342-88faa9d82204`.
See `bluez/doc/org.bluez.ExperimentalPAwR1.rst` in the prepared lab.

- `start` takes SID, interval, subevent count, subevent interval, slot delay,
  slot spacing, slot count and optional advertising data. Times use 1.25 ms
  units except spacing, which uses 125 µs. The example interval is 200 ms.
- `data` takes subevent, first slot, slot count and hex bytes. The DK build
  allows 73 bytes per subevent. The data persists until replaced or stopped.
- `sync` selects one subevent. Replies use a slot in that subevent.
  Use decimal numbers and unbroken hexadecimal payloads. These are generic
  test bytes.

## Test with two physical controllers

Use a second PAwR-capable DK or USB dongle as the advertiser and the
first DK as the Linux responder. Follow the [two-controller Linux test](peer/README.md)
to exchange replies, verify the payloads in bluetoothctl and swap roles.

## Single DK smoke test

With the [firmware](../app/README.md) attached on Fedora, run
`host/check-controller hci0` from the repository to check command support.
Verify the controller index first. This reports capabilities only.

To give the guest exclusive access to the whole J-Link USB device, stop
the host DK btattach process with Ctrl+C and close any debugger using it.
Check the serial with `nrfutil device list`. From the lab run

```sh
DK_SERIAL=YOUR_DK_SERIAL ./dk-vm radio-test
```

Replace `YOUR_DK_SERIAL` with your DK serial in all radio examples. The guest expects H4 on /dev/ttyACM1 at 1 Mbaud.
The test transmits test bytes, checks scanning, stops and restarts the train
and checks ordinary advertising. Use `interactive` in place of `radio-test`
for manual testing. When the guest exits, verify the host VCOM1 path again
and reattach with `sudo btattach -B /dev/ttyACM1 -P h4 -S 1000000`.

The DK received over-the-air responses and accepted the interval and payload
updates. Scanning during a train has worked, but one active discovery
attempt returned a controller busy error while changing address resolution.
Stop the train before scanning if this occurs. Physical DK responder tests
passed with direct sync and PAST. The custom PCB still needs testing.

## Rebuild in a new directory

[prepare.py](prepare.py) pins both Git revisions, verifies the six
mail patches against [rfc.sha256](rfc.sha256) and applies the local changes
without committing. Use a new directory. The working lab is left untouched.

The scripts target Fedora x86-64 with KVM access, QEMU, Git, curl, Python 3,
GCC, make, autotools, libtool, pkg-config, flex, bison, bc, ELF, OpenSSL,
GLib and D-Bus development files, D-Bus tools, libreadline.so.8, gzip,
DNF download, rpm2cpio and cpio. Extract BusyBox and readline headers locally.

```sh
python3 host/prepare.py ../pawr-v2
cd ../pawr-v2
mkdir -p deps
(
  set -e
  cd deps
  dnf --repo=fedora --repo=updates download --arch=x86_64 busybox readline-devel
  for rpm in ./*.rpm; do rpm2cpio "$rpm" | cpio -idmu; done
  ln -sf /usr/lib64/libreadline.so.8 usr/lib64/libreadline.so
)
./build
./run-smoke
./test-controls
./vm tests
```

The minimal kernel configuration and initramfs are for the guest only.
Do not install them as a host kernel.
