## Week of November 2, 2026 — custom-controller bring-up, calibration, and system integration

Date: November 2–6, 2026

Objectives: Bring the assembled custom ESP32-S3 controller, power PCB, load cells, HX711, accelerometer, and OLED together into a working prototype. Document calibration and physical measurements, check the application source files, and prepare the integrated system for the Tuesday progress demonstration.

Accomplishments:

1. Custom ESP32 controller assembly and power-board integration

I completed the soldering and bring-up of our first-version custom ESP32-S3 controller PCB. The assembled board was tested and ran the application with the connected peripherals. This moved the working prototype onto our own controller hardware. The Arduino IDE's generic ESP32-S3 board selection was the software target used to program the custom board.

Shanming completed the power PCB. We then integrated her power board with the controller and sensing/display hardware. The connected system operated from the battery/power PCB with the controller's USB cable disconnected. This demonstrated battery-powered operation of the connected prototype; battery endurance, charging performance, and regulator source isolation were separate checks.

We also reviewed the V1 controller's USB and external-power connections. Its LD1117 output is directly connected to the controller's 3.3 V rail, so there is no existing jumper that selects between the two sources. We identified regulator-output isolation as a remaining hardware issue. The working board was not documented as having received that rework.

2. Breadboard integration of the measurement and display chain

I worked on the wiring and firmware integration connecting the four half-bridge load cells through the HX711 to the custom ESP32-S3, with the ADXL345 accelerometer and UCTRONICS OLED on the breadboard. The controller and power PCBs were assembled, while the peripheral interconnections remained on the breadboard. The sensing, display, and application functions worked together in this configuration.

The current breadboard firmware used the following connections:

| Interface | GPIO / connection |
| --- | --- |
| HX711 DOUT / PD_SCK | GPIO4 / GPIO5 |
| OLED and ADXL345 shared I²C bus | SDA GPIO8 / SCL GPIO9 |
| Three active-low interface buttons | GPIO15 / GPIO16 / GPIO17 to GND |
| Peripheral supply and reference | Regulated 3.3 V and common GND |

I kept this working breadboard pin map separate from the later carrier-board proposal, which assigns the accelerometer a dedicated I²C bus. We also investigated the earlier situation in which connecting both a development board and the custom controller to the same peripheral stopped communication even with only one board powered. An unpowered board can still load the connected signal lines; the unused controller's signal connections need to be disconnected as well.A

3. Physical calibration and live mass measurements

We calibrated the physical load-cell/HX711 system and recorded video of the calibration process. The workflow tared the unloaded permanent platform, collected readings with known added masses, fitted the conversion, and then displayed live measurements in grams. The calibration commands included `cal tare`, repeated `cal point <grams>`, `cal fit`, and `cal show`. Each point used the total known mass added above the tared platform, rather than only the most recent increment.

The conversion used the tare-subtracted HX711 counts and fitted counts-per-gram slope. The firmware retained robust capture statistics and checked that a capture contained enough fresh readings. I also worked through the calibration timing problem addressed in the V15 source changes: a timestamp taken before starting a capture could be interpreted as a very large elapsed time. Refreshing the loop time and rejecting stale caller timestamps prevented that immediate timeout path.

The saved V16 source retained this correction and used approximately 12 seconds for a normal tare/reference capture, with an extension when samples were missing. Calibration and saved application data remained compatible across normal uploads. The physical calibration and measurement recordings demonstrated operation, but did not establish a repeated-trial accuracy result. Calibration quality, mounting repeatability, and independent reference-mass checks remained priorities.

4. Water-removal tracking and OLED interface

We recorded the system measuring actual load changes and tracking cumulative water consumption. The application converted calibrated readings into current mass and compared settled plateaus to identify a qualifying removal. An accepted decrease increased the cumulative removed-water estimate once; returning or adding mass was treated as refill rather than additional consumption.

The interface distinguished current mass in grams, the most recent accepted removal, and the cumulative total. For water, the displayed volume used the approximate relation of 1 g to 1 mL. This is an estimate of water removed from the bottle; the scale cannot distinguish drinking from pouring or spilling.

I continued the OLED and button integration, including the mass/diagnostic view, pause/resume control, goal and reminder settings, and guarded total reset. The V16 layout kept the large numbers within the blue region of the fixed two-color OLED and separated the latest removal from the saved cumulative total. Its development settings used a 100 g minimum removal threshold with an additional measured-noise guard and at least five seconds of settling. Those settings were not evidence that the original smaller-removal target had been met.

5. Mechanical and PCB follow-through

Mechanical work supported the weighing tests rather than driving another large CAD iteration. We checked the floating platform's load path, including the screw-head interference identified during earlier integration, so the frame would not bypass the load cells. The existing printed assembly provided the platform for the calibration and measurement work.

I also reviewed the HX711 and ADXL343/ADXL345 carrier alternatives, connector access, and component sourcing. The editable projects and fabrication packages included Gerbers and drill files, and the purchasing form used the updated lab template with spare quantities. These were design and procurement deliverables; the working demonstration still used the breadboard wiring and purchased sensor/display modules. The proposed carrier and controller power-isolation changes were not counted as assembled hardware.

Progress demonstration: Tuesday, November 3, 2026, at 10:15 a.m. The prepared demonstration covered the soldered custom controller, Shanming's power PCB, physical calibration, live gram measurements, and cumulative water-removal tracking. The calibration and measurement videos provided supporting records of the working setup.

Associated evidence and upload checklist:

| Material | Purpose / status |
| --- | --- |
| `Lawrence_ECE445_Notebook_Week_Nov02_2026.md` | Weekly integration and demonstration-preparation entry. |
| Photographs of the assembled V1 controller and power PCB | Record the completed hardware and distinguish it from the remaining breadboard connections. Controller soldering: Lawrence; power PCB: Shanming. |
| Calibration video recording(s) | Record the physical tare/reference-load procedure and resulting live readings. Available from our bench work. |
| Gram-measurement and water-consumption video recording(s) | Record actual load changes, current mass, and cumulative tracking. Retain the original recording filenames when attaching them. |

Source-file check: The saved V16 archive contained all 14 runtime sketch/header/source files listed above, and every quoted local include resolved within the sketch folder. No missing local source dependency was found. The previous weekly entry listed only `App.h` and `App.cpp`; the complete firmware archive covers the supporting modules that also need to accompany this integration record. The eight V16 changed files depend on one another, so copying only `UserInterface.cpp` is insufficient. This file check did not establish which attachments had already been submitted to the course notebook or repository, or which exact revision appeared in each video.

Remaining work centered on repeating reference-load and removal trials, improving calibration and noise performance, securing the breadboard harness for the demo, resolving the controller power-source connection, and transferring the working interfaces to the custom peripheral hardware as it became available.
