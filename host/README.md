# PAwR on Linux

[The CLI](cli/pawr.c) uses a Linux Bluetooth management socket for adapter
control and one `AF_BLUETOOTH`, `SOCK_SEQPACKET`, `BTPROTO_PA` socket per
session. It links only to libc. One foreground process owns the session.
It accepts live commands on stdin and prints events and statistics on stdout.

## Build and test

From the repository root on Linux with a C compiler and make, run

```sh
make -C host/cli check
host/cli/pawr --help
```

The native build includes a [local ABI description](cli/pa-abi.h).
The guest build uses the patched kernel's own header. The native tests
use a sequenced-packet socket pair and require neither root nor a radio.
They exercise request ordering, EAGAIN retry, cache replacement, event
wraparound, stale reply rejection, report lengths, signed RSSI and TX
power, ordinary fragments and an intentionally injected send error 22.

To run PA sessions, boot a kernel containing [Roland Schober's RFC v4](https://lore-kernel.gnuweeb.org/linux-bluetooth/20261227102623.3485585-1-rolandschober1968@gmail.com/)
followed by [responder and PAST](patches/linux-responder.patch) and
[ordinary reception](patches/linux-rx-ordinary.patch). The basic v1
advertiser works with Roland's patches alone. Capabilities, custom discovery
timing, transfer and remote reception require local extensions. Use the
isolated guest below to avoid changing the host kernel.

## Select the radio

On the patched system, run these as root or with the necessary network
capabilities. Check the index against the intended device before powering
it on. The experimental feature switch is global. The guest enables it at boot.

```sh
pawr list
pawr enable
pawr -i hci0 power on
pawr -i hci0 capabilities
```

Use the built binary path if it is outside PATH. The default is hci0.
For sessions, `-i` accepts a controller index such as hci1 or a local
Bluetooth address. Use `-r` for a random local identity. Peer type is a
separate argument. Stop competing advertising before starting a train.

## PAwR advertiser

```sh
pawr -i hci0 -d 100 start 1 160 2 64 8 32 4 020106
```

Wait for `advertising`. Enter these lines in the running process.

```text
data 0 0 4 020106
data 1 0 4 020104
status
stats
stats 0 1
```

The Start arguments are SID, periodic interval, subevent count, subevent
interval, response delay, response spacing, slots per subevent and optional
AD-encoded announcement. Interval and delay ticks are 1.25 ms. Spacing
ticks are 0.125 ms. This gives a 200 ms train with two subevents, 80 ms
between them, 10 ms delay and 4 ms spacing. The optional `-d 100` sets
the separate discovery interval in milliseconds. Use `-d 100:200` for a range.

`data SUB FIRST SLOTS HEX` replaces a cached payload until changed or stopped.
Only requested indices are submitted. Busy advertiser writes wait for
writability and use the latest cached bytes. A queued write is not a radio
acknowledgment. Controller limits may be lower than the 249-byte socket
payload limit. Hex is unbroken, with `-` for an empty payload.

## PAwR receiver

In a second terminal with a different powered controller, replace the example
address with the advertiser's actual address and select public or random.

```sh
pawr -i hci1 sync 12:34:56:78:9A:BC public 1 0 direct 1 010203
```

This selects SID 1 and subevent 0. The optional final slot and hex bytes
request an automatic event-specific reply in slot 1 on each new complete
report. Omit both to monitor only. A live command such as
`reply 42 0 0 1 010203` supplies event number, request subevent, response
subevent, slot and bytes. Use the latest reported event. Human input will
often miss the deadline. The CLI rejects stale counters and never queues a
busy reply for a later event. The current kernel selects one subevent.

For PAST, establish an LE connection first. Use `past` instead of `direct`
and supply the connected sender's address. Wait for `listening`, then type
`transfer 12:34:56:78:9A:BC public` in the advertiser process using the
recipient's address and type. Wait for `synchronized` at the receiver.
Transfer sends information about a locally advertised train.

## Ordinary periodic advertising

```sh
pawr -i hci0 advertise 5 160 06ffffff504142 020106
pawr -i hci1 sync 12:34:56:78:9A:BC public 5 plain direct
```

Run these on separate controllers. Replace the peer address first.
`send HEX` replaces the ordinary payload (up to 252 bytes). The plain
receiver prints each fragment with its status and does not send responses.

## Lifetime and measurements

- `stats` prints totals. `stats SUB SLOT` prints observations for one
  advertiser slot. Status zero counts as complete. Gap time uses the host
  monotonic clock. Missing event numbers do not identify the cause of loss.
- `stop`, Ctrl+C or SIGTERM closes the socket and prints final totals.
  EOF disables live input and leaves the session running, so a pipeline
  can configure a background advertiser. Use an explicit stop line or
  terminate its process when done. A process exit loses its configuration.
- Power down the selected controller separately with `pawr -i hci0 power off`.
  [Two-controller testing](peer/README.md) includes reply verification.

## Isolated x86-64 guest

[prepare.py](prepare.py) creates a fresh directory, fetches the pinned
bluetooth-next revision, verifies the six RFC messages against
[rfc.sha256](rfc.sha256) and applies only the Linux patches. It does not
install anything. On Fedora use KVM, QEMU, Git, curl, Python 3, GCC, make,
flex, bison, bc, ELF and OpenSSL development headers, gzip, cpio and
rpm2cpio. Extract BusyBox locally for the initramfs.

```sh
python3 host/prepare.py ../pawr-cli
cd ../pawr-cli
mkdir deps
(cd deps && dnf download --arch=x86_64 busybox && rpm2cpio busybox-*.rpm | cpio -idmu)
JOBS=8 ./build
./run-smoke
```

For an existing prepared directory run only the build or test steps as
needed. The guest has no radio by default. Smoke checks the kernel socket
ABI, permission checks, feature activation, packet tests and clean shutdown.
Look for `PAWR TEST PASSED`. The kernel configuration is for this VM only.

## nRF54L15 DK

Close any debugger or serial session first. Check the J-Link serial with
`nrfutil device list`. The guest takes the entire verified USB device.
The [H4 helper](guest/hci-uart.c) expects VCOM1 at /dev/ttyACM1, 1 Mbaud,
8N1 with hardware flow control. See the [firmware guide](../app/README.md).

```sh
DK_SERIAL=YOUR_DK_SERIAL ./dk-vm interactive
DK_SERIAL=YOUR_DK_SERIAL ./dk-vm radio-test
```

Run one at a time. The second test transmits generic data and checks
socket submission only. Exit the guest shell to close sessions and power
down before detaching the device. A forced VM kill bypasses shutdown.

## Hardware results

The standalone CLI ran on the patched Linux guest with an nRF54L15 DK
connected by H4 at 1 Mbaud. A separate nRF54L15 badge served as the peer.

| Linux role | Over-the-air result |
|---|---|
| PAwR advertiser | 155 complete replies from the installed badge firmware on subevent 3, slot 3 |
| PAwR responder, direct sync | Badge confirmed 39/40 replies, then 40/40 |
| PAwR responder, PAST | Badge confirmed 39/40 replies in each of two runs |
| Ordinary periodic receiver | All 39 direct and 34 PAST reports matched the expected payload |

The responder tests used the [RAM peer](peer/README.md#optional-ram-peer).
Only the second direct run met the 40/40 criterion. The cause of the
missing replies remains open. Ordinary reports carried a constant payload,
so those counts cannot establish a loss rate. The custom USB PCB remains
untested.
