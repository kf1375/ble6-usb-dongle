# BLE 6 dongle · enclosure

![Assembled case, top view](Assembly.png)

## Print one base and one lid

Use Base.3mf and Lid.3mf, or the equivalent STL files, in millimetres at 100%. The 3MF files contain geometry only. Both parts are already exterior face down, cavity up. Keep that orientation. Each part measures 48 × 30.8 × 5.2 mm. The assembled shell is 10.4 mm thick excluding screw heads and antenna jack.

For a first FDM print try PETG, a 0.4 mm nozzle, 0.20 mm layers, 3 perimeters, 5 solid top and bottom layers and 20% infill. Start with supports off and check the slicer preview. Use a clean, flat bed and remove any first-layer flare around the openings. The previews use illustrative colors.

## Assembly

1. Dry-fit four M2 × 8 mm thread-forming screws for plastic with low-profile heads about 3.8 mm across. Test a pilot before committing the full set. The base has 2.4 mm clearance holes, the lid has 1.7 mm blind pilots 4.1 mm deep. Nominal engagement is 2.8 mm. Use a hand driver and stop at light contact.
2. Remove the antenna and unplug the dongle. Check solder tails and shell tabs against the 2.8 mm clearance below the PCB. Seat the board component side up on the six ledges. USB goes left and RP-SMA goes right as in the picture. The inside pocket is 44.7 × 22.9 mm for a 44 × 22.2 mm board. The nominal vertical gap between stops is 1.85 mm.
3. Lift the board out for the legged Tag-Connect probe so its latches have room underneath. Access JP1 with the lid removed.
4. Lower the lid over the jack. The narrow end opening fits USB and the full-height open slot surrounds the RP-SMA jack. Make sure both light holes align and the seam closes without forcing it. Install the screws from the base diagonally in stages. Hold the jack body while attaching the antenna.
5. Leave J4 unpopulated for this enclosure. The PCB retains the four plated holes. The lid is solid over J4 and has no polarity marks. The KiCad BOM still lists J4, so omit it during assembly. This fit check uses the 0402 board with 35 component models and the four J4 holes. Copper routing and silkscreen are omitted from the mechanical STEP.

![Board seated in the base](Tray-fit.png)

## Editing and fit checks

Base.sc and Lid.sc are separate editable SolidCraft designs. Fit is the per-side pocket clearance, Skin is the floor or roof thickness, ScrewPitch is the longitudinal fastener spacing, and Bore is the diameter for each half. Change shared dimensions in both designs. Lid also has Light and Port controls. Recheck the supports and openings after edits.

The individual STEP files use print orientation. Fit.step combines the housing and KiCad electronics for inspection. Place the base at Z = −4.4 mm. Rotate the lid 180° about X and translate it to Z = 6.0 mm. The board underside is Z = 0. The electronics model is centered by translating the KiCad STEP by (−145, +105.15453, 0) mm.

Both exported STEP parts passed solid validity and intersection checks against the electronics, with zero common solid volume. Both STL and 3MF meshes passed closed-volume and screw-axis checks. No physical print or test fit has been performed. Check your actual connector tolerances, antenna collar, solder height, screw fit, LED visibility and host USB recess on the first print. This is a vented housing with exposed interfaces. The case does not seal the board.

## SolidCraft assembly

Open BLE6-Assembly.sc for the complete unit. The base is grounded. The lid and populated PCB are independently selectable components. Use the saved exploded views **Service view** for vertical separation and **Overhead layout** to see all three from above. Return to the assembled view to check fit. The print fasteners are not modeled.

The file embeds copies of the solids. Changes to the individual parametric designs or the electronics do not automatically propagate. The STEP reader adjusted small edge tolerances and extended spline patches to their trims. Reopening the assembly reported zero feature errors and 173 closed bodies.
