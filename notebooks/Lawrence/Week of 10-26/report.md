## Week of October 26, 2026 — rubber-band slider development, sensor arrival, and assembly preparation

Date: October 26–30, 2026

Objectives: Develop a self-adjusting bottle restraint using rubber bands, compare printed anchor and slider designs, continue application-level firmware integration, and submit the buttons/indicator PCB for the additional October 29 fabrication round. Collect the first two PCB batches and stencils, gather the remaining SMD/self-service components, and begin assembling the complete load-cell-to-controller signal chain.

Accomplishments:

1. Rubber-band restraint design and printed trials

I added rubber-band return to the original friction-held sliders. Earlier fits were inconsistent: some moved too freely, while tighter versions needed repeated insertion before sliding acceptably. Elastic return separates the holding force from guide friction. I selected rubber bands over springs because they are easier to obtain, replace, and install without adhesive or separate spring retention.

I compared quarter-ring prototypes with one or two fixed anchors and an anchor on the moving slider. The paired-anchor arrangement worked better in initial handling trials. Its triangular band path takes up more band length than the single-anchor arrangement and provides a more symmetric pull. However, the band becomes slack if the moving anchor approaches the fixed anchors too closely.

The trial revisions kept the moving anchor radially outside the fixed anchors at the inward stop and extended the slider as needed for the approximately 60–100 mm bottle-size design target. The guide permitted insertion from outside, while an inward stop prevented the slider from escaping through the inner opening. I used a curved bottle-contact tip to improve contact with centered bottles of different diameters.

The first anchor posts were too short and too close to nearby walls for convenient band installation. I increased anchor height and retaining-cap overhang, reinforced the roots, and left room for multiple band wraps. I also explored recessed anchors and installation with the band side downward to improve appearance without blocking access.

These were qualitative handling observations; band force and load capacity were not measured. Further checks will cover return motion, band retention, and jamming at both ends of the intended bottle-size range. During weighing, the restraint must not support vertical bottle weight or connect the floating plate to the fixed frame.

Figure 7 (attached): Earlier quarter-ring prototypes, moving sliders, and rubber-band routing, showing the anchor clearances and paired-anchor arrangement discussed above.

2. Application integration — `App.h` and `App.cpp`

I continued the application layer connecting mass input, drink detection, and the interface. `App.h` exposes `CupApp::begin()` for initialization and `CupApp::tick()` for commands, mass acquisition, reminder timing, button actions, and display-state updates. Keeping this coordination in `App.cpp` separates scheduling from the individual modules.

`sampleOnce()` polls at a nominal 100 ms interval, accepts ready HX711 conversions, converts calibrated counts to grams, and calls the settling/event logic. A data gap longer than 600 ms clears the settling window. `reportEvent()` prints readable decisions, while `trace off` suppresses continuous diagnostics without stopping sampling.

A repeatable software integration check uses simulated mode: establish a 500 g baseline, change the simulated mass to 450 g, and then return it to 500 g, allowing about six seconds at each plateau. The expected behavior is one approximately 50 mL removal estimate, no repeated addition while mass stays constant, and no increase during refill. This exercises the normal filtering and event path with generated inputs. It does not establish load-cell accuracy or validate the custom PCB. The sequence remains a proposed check until its actual Serial Monitor output is recorded.

Listing 5 (attached): `App.h` and `App.cpp`, with comments identifying initialization, sampling, event reporting, and the main update loop. Firmware drafting used AI assistance; the integration work focused on the existing project modules rather than a separate demonstration-only implementation.

3. UI PCB completion and fabrication submission

I completed the buttons, OLED-interface, and indicator PCB and submitted its fabrication package for the additional Thursday, October 29 ordering batch. The two-layer board is 80 × 65 mm, within the 100 × 100 mm project limit. It includes three active-low buttons, two independently controlled indicator LEDs, and headers for regulated 3.3 V, common ground, I²C, button signals, and indicator outputs. The UCTRONICS OLED connects through a four-wire interface and mounts separately, avoiding an unverified mounting-hole pattern on the carrier.

The buttons use pull-ups so released inputs read HIGH and presses connect them to ground. Each LED has its own 330-ohm series resistor. The design relation is I_LED = (3.3 V − V_F) / 330 ohms, where I_LED is LED current in amperes and V_F is the actual LED forward voltage in volts. Brightness still needs checking after assembly. An optional buzzer-driver branch can remain unpopulated without interrupting the buttons, OLED connection, or LEDs.

The saved layout passed DRC with zero reported violations or unconnected pads, and schematic-to-PCB net assignments were checked. The submitted fabrication package included Gerbers, the board outline, and plated/nonplated drill files. Powered operation remains to be tested after assembly.

Figure 8 (attached): UI schematic and PCB layout, showing the three buttons, two LED circuits, optional buzzer branch, and labelled connectors.

4. PCB collection, components, and soldering preparation

I picked up the first- and second-batch PCB boards and their stencils and gathered the remaining available materials from the SMD/self-service inventory. I also placed additional component orders and coordinated the remaining deliveries with the team.

I prepared the controller assembly around its bill of materials and reference designators, keeping the two controller revisions separate because their power circuitry differs. The component-to-board mapping identifies the MCU module, regulator, passives, switches, USB-C connector, and headers. This reduces the chance of placing a footprint-incompatible substitute or using a stencil from the wrong board revision.

The assembly workflow includes checking stencil alignment before applying paste, then checking IC pin 1, diode polarity, and connector orientation during placement. Bring-up is staged: inspect solder joints and check for supply-to-ground shorts before applying current-limited power, verify the supply rails, then test controller programming and peripheral connections. Completed collection and preparation are recorded here; soldering quality and powered operation still require their own test records.

Figure 9 (attached): Collected batch-one and batch-two boards and stencils, with board revisions identifiable.

5. Load-cell and HX711 arrival — full signal-chain assembly

The four 5 kg, three-wire half-bridge load cells and the HX711 hardware arrived this week. I began assembling the complete measurement chain: four load cells → bridge-combiner connections → HX711 → ESP32-S3 → application processing. This moves the work from generated mass inputs toward physical sensor integration.

The delivered load cells were not flat underneath. Each had an approximately 26 × 26 mm metal frame and a central cylindrical foot approximately 10 mm in diameter, protruding about 6–7 mm from the black carrier. I reviewed the mounting geometry so the cylindrical foot can bear on a recessed seat while the carrier, wires, and active flexure remain clear. Supporting the wrong part of the sensor could restrict deflection or create an unintended load path. The physical geometry therefore needs to be resolved before calibration.

I also worked through the wiring interfaces for the assembled chain. The combiner joins the four half bridges into the bridge input to the HX711. The HX711 sends digital readings to the ESP32 through DOUT and PD_SCK; this is separate from the OLED's I²C interface. The wiring plan uses common ground and 3.3 V-compatible logic, with GPIO assignments kept consistent with `BoardConfig.h`. Controller and peripheral power connections must follow the selected board revision rather than directly joining two regulated supply outputs.

The next checks are bridge continuity and resistance, supply voltage, HX711 conversion readiness, and the direction and repeatability of raw-count changes under a known mass. Calibration will tare the empty floating plate, fit readings from several known masses, and compare centered and off-center placement. These checks will distinguish wiring and mechanical problems from calibration error before using real readings for drink-event detection. No physical calibration accuracy is claimed yet.

Figure 10 (attached): Delivered load-cell geometry and HX711 hardware, identifying the cylindrical foot, outer frame, wire exit, and connections used for measurement-chain assembly.

TA meeting notes: N/A — no TA meeting this week.

Associated evidence and upload checklist:

| Upload | Purpose / label |
| --- | --- |
| `Lawrence_ECE445_Notebook_Week_Oct26_2026.md` | Updated weekly entry. |
| `App.h` and `App.cpp` from the same sketch revision | Listing 5: application initialization, scheduling, sampling, and event reporting. |
| Photographs of the earlier quarter-ring prototypes with bands installed | Figure 7: paired anchors, moving anchor, routing, and observed fit. Retain the actual photo filenames and tested CAD revision. |
| Matching `Four_Trials_One_Bed.stl` and `Four_Trials_Flat_Editable.step` | Printable and editable geometry for the earlier trials described in this entry. |
| `Team41_UI_RevC_KiCad.zip` | Editable UI project, including schematic, PCB, project settings, and custom libraries. |
| `Schematic_Preview.png` and `PCB_Top.png` | Figure 8a–b: UI circuit and board layout. |
| `Team41_UI_RevC_Gerbers.zip` | Submitted fabrication package, including plated and nonplated drill files. |
| `DRC_Report.txt`, `BOM.csv`, and `Pinout.csv` | Recorded board checks, component/reference list, and connector mapping. |
| October 29 batch submission confirmation | Evidence of the completed fabrication submission. |
| Photographs of collected PCBs and matching stencils | Figure 9: delivery and batch/revision identification. |
| Photographs of the delivered load cells, HX711, and assembly wiring | Figure 10: sensor geometry and measurement-chain assembly. |
| `BoardConfig.h` and the component-to-header connection chart | GPIO assignments and power/signal mapping used during integration. |

The proposed software sequence and physical calibration checks will be documented with their actual run dates, sketch revisions, test masses, raw readings, and observed results when performed. Supporting sources include the attached project schematics, PCB exports, firmware files, component datasheets, and the dated photographs described above.
