# BLE 6 USB dongle

Open ble6-usb-dongle.kicad_pro in KiCad 10. This routed 44 × 22.2 mm four-layer engineering draft with 2 mm corner radii has a single external antenna port. USB-A faces left and J2 faces right, both centered 11.1 mm from each long edge. The Nordic matching network feeds J2 directly. L3, C10 and J2 share a straight RF centerline. The /RF trace is 0.300 mm wide throughout. Ground stitching follows the perimeter through all four corners and flanks the RF feed. The board contains 121 GND vias, including perimeter and interior stitches with 0.50 mm diameter and 0.25 mm drill. Spacing varies around the connector pads and holes.

J2 is DreamLNK SMA-KWE901 (C914553), a through-hole RP-SMA jack. The project-specific _A1 footprint maps the center pin to pad 1 and the four shell contacts to pad 2. Preserve that mapping when refreshing libraries. Fit a separate 2.4 GHz 50 Ω RP-SMA plug antenna with a socket contact. Check host clearance, connector support under torque and antenna fit. Verify the feed and launch with the actual stackup and a VNA. Calibrate ranging with the final host, enclosure and antenna. No hardware testing has been done.

U2 uses the TI TLV74333PDBVR (C408972), a 300 mA regulator in SOT-23-5. Pin 3 EN connects to USB +5 V and pin 4 is NC. C13 and C14 are vertical 2.2 µF 16 V 0603 capacitors (C23630). Check effective capacitance, USB inrush, peak current and temperature at full load. See the [TI datasheet](https://www.ti.com/lit/ds/symlink/tlv743p.pdf).

Use BOM.csv for the 34 fitted parts. JLCPCB Tools uses jlcpcb/project.db and LCSC Manager imports are under libs/lcsc. Keep the library tables and local models with the project. All 36 footprints reference local 3D models. The enclosure assembly includes the 0402 layout with J4 unpopulated. Source U1 QGAA separately. Check the provisional C5–C7 X5R parts against the X6T reference. Verify stock and pricing before ordering.

Use the onboard SoC for PAwR advertising, response collection and Channel Sounding initiation. Start with USB CDC ACM for commands and results. These are firmware goals. No firmware or OS Bluetooth driver is included. The installed nRF Connect SDK 3.4.3 nrf54lm multirole library exports both sdc_support_le_periodic_adv_with_rsp and sdc_support_channel_sounding_initiator_role_central. Validate controller configuration, peer compatibility, scheduling and ranging under USB traffic before relying on concurrent use.

## Indicators

| Mark | Parts | Connection |
|---|---|---|
| PWR | D1 KT-0603G and R3 1 kΩ | Green, on with +3V3 |
| USR | D2 KT-0603R and R4 1 kΩ | Red, active high on USER_LED, P1.09 (U1 pin 24) |

Both LEDs return to GND. Configure P1.09 as a push-pull output initially low. P1.00 is unused. D1 is on the upper edge and D2 on the lower edge. The user LED uses P1.09 as GPIO, so leave the alternate TAMPC ASI[1] function disabled. No firmware is included. Check visibility and current on a prototype, especially green at minimum supply. The top view shows unpowered package models.

Both project LED footprints use pin 1 for the cathode. D2 uses the _KA footprint with catalog pads renumbered to preserve the physical cathode position. Its cathode faces right and D1's faces left in the overhead view with USB on the left. Retain the project mapping and check assembly rotation before release.

## UART header

Viewed from the component side with USB on the left, the four male through-hole pins of J4 (XFCN PZ254V-11-04P, LCSC C2691448) run left to right at 2.54 mm pitch. Their centers are 2.40 mm from the upper edge, with the row centered directly above J3 at X = 154.75 mm. Use a 3.3 V logic adapter with TX and RX crossed. Power the board from USB or regulated 3.3 V at J4.1, one source at a time.

| Pin | Mark | Signal |
|---|---|---|
| J4.1 | 3V3 | Regulated 3.3 V input, directly connected to the system rail |
| J4.2 | TX | P0.06, dongle TX |
| J4.3 | RX | P0.07, dongle RX |
| J4.4 | GND | Ground |

### Power selection and JP1

Leave JP1 open by default. USB powers U2, then U4 (LM66100DCKR), then the +3V3 rail. C14 remains directly on U2's output. U4 CE connects to VOUT for reverse-current blocking. The board-specific symbol models unused open-drain ST as passive for the direct ground connection specified in [TI's datasheet](https://www.ti.com/lit/ds/symlink/lm66100.pdf), pin 5. NC stays open.

For external power, unplug USB and connect regulated 3.3 V to J4.1 and ground to J4.4. Never apply 5 V to J4.1. Disconnect the external supply lead when powering from USB because J4.1 is live then.

JP1 is a normally open solder bridge without a paste aperture. With all power disconnected, bridge JP1 for USB-only bypass of U4. Remove the bridge before applying external power. Verify reverse leakage, startup, rail voltage and peak load on hardware.

## SWD programming and debugging

J3 uses Conn_ARM_SWD_TagConnect_TC2030 and the TC2030-IDC-FP pattern with four latch holes and three alignment holes. Use a matching legged cable. With USB on the left, the pin 1 marker is at the lower left. The row closest to the board edge is 1, 3, 5 from left to right. The other row is 2, 4, 6.

| Pin | Connection |
|---|---|
| 1 | +3V3 target voltage reference |
| 2 | SWDIO |
| 3 | Active-low reset |
| 4 | SWDCLK |
| 5 | Ground |
| 6 | SWO left unconnected |

Power the board from USB or regulated 3.3 V at J4.1, one source at a time. J3 is a contact pattern with no paste or fitted part. The STEP model represents the contact lands only. Verify the cable pinout, actual latch access and clearance with the external antenna fitted before production. See the [Tag-Connect drawing](https://www.tag-connect.com/wp-content/uploads/bsk-pdf-manager/2019/12/TC2030-IDC-Datasheet-Rev-B.pdf).

## Architecture cost

Public USD listing samples checked 2026-12-14. Per dongle for the radio and USB bridge only. Different sellers and catalog snapshot dates apply. Shipping, duties, PCB, assembly, antenna, passives, protection, regulator, crystals and connectors are excluded. Confirm stock and local prices when ordering.

| Architecture | 1 | 100 each |
|---|---:|---:|
| nRF54LM20A native USB | $5.37 | $4.0486 |
| nRF54L15 + CH340C | $4.99 | $3.6924 |
| nRF54L15 + CP2102N | $9.53 | $6.5457 |

Sources include [LM20A](https://www.digikey.com/en/products/detail/nordic-semiconductor-asa/NRF54LM20A-QGAA-R7/27685504), [L15](https://www.digikey.com/en/products/detail/nordic-semiconductor-asa/NRF54L15-QFAA-R/24773448), [CH340C](https://www.lcsc.com/product-detail/C84681.html) and [CP2102N](https://www.digikey.com/en/products/detail/silicon-labs/CP2102N-A02-GQFN24R/9863479).

Native USB saves bridge area and supports custom USB device classes. The tradeoff is firmware responsibility for enumeration and recovery. The CH340C option saves about $36 per 100 units on the two ICs and gives an independent serial interface. SWD and UART header preserve debug access on the native design.

## Reference and verification

The radio core, local lands and matching values derive from Nordic’s [QGAA reference package](https://www.nordicsemi.com/Products/nRF54LM20A/Reference-layout), nRF54LM20B-QGAA, 4-layer config 1 rev 1.0, 2026-11-17. This design uses the A variant. See the [shared QGAA pin table](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/chapters/pin.html-qfn52). Pin 50 is labeled P1.24 per that table and left unused. The imported B layout called it P1.26. Verify the exact ordered silicon revision, exposed pad, keepouts and RF return vias against Nordic's current A guidance. The outline, pours, some ground vias, USB, power, UART routing and RF launch differ from the reference.

ERC and schematic parity passed. The project rules pass after zone refill. Review mask gaps, thermal vias and legend against JLCPCB requirements before ordering. Prototype testing is still required. Run these from the project directory after edits.

```sh
kicad-cli sch erc --exit-code-violations -o erc.rpt ble6-usb-dongle.kicad_sch
kicad-cli pcb drc --refill-zones --schematic-parity --exit-code-violations -o drc.rpt ble6-usb-dongle.kicad_pcb
```

## RF feed and order settings

Specify [JLC04161H-7628](https://jlcpcb.com/impedance), four layers, nominal 1.6 mm, outer 1 oz and inner 0.5 oz. Request 50 Ω single-ended impedance control for the F.Cu grounded coplanar feed to J2, referenced to In1.Cu GND. Ask JLCPCB to confirm the final width and gap before fabrication. Specify the USB pair on this same stackup.

| Layer | Thickness in mm | Relative permittivity |
|---|---:|---:|
| F.Cu and B.Cu, each | 0.035 | |
| 7628 prepreg, each | 0.2104 | 4.4 |
| In1.Cu and In2.Cu, each | 0.0152 | |
| FR4 core | 1.065 | 4.6 |

The listed copper and dielectric layers sum to 1.5862 mm before solder mask. The model uses mask Dk 3.8, 0.01524 mm over copper and 0.03048 mm in the gap with a 0.025 mm shoulder. It assumes [25 µm total top width reduction from etching](https://jlcpcb.com/blog/sma-connector-rf-pcb-design) for signal and ground edges, not verified production dimensions.

Run python3 rf50.py with NumPy and SciPy. The two-dimensional quasi-static finite element calculation solves the cross section once with dielectrics and once in vacuum. It computes Z0 = 1/(c √(C C₀)) using capacitances per unit length. A 0.300 mm drawn trace and 0.191 mm edge clearance on both sides give 49.99 Ω at mesh n=40. Rectangular copper gives about 48.94 Ω at n=24. Precision indicates numerical convergence only.

The KiCad width rule covers /RF. The F.Cu rule area fixes the filled ground edges along the straight feed. The rule area starts at x=156.6 mm. Check the transition at C10 and the J2 launch separately. The matching network layout differs from Nordic’s reference. The connector pad has its own clearance. The 2D result excludes those transitions, vias, the connector, component parasitics and manufacturing variation. Verify the launch and matching on hardware.

## USB data routing

Request 90 Ω differential control for the F.Cu USB90 pair above In1.Cu ground on JLC04161H-7628. The coupled geometry uses 0.237 mm width per trace, 0.163 mm edge gap (0.400 mm pitch) and 0.150 mm nominal clearance to the outside ground pours. The TVS and USB plug share a centerline. Around their widely spaced pads, the traces use 0.344 mm width for a nominal 45 Ω single-ended breakout. The USB90 net class contains the routing defaults. Local rules constrain trace widths and minimum trace-to-trace spacing, with 0.0001 mm allowance for diagonal grid rounding.

Run python3 usb90.py alongside rf50.py with NumPy and SciPy. This uses the same dielectric, plating, mask and etch assumptions as the RF calculation. The half-section odd-mode solve sets the symmetry plane to zero potential. Differential impedance equals twice the odd-mode impedance. The nominal result is 90.01 Ω at mesh n=44 and 89.98 Ω at n=30. With rectangular copper it is approximately 87 Ω. Confirm the fabricated geometry and impedance with JLCPCB.

The 2D estimate applies to a uniform pair. Connector and IC lands, the ESD array, fanout, tuning bend and local ground changes are discontinuities. The USB_P and USB_N track segments sum to 25.401 mm and 25.940 mm respectively, excluding package delay. Both routes stay on the top layer without vias. L2 ground covers both full trace widths after zone fill. Confirm performance on a prototype.

## Before fabrication

The [fabrication ZIP](ble6-usb-dongle-gerbers.zip) contains nine Gerber X2 layers, the Gerber job file and separate plated and non-plated metric drills. Use the same absolute origin for all files.

- Confirm mask dams and opening-to-copper clearance with the fabricator. A separate 0.09 mm mask clearance check flags several locations. Review the 0.8 mm legend and thin strokes for clipping.
- Confirm via filling and stencil coverage for the 16 plated holes beneath U1 pad 53. Confirm U1 sourcing separately.

- Confirm the specified stackup with the fabricator. Confirm 90 Ω differential USB, pair skew, return paths and 50 Ω antenna feed. Verify 0.10 mm clearance, 0.25 mm drills and exposed-pad via treatment with the assembler.
- Check connector edge placement, shell, clearances and antenna fit. Confirm USB inrush, ESD, regulator stability, capacitor DC bias and availability of 0402 parts. BOM.csv is a design BOM. Select qualified order codes before procurement.
- Cross-check the Nordic BOM. It calls for L1 Murata LQP03HQ2N7B02 and L2/L3 LQP03HQ2N0B02, high-Q C8/C10, NP0 RF capacitors with ±0.05 pF tolerance, R2 200 Ω 1%, X1 8 pF and X2 9 pF load. Validate internal crystal load settings in firmware.
- Bench-test power, the planned firmware recovery method, USB enumeration, RF matching, PAwR response loss and Channel Sounding bias over calibrated distances.

## Passive placement

R1–R4 and C1–C6, C11–C14 use imperial 0603 (1608 metric). The local footprints retain LCSC pad geometry and use local STEP models with simplified silkscreen. C7–C10, FB1 and L1–L3 use imperial 0402 (1005 metric) with project-local LCSC lands, 0.020 mm mask expansion and STEP models. Confirm RF performance with a VNA and retune the network on the assembled board. The nominal values are unchanged.

The new bypass and DC-DC placements differ from the Nordic reference. Before release, check effective capacitance under bias and temperature, DC-DC ripple, USB operation, crystal startup and radio performance on prototypes.
