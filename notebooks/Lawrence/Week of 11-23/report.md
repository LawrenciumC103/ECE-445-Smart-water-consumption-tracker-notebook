# ECE 445 Lab Notebook — Week of November 23, 2026

**Lawrence Cheng · Team 41 · Adjustable Smart Cup Base**  
**Reporting week:** November 23–27, 2026

## Custom-board assembly and integration

I continued the peripheral assembly and integration work carried forward from November 16. I brought the custom ESP32-S3 controller, standalone UI board, HX711 measurement board, and load-cell combinator together and checked their connections module by module. Shenyuan handled the power PCB and battery subsystem. My work focused on the controller, sensing chain, interface, mechanical assembly, firmware, and combined-system testing.

The system moved off the breadboard to soldered custom PCBs connected through headers and jumper wires. The four nominal 5 kg load cells feed the passive combinator, which connects to our custom HX711 board. The controller is mounted on the 10 × 10 cm carrier with the bare ADXL345 populated. The external HX711, combinator, power, and three-button UI boards remain separate. The other measurement and interface footprints on the carrier are unpopulated; this is a modular custom-board assembly rather than a fully populated single-board implementation.

The shared-bus wiring used in the final integration is summarized below. Connector positions and board revisions should be cross-checked against the attached native board sources and assembly photographs.

| Connection at ESP32-S3 | Function |
| --- | --- |
| GPIO4 / GPIO5 | HX711 DOUT / SCK |
| GPIO8 / GPIO9 | Shared OLED and ADXL345 SDA / SCL |
| GPIO15 / GPIO16 / GPIO17 | Active-low B1 / B2 / B3 |
| Regulated 3.3 V and common ground | Module supply and signal reference |

## Electrical debugging

I checked continuity through the carrier headers and jumpers when the OLED and accelerometer were not detected. Having 3.3 V on the supply and idle I²C lines did not establish that the controller had a reliable signal connection. Correcting the solder/contact problem restored the OLED and ADXL345 readings.

The HX711 initially reported no valid data and repeated clipped conversions. I checked the thin load-cell leads, combinator joints, bridge connections, and HX711 host wiring. We restored valid raw readings after correcting the connections. I used the resistance relationships to identify the load-cell midpoint rather than assuming that wire colors established the bridge terminals. Waiting polls between normal HX711 conversions were distinguished from persistent clipping or missing data.

I also worked through intermittent USB/Serial Monitor connectivity. Power LEDs alone did not confirm USB data operation. The working Arduino configuration required the ESP32-S3 board selection, Hardware CDC and JTAG, USB CDC On Boot enabled, and the correct port after reset. Flash erasure and partition changes were avoided to preserve the saved calibration and settings.

## Mechanical and power integration

I continued using the polished version 6 mount and checked the floating plate, load-cell seats, slider adjustment, and dowel fit. Excessive rubber-band/slider tension interfered with the floating load path and produced approximately 80 g of variation. Reducing the clamping tension improved the mechanical freedom before further calibration.

The boards and headers fit within the electronics bay, but the connected wire bends add approximately 1–2 cm beyond the available height. The electronics therefore remain external, and the OLED is taped to the ring. A dedicated display holder and a shorter, better organized harness remain packaging improvements.

The power PCB switch provides physical on/off control. We used either the controller USB supply or the external power PCB supply at a time. The controller's LD1117 remains fitted; regulator-output isolation was not established by that operating procedure and remains a redesign concern.

## Supporting records

The photographs document the completed integration configuration and were collected with the later final-report evidence. They are assembly references rather than a dated record of every intermediate step.

- [Integrated assembly photograph](11-23_support/Final_Assembly.png)
- [Custom-board assembly overview](11-23_support/Final_Board_Panel.jpg)
- [Recovered module schematics and PCB sources](11-23_support/Team41_Module_KiCad_Sources.zip)

The next work was to finish firmware behavior checks, repeat calibration with a wider set of reference masses, and consolidate the final demonstration and report materials.
