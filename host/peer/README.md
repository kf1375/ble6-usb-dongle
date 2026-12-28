# Two-controller PAwR test

Use the [standalone CLI and patched Linux kernel](../README.md) on both
sides. For two DKs, start a separate guest per J-Link serial with
`DK_SERIAL=YOUR_DK_SERIAL ./dk-vm interactive`. Each guest uses hci0.
On a shared system use distinct indices. The commands below assume two
single-controller guests.

Run `pawr list`, `pawr power on` and `pawr capabilities` in each guest.
Check the advertiser and responder flags. For a native system also run
`pawr enable` once before starting sessions.

## Advertiser

```sh
pawr -d 100 start 1 160 2 64 8 32 4 020106
```

After `advertising`, type `data 0 0 4 020106` at the same terminal.

## Responder

Replace the address and type with the advertiser's over-the-air identity.

```sh
pawr sync 12:34:56:78:9A:BC public 1 0 direct 1 010203
```

Check for `synchronized` and reports containing `data=020106`. Confirm
`response subevent=0 slot=1 status=0 data=010203` on the advertiser.
Type `stats 0 1` on the advertiser and `stats` on the responder. Type
`stop` in both terminals before swapping roles. A queued write alone
does not establish that the reply reached the other radio.

## Optional RAM peer

[main.c](main.c) is a separate Zephyr test advertiser. It uses SID 5 and
echoes its reply counter and last three bytes on subevent zero. With
that image already running, use the following inside the single-DK guest,
substituting the verified random identity of your lab peer.

```sh
timeout 60 test-responder 12:34:56:78:9A:BC direct
timeout 60 test-responder 12:34:56:78:9A:BC past
```

Run one mode at a time while the peer is active. The second opens a
temporary LE link with the guest's `pa-link` helper for the transfer.
The script submits 40 event-specific replies and checks the peer's
counter and last echo. The peer services the watchdog for a bounded test
window. These hardware checks are separate from the VM smoke test.
