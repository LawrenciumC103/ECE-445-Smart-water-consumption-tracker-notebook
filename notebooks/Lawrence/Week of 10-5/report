## Week of October 5, 2026 — first CAD assembly and ESP32 bring-up

Date: October 5, 2026 (week beginning)

Objectives: Present the design at review, submit component and second-round PCB orders, build an initial mechanical assembly model, revise the controller power path, and begin Arduino development on an available ESP32-S3 board while the sensors are still in transit.

Accomplishments and observations:

- I listed and submitted parts using my.ece and the TA ordering form, checking self-service stock as another source for common components. At design review, we received feedback to test how the four load cells respond to off-center weight and to calibrate the assembled structure rather than relying on an individual cell's nominal specification.
- I revised the controller schematic and PCB for the second ordering round, adding the discussed fuse and power-selection/protection change for the USB and external power inputs. The goal is to permit USB programming without an uncontrolled connection between the USB-derived 3.3 V path and the separate power PCB. I submitted the modified layout. A fuse can limit a fault but does not by itself isolate two supplies; the revised power path must be checked against its schematic and later verified on the populated board.
- I obtained a second-hand ESP32-S3-WROOM development board and selected “ESP32S3 Dev Module” in Arduino IDE. In this setup it enumerated on COM5. With Serial Monitor at 115200 baud, I observed the boot banner `ESP-ROM:esp32s3-20210327` and periodic `alive`/uptime output after upload; the board indicators showed activity during programming. This checks USB enumeration, flashing, and execution of a small sketch on that development board. It does not test our custom PCB or any absent sensor.
- I made the initial Onshape assembly shown in Figure 3. It places a floating bottle platform above four intended sensor positions, with a fixed base, two side uprights, and an upper guide ring. The draft establishes the intended load path: the cells should carry vertical bottle weight while the ring limits lateral motion. I examined support and platform clearance conceptually. At this stage neither printed dimensions nor load-dependent deflection had been checked.
- I began separating hardware settings from mass-event decisions in the Arduino C++ sketch. `BoardConfig.h` records the intended GPIO map (HX711 DOUT on GPIO4 and SCK on GPIO5; I²C SDA/SCL on GPIO8/9) and leaves the peripheral-enable flags off until each device is connected. `DrinkLogic.h/.cpp` holds the settling window, baseline, lift, removal, and refill decisions. I exercised example inputs on the programmed ESP32, keeping the generated mass/count values distinct from physical measurements.

Design decisions and engineering record: The intended HX711 mode is channel A at gain 128 and approximately 10 samples per second. The early software polls every 100 ms, filters with a median of five readings, and requires a five-second window with at least 40 readings and no more than a 25 g central spread before accepting a plateau. A settled decrease from 30 g through 350 g counts as a removal; a refill changes the baseline without adding to the removed total. These are initial values for software development, not thresholds established from load-cell noise data.

The planned calibration relation is: estimated mass (g) = [raw HX711 count − unloaded tare count] / [fitted slope (counts/g)]. The slope may be positive or negative and must be measured with known masses after assembly. Using several calibration masses can help fit that relation, but it cannot correct a repeatable error caused by changing the load position. No physical HX711 conversion or sensor-accuracy result was available this week.

Code provenance and test scope: AI assistance was used to draft and reorganize portions of this Arduino C++ code. I reviewed the mapped pins and initial decision rules for the intended hardware and ran upload/serial checks on the development board. The example counts and mass changes are simulated inputs to logic, not readings from the four cells. Listings 1 and 2 are the annotated code files associated with this entry.

Design-review feedback and meeting note: There was no separate TA meeting this week. The design review highlighted off-center loading and assembled-system calibration; those concerns will govern the physical test setup once the cells and HX711 are available.

Evidence:

- Figure 3 (attached): initial Onshape assembly of the fixed base, two supports, guide ring, and floating platform. This is a draft CAD design
- Listing 1 (attached): `BoardConfig.h`, identifying GPIO, polling interval, initial thresholds, and disabled peripheral flags.
- Listing 2 (attached): `DrinkLogic.h/.cpp`, identifying `StableWindow::add` for filtering/settling and `Tracker::accept` for baseline, removal, and refill decisions.
- Updated .sch and .pcb files for main esp32-s3 mcu pcb board, adding power protecting switch between usb-c input and chip. 
