# BLE 6.0 USB Dongle

A compact nRF54LM20A USB dongle for Bluetooth LE Channel Sounding and Periodic Advertising with Responses (PAwR) development. The 44 × 22.2 mm four-layer board combines native USB, an RP-SMA antenna jack, UART and a Tag-Connect SWD interface.

![Component side of the dongle with USB on the left and RP-SMA on the right](images/pcb.png)

| Hardware | Files |
|---|---|
| PCB | [KiCad 10 project](pcb/ble6-usb-dongle.kicad_pro) · [Schematic](pcb/ble6-usb-dongle.kicad_sch) · [Design notes](pcb/README.md) |
| Fabrication | [Gerbers and drills](pcb/ble6-usb-dongle-gerbers.zip) · [Bill of materials](pcb/BOM.csv) |
| Enclosure | [Assembly guide](mechanical/README.md) · [Base](mechanical/Base.3mf) · [Lid](mechanical/Lid.3mf) · [STEP assembly](mechanical/Fit.step) |

## Firmware

[Firmware and Linux instructions](app/README.md) use nRF Connect SDK v3.4.3.
The PCB presents a standard USB Bluetooth LE controller. The nRF54L15 DK test build
uses HCI UART through the onboard debugger and requires Linux `btattach`.

## Experimental PAwR support on Linux

The [Linux and BlueZ lab](host/README.md) includes patches and QEMU tests
for PAwR advertising, direct synchronization and Periodic Advertising Sync
Transfer (PAST). Both roles have been tested over the air on an nRF54L15 DK.
See the [two-controller Linux test](host/peer/README.md) to try both roles.
The custom USB dongle still needs hardware testing. Channel Sounding
is outside the current firmware build.

## Assembly

Leave J4 unpopulated for the closed case. For USB power, fit U4 and leave JP1 open. Disconnect USB before applying regulated 3.3 V through J4.

| PCB seated in the base | Closed enclosure |
|:---:|:---:|
| ![Board in the printed base](mechanical/Tray-fit.png) | ![Assembled dongle](mechanical/Assembly.png) |

**Prototype status** — Both firmware targets have been built. USB enumeration, radio performance, RF matching and physical enclosure fit still require hardware validation. Review the [fabrication notes](pcb/README.md#before-fabrication) before ordering.
