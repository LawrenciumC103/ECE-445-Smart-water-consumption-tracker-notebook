# ECE 445 Lab Notebook — Week of November 9, 2026

**Lawrence Cheng · Team 41 · Adjustable Smart Cup Base**  
**Reporting week** November 9–13, 2026

## Midpoint demonstration and feedback

At the midpoint demonstration on Tuesday, November 3, at 10:15 a.m., we showed the TA and professor our working water-removal tracker. The printed fixture supported the bottle, the custom ESP32-S3 ran the application, and the OLED displayed mass and the cumulative removal estimate. Our power PCB was assembled, and the load cells, HX711, accelerometer, display, and controller were connected through the breadboard. That configuration let us exercise the modules together before soldering them onto the final carrier.

Calibration worked in our bench setup. The live demonstration focused on weighing and tracking water removal. The TA and professor asked for a clearer demonstration of how the power PCB charges the battery and directs power when USB and the battery are connected. They also asked us to improve the weighing accuracy. Deviations on the order of 100 g were too large for the intended small-removal measurements. Seeing the display respond confirmed the tracking workflow. Accuracy, battery charging, and operation across power-source changes still needed separate tests.

## Measurement evidence from the demonstration

I reviewed the recordings and paired two readable scale indications with the prototype's live mass field after transferring the same objects. The comparison uses instantaneous mass. The cumulative volume field tracks estimated water removal.

| Object | Separate scale | Prototype | Prototype minus scale |
| --- | ---: | ---: | ---: |
| Bottle | 527.4 g at 00:04.5 | 665 g at 00:16.0 | +137.6 g |
| Phone | 269.3 g at 00:24.3 | 300 g at 00:36.5 | +30.7 g |

These were static spot checks below the design-review operating range of 1–3 kg. The separate scale's calibration and the prototype's raw counts and fit were unavailable for these frames. The videos document measurement and display behavior. The next accuracy check needs verified reference masses, a recorded calibration fit, and repeated removals within the intended operating range.

[Measurement video](https://chatgpt.com/library?file_id=libfile_166de0b385a88191bf5e29343e0e09e6&account_id=personal) · [Long demo video](https://chatgpt.com/library?file_id=libfile_fba37459519c8191983f4587df7a6e56&account_id=personal) · [Timestamped crops and evidence index](https://chatgpt.com/library?file_id=libfile_2f62803a45808191884f665c5bd0d94f&account_id=personal)

## Batch 5 carrier and transition from the breadboard

I documented the final 100 × 100 mm Rev B combination-board release for assembly. The board provides sockets for the existing custom ESP32-S3 and OLED, onboard positions for the HX711 and accelerometer, a bridge connector, and the button and indicator circuits. Removable power and signal links let us disconnect a section and compare it with a known-working breakout. That lets us test each section during assembly and keep a working reference if the integrated board needs rework.

I checked the archived schematic, project, and routed board files against the final Batch 5 release for both accelerometer variants. The release records show zero KiCad PCB design-rule violations and zero unconnected pads. The JLCDFM record also shows zero warnings and zero danger findings for both archived Gerber ZIPs. Those results cover design and fabrication checks. Assembly, donor-chip condition, and powered operation still require bench checks. The standalone HX711 boards arrived with Batch 2 and assembly was still in progress. The UI board was ordered and awaiting delivery. I kept the breadboard setup as our reference while preparing to move first to a shorter jumper harness and then to the integrated carrier.

The two project folders are **Team41_Carrier_RevB_ADXL345** and **Team41_Carrier_RevB_ADXL343**. The ADXL345 matches the breakout type we were using on the bench. The ADXL343 is the alternate for the separately purchased bare chip. The fabrication receipt will identify which Gerber ZIP was submitted.

## Carrier firmware and wiring differences

I archived the complete carrier sketch separately from the V16 breadboard sketch documented in the November 2 entry. The carrier build identifies itself as **CUP_CARRIER_B**. It adds CarrierIndicators.cpp and CarrierIndicators.h and changes App.cpp, BoardConfig.h, OptionalTilt.cpp, and OptionalTilt.h. I kept all 16 runtime source files together and checked that each quoted local include resolved inside the sketch folder. The ADXL343 and ADXL345 release archives contain identical copies of the carrier firmware.

| Connection | V16 breadboard | Carrier Rev B |
| --- | --- | --- |
| HX711 DOUT / SCK | GPIO4 / GPIO5 | GPIO4 / GPIO5 |
| OLED SDA / SCL | GPIO8 / GPIO9 | GPIO8 / GPIO9 |
| Accelerometer SDA / SCL | GPIO8 / GPIO9, shared with OLED | GPIO6 / GPIO7, dedicated I²C bus |
| Three active-low buttons | GPIO15 / GPIO16 / GPIO17 | GPIO15 / GPIO16 / GPIO17 |

The carrier archive includes host checks for the application, indicators, and accelerometer interface. The next carrier test needs the target build and matching wiring. The bench sketch remains the reference while the accelerometer still shares the OLED bus. The optional sounder stays disabled until its branch is populated and checked.

## Assembly, CAD, and power follow-up

This week's hands-on focus was soldering and refining the CAD. I worked on the mechanical layout for a smaller, more portable assembly. I used the demonstrated fixture as the baseline and kept the floating plate's clearance, bottle centering, wiring exit, and access to the boards as the main constraints. The earlier screw interference showed how easily a support or fastener can divert force around the load cells. I planned to check that clearance under load before fitting a new calibration.

- **Assembly.** Continue populating the standalone HX711 and prepare the ADXL345 section. Inspect joints and check for solder bridges before powering each section. Use a suitable reflow process for the accelerometer's underside pads. Compare each assembled section with the corresponding working breakout before transferring it into the carrier.
- **Weighing accuracy.** Shorten and secure the bench wiring, especially the bridge-to-HX711 connections. Check zero and fixed-load variation before changing the fit. Then record verified reference masses, calibration coefficients, and repeated removal errors. Include a controlled 50 g removal after the firmware threshold and noise allow that test.
- **Power demonstration.** My teammate owns the power PCB. For the next demonstration, we plan to document USB-only input to the power PCB, battery-only operation, and USB input to the charger with the battery installed. We want to show the load supply, charging indication or current, and the controller's behavior when charger USB is inserted or removed. Use those results to guide the next power-board revision. The controller's USB programming connector is a separate path. The original V1 regulator output shares the 3.3 V rail, so external-power testing with that controller remains conditional on verifying regulator-output isolation.
- **Integration.** Preserve the known-working setup with a short, secured jumper harness while the combination board is pending. Move the HX711, accelerometer, and UI onto the final carrier one section at a time. Recheck connector and antenna clearance against the next CAD revision before closing the enclosure.

## Notebook attachments

| Attach | What it documents |
| --- | --- |
| Batch 5 native KiCad project matching the submission | The .kicad_sch, .kicad_pro, and .kicad_pcb files together with their local symbols, footprints, and library tables. Add Schematic.pdf for quick review. |
| Firmware_Carrier folder | Complete carrier sketch and archived host checks. Keep it separately labeled from the previously archived V16 breadboard sketch. |
| Midpoint snapshots and representative stills | Working fixture, controller, power board, and OLED response. The timestamped scale and OLED stills support the two static comparisons above. |
| Current CAD export and next bench logs when available | Add the compact CAD revision, close-up solder photos, calibration fit and removal log, and charging/source-transition results once each is recorded. |
