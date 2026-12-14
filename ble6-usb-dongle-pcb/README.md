# BLE 6.0 USB Dongle

The Nordic **nRF54LM20A** connects directly to USB on a 44 × 22.2 mm, four-layer PCB. The board has a single external antenna connection and two status LEDs.

![PCB top view with USB-A on the left and RP-SMA on the right](../images/pcb.png)

## Connectors and indicators

| Reference | Function |
|---|---|
| J1 | USB-A plug for data and 5 V power |
| J2 | RP-SMA jack for a 2.4 GHz, 50 Ω antenna |
| J3 | Tag-Connect TC2030 footprint for SWD programming and debugging |
| J4 | 2.54 mm UART header with 3.3 V logic |
| D1 | Green LED on the 3.3 V rail |
| D2 | Red user LED on P1.09, active high |

With USB on the left, **J4** runs left to right from pin 1 to pin 4.

| 1 | 2 | 3 | 4 |
|---|---|---|---|
| 3V3 | TX (P0.06) | RX (P0.07) | GND |

## Power

The TLV74333 regulator converts USB power to 3.3 V. The LM66100 blocks reverse current. **Use one supply at a time.** Disconnect USB before supplying regulated 3.3 V through J4. Pin 1 connects directly to the system rail and must never receive 5 V.

## Before fabrication

- Leave JP1 open for normal operation. Bridging it bypasses the LM66100 for USB-only use.
- Leave J4 unpopulated to fit the closed enclosure.
