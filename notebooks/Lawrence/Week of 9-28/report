## Week of September 28, 2026 — controller PCB and design document

Date: September 28, 2026 (week beginning; first PCB order submitted September 30)

Objectives: Attend the PCB review, investigate design-rule-check (DRC) warnings, submit the initial ESP32-S3 controller PCB, and complete the design document. Check local sources for small electronic and mechanical parts needed later in assembly.

Accomplishments and observations:

- I prepared the first controller schematic and PCB around an ESP32-S3-WROOM-1 module. The layout exposes GPIO for the HX711's digital clock and data, an I²C connection for the OLED and optional accelerometer, and connections for external buttons. Native USB data pins remain available for programming. The initial schematic contains U3, an LD1117S33TR regulator that derives 3.3 V from USB 5 V for bench use; the separate power PCB provides another 3.3 V source for the assembled system. I submitted this first controller revision for the September 30 PCB order.
- At the PCB review, I examined the outstanding DRC locations and discussed them with the TA before submitting the board. I checked the reported clearances, footprints, routing near USB and power, and access to the headers. The review helped distinguish fabrication concerns from warnings that required inspection of the relevant layout; it was not an electrical test of a manufactured board. Figures 1 and 2 identify the exact schematic and PCB revision ordered.
- I refined and submitted the design document. In particular, I made the main verification targets measurable: the proposed system supports a 1–3 kg total load and tests 50–300 g removals using known dry masses. Separate bottle fit and lift-and-return trials avoid treating an inconsistent pour as a scale measurement. I documented the four half-bridge cells and passive combiner feeding one HX711, the external display and buttons, and the distinction between required mass detection and optional accelerometer indication. I also clarified the test procedures, schedule, parts list, and load-cell delivery contingency.
- I checked SMD self-service inventory for parts that might be obtained locally and asked about machine-shop stock of approximately 3/16-inch dowel pins for the eventual ring assembly. I recorded the supplier lead time for the preferred SC928NB cell set as a procurement risk, with a backup to consider only if delivery prevents the planned integration schedule.

Design decisions and reasoning: Keeping the controller, power board, passive bridge combiner, and user interface separate gives us interfaces that can be inspected and brought up one at a time. USB-only power is useful before the battery board arrives, but the USB regulator output and the external 3.3 V output cannot simply be tied together. This power-path issue motivated a later controller revision. The bridge combiner keeps the four sensors in one measurement path, while the mechanical platform must transfer load to the cells without touching the fixed frame.

TA meeting notes: I asked which DRC warnings required layout changes before fabrication, how to inspect connector placement and copper clearance, and how the first and second PCB-order dates fit the integration schedule. The immediate result was a reviewed first-order layout and a specific power-path issue to revisit. No voltage, current, or load-cell response was measured during this session.

Evidence:

- Figure 1 (attached): first-order ESP32-S3 controller schematic, with U3, USB, power input, and signal headers identified.
- Figure 2 (attached): first-order controller PCB layout showing the ordered board outline, routing, and relevant DRC review areas.
- Submitted team design document, including the requirements and verification tables, bridge wiring figure, and procurement plan. The KiCad schematic identifies U3 as LD1117S33TR.
