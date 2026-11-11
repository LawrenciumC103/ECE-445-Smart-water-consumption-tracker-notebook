# ECE 445 Lab Notebook — Week of November 16, 2026

**Lawrence Cheng · Team 41 · Adjustable Smart Cup Base**  
**Reporting week** November 16–20, 2026

## V4 board assembly and individual work

This week I continued soldering the standalone V4 UI board while Shenyuan worked on her power board. My UI assembly work covered the separate interface PCB. The button and display connections still had to be brought into the working measurement setup one section at a time. I kept the assembled custom ESP32-S3 and the breadboard wiring as the reference for checking those connections.

I carried the outstanding peripheral assembly and integration work forward from the previous entry. The custom HX711 assembly and the transition from the accelerometer breakout remained part of that work. I treated each module as a separate bring-up step so that a soldering or wiring problem could be located before combining the boards. The working breadboard setup continued to give us a comparison for the new hardware.

For my UI board, the useful next evidence was a clear solder-side photograph and a record of the button and OLED checks. Shenyuan's corresponding evidence was the populated power board and its supply and charging measurements. I kept the two responsibilities separate in the assembly record.

## Longer settling window in the firmware

I updated and archived V17 of the application firmware to give the mass estimate more time to settle before accepting a plateau. The earlier source used a 5-second window and at least 40 filtered samples. I changed those settings to 8 seconds and at least 64 samples. At the intended 10 samples per second, the time requirement typically requires about 81 readings, so the sample minimum is an additional check when conversions arrive more slowly.

| Setting | Previous source | V17 |
| --- | ---: | ---: |
| Minimum filtered history | 5,000 ms | 8,000 ms |
| Minimum filtered sample count | 40 | 64 |
| Rolling-buffer capacity | 128 | 128 |
| Central spread limit | max(100 g, 1.5 × measured noise) | max(100 g, 1.5 × measured noise) |
| First-half/second-half drift limit | max(40 g, 0.5 × measured noise) | max(40 g, 0.5 × measured noise) |

The estimator first applies a median of five readings. It then compares trimmed means from the first and second halves of the rolling window to reject a moving mass estimate. The central spread limits jitter, and a trimmed mean gives the plateau mass. The longer history gives those checks a longer observation interval. A confirmed bottle lift clears the window, so the returned bottle has to establish fresh history.

I kept the measured-noise guard in the event decision. The development removal threshold was max(100 g, 2 × measured noise), with a 1,500 g upper step limit. Display smoothing ran separately from calibration and event estimation. These settings made the firmware more conservative about committing a change, while the actual weighing error still depended on calibration, wiring, and the mechanical load path.

The longer window also added response delay. A fresh 8-second window exceeded the project's 2-second response target. I recorded V17 as the current bench profile and kept response time and small-removal performance on the remaining validation list.

## Code files and software checks

I updated BoardConfig.h, DrinkLogic.cpp, BenchTests.cpp, and App.cpp. BoardConfig.h held the new timing and sample-count settings. DrinkLogic.cpp documented the longer estimator interval. BenchTests.cpp used the configured duration in its fixed-input test. App.cpp identified the new build in its serial boot banner.

I prepared complete sketches for the two wiring arrangements so that the code attachments included every required local header and source file.

| Profile | Accelerometer wiring | Boot identifier |
| --- | --- | --- |
| Breadboard and standalone UI integration | Shared OLED/accelerometer bus on SDA8 and SCL9 | CUP_UI_V17 |
| Archived Rev B carrier | Separate accelerometer bus on SDA6 and SCL7 | CUP_CARRIER_B_V17 |

Both profiles used HX711 DOUT4/SCK5, OLED SDA8/SCL9, and active-low buttons on GPIO15/16/17. The shared-bus profile matched our documented breadboard arrangement. The carrier profile required its dedicated accelerometer wiring.

I ran the existing driver/calibration and application checks against both profiles, plus regression checks for the new timing. The generated-input cases covered the 8-second acceptance boundary, the minimum sample count, several processing rates, rolling-buffer operation, clock rollover, drift rejection, an isolated spike, and lift/return behavior. The event checks also exercised one accepted removal, repeated readings of the same plateau, refill, and pause/resume behavior. The result logs and the runner were included with the source files.

Those software checks established the behavior of the updated code with generated readings. The remaining firmware verification was an ESP32 target build and an upload to the assembled controller, followed by recorded measurements on the physical system.

## Mechanical fit and measurement accuracy

I consolidated the compact Rev W-style CAD work into the assembly documentation. The selected mechanical release retained the rounded base and plate, matched the four load-cell pockets to the underside reliefs, and used the tighter dowel fit selected after the loose-print feedback. The base and plate used the archived 76 × 76 mm seat pattern. The separate carrier PCB measured 100 × 100 mm and used the 104 × 104 × 19 mm electronics bay.

The dowel revision used 5.05 mm nominal bores, based on treating the loose print as Rev W's 5.10 mm model and the earlier tight model as 4.90 mm. The release included a 5.00/5.05/5.10 mm coupon for checking that choice with our actual pins. This fit assumption still needed confirmation on the print.

I also carried forward the earlier screw-interference finding. The bottle and floating plate had to transmit force through the load cells, with enough clearance around the frame, sensor housings, and wiring. Shorter secured bridge wiring and sound solder joints were part of the integration work, together with checking the load path before changing calibration coefficients.

The previous measurements had shown deviations on the order of 100 g. I kept that result as the accuracy issue to resolve. The longer settling window did not establish a new numerical accuracy result. A new comparison still required verified reference masses, saved calibration coefficients, repeated placements, and a removal log within the intended 1–3 kg gross-load range.

We uploaded the following version 6 CAD print files with the project documents. These were our most polished, nearly finalized mechanical files for the base and supports, floating plate, and top ring.

| Uploaded file | Assembly part |
| --- | --- |
| `ver6 team 41 base and support.gcode.3mf` | Base and supports |
| `ver6 team 41 floating plate.gcode.3mf` | Floating plate |
| `ver6 team 41 ring.gcode.3mf` | Top ring |

## Power-board and system integration follow-through

Shenyuan continued her power-board assembly while I worked on the standalone UI. I carried the midpoint feedback into the test record by separating USB-only input to the power PCB, battery-only operation, and charger USB with the battery connected. The evidence needed for those cases included the load-supply voltage, charging indication or current, and controller behavior when charger USB was inserted or removed.

The original controller's LD1117 output was connected directly to its 3.3 V rail. Its external-power connection therefore still required a verified isolation or source-selection arrangement. I kept that point in the integration checklist alongside the firmware and UI work.

The remaining combined-system work was to finish inspecting the populated sections, check their continuity and supply rails, exercise the UI with the custom controller, and transfer the measurement chain into a shorter secured harness or the populated carrier. The final accuracy and power claims depended on those recorded bench checks.

## Mock demonstration and mock presentation

We attended the mock demonstration and the mock presentation. We received feedback on how to explain our development process and organize the presentation for the final demonstration. We used that feedback to refine how we described the system, the work leading to the current prototype, and the evidence supporting our results.

## Files attached and evidence still to upload

| Material | Notebook attachment or remaining evidence |
| --- | --- |
| Complete V17 sketches | Attached under firmware/breadboard_v17/CupBaseDemo and firmware/carrier_rev_b_v17/CupBaseDemo. Each contains its .ino, .h, and .cpp files together. |
| V17 changes and host checks | Attached under validation, with the change notes and patches at the package root. |
| Current standalone V4 UI project | Upload the actual .kicad_sch, .kicad_pcb, .kicad_pro, and any custom symbol/footprint libraries used for this board, plus a readable schematic PDF. |
| Version 6 CAD print documents | our final, most polished version as `ver6 team 41 base and support.gcode.3mf`, `ver6 team 41 floating plate.gcode.3mf`, and `ver6 team 41 ring.gcode.3mf`. |

The exact V4 UI/power source files and new bench logs were the remaining project records needed alongside this entry. 
