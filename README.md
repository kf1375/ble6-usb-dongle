# BLE 6.0 USB Dongle

A compact nRF54LM20A USB dongle for Bluetooth LE Channel Sounding and Periodic Advertising with Responses (PAwR) development. The 44 × 22.2 mm four-layer board combines native USB, an RP-SMA antenna jack, UART and a Tag-Connect SWD interface.

![Component side of the dongle with USB on the left and RP-SMA on the right](images/pcb.png)

| Hardware | Files |
|---|---|
| PCB | [KiCad 10 project](ble6-usb-dongle-pcb/ble6-usb-dongle.kicad_pro) · [Schematic](ble6-usb-dongle-pcb/ble6-usb-dongle.kicad_sch) · [Design notes](ble6-usb-dongle-pcb/README.md) |
| Fabrication | [Gerbers and drills](ble6-usb-dongle-pcb/ble6-usb-dongle-gerbers.zip) · [Bill of materials](ble6-usb-dongle-pcb/BOM.csv) |
| Enclosure | [Assembly guide](ble6-usb-dongle-case/README.md) · [Base](ble6-usb-dongle-case/Base.3mf) · [Lid](ble6-usb-dongle-case/Lid.3mf) · [STEP assembly](ble6-usb-dongle-case/Fit.step) |

## Assembly

Leave J4 unpopulated for the closed case. For USB power, fit U4 and leave JP1 open. Disconnect USB before applying regulated 3.3 V through J4.

| PCB seated in the base | Closed enclosure |
|:---:|:---:|
| ![Board in the printed base](ble6-usb-dongle-case/Tray-fit.png) | ![Assembled dongle](ble6-usb-dongle-case/Assembly.png) |

**Prototype status** — Hardware files only. Firmware, RF matching and physical enclosure fit still require validation. Review the [fabrication notes](ble6-usb-dongle-pcb/README.md#before-fabrication) before ordering.
