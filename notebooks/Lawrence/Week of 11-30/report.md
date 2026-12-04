# ECE 445 Lab Notebook — Week of November 30, 2026

**Lawrence Cheng · Team 41 · Adjustable Smart Cup Base**  
**Reporting week:** November 30–December 4, 2026

## Firmware and standalone operation

I consolidated the application updates into **CupBaseDemo V23** for the assembled custom-board system. The firmware retains the existing calibration and saved settings while adding clearer tilt, refill, reminder, and diagnostic displays. The final bench profile uses a fresh stable window of at least **5 seconds and 40 filtered samples**. This supersedes the archived V17 eight-second profile described in the November 16 entry. The removal threshold remains at least **100 g**, with the existing measured-noise adjustment; a small calibration residual does not establish reliable detection of equally small removals.

The important behavior correction was drinking during tilt. The software now retains the last accepted upright baseline while counting is paused. For example, an 800 g upright baseline followed by a tilted measurement of 500 g produces one 300 g removal after returning upright and completing the settling checks. It no longer discards that removal through automatic rebaselining. Counting pauses at an estimated tilt of 20° or more; returning to 15° or less for one second releases the guard, followed by a full fresh stable window. The accelerometer measures the carrier orientation, not a bottle moving independently of the carrier.

Manual pause, total reset, calibration, and sensor-loss recovery intentionally establish a fresh baseline. Missing HX711 data cannot become an artificial removal, and the existing total is retained. Generated-input verification covered 88 integration checks and four cold-start HX-loss checks, with 39 startup self-tests. These checks establish software behavior, not physical measurement accuracy.

## OLED and controls

I completed the 180° display rotation and corrected the text placement around the OLED's fixed yellow/blue boundary. The display provides consumption and mass/raw-count/acceleration views, a live tilt angle, bottle-absent and settling indications, and a `REFILL!` notice. The reminder flashes the OLED without requiring a buzzer or external LED. Timer choices include 1 and 5 minutes for demonstration, followed by 10-minute increments; the final minute displays seconds.

The existing controls remain: Home B2 changes the overview, Home B3 pauses or starts tracking, and holding B1 for two seconds followed by B3 confirms a total reset while preserving calibration. The power PCB switch turns the hardware off. The first accepted stable load after a reset becomes the baseline rather than recorded consumption.

## Nineteen-point calibration

I recorded 19 reference captures from **35.3 to 2,800.8 g**, with 98–100 fresh readings per capture. The central 60% mean was used for each captured raw-count value. The saved conversion is:

`mass_g = (raw_counts + 123151) / 320.430206`

| Calibration statistic | Result |
| --- | ---: |
| Mean absolute fit error | 1.41 g |
| Maximum absolute fit error | 4.18 g |
| Root mean square fit error | 1.82 g |
| Reported within-capture central-80% spread | 0.3–0.6 g |

These are calibration-training results, not independent test accuracy or a guaranteed error bound. The tare was held fixed while fitting the slope. Consequently, the 13 negative and six positive fit errors do not indicate a failed least-squares calculation: this fit balances mass-weighted residuals rather than requiring equal positive and negative errors. The mean signed fit error was approximately −1.00 g.

![Nineteen-point HX711 calibration fit and residuals](11-30_support/HX711_19Point_Fit_and_Errors.png)

## Physical checks and remaining limits

We completed five state-retaining restarts and ten unchanged bottle lift/return checks without added consumption. Earlier separate mass checks were generally within about 30 g, with occasional errors around 50–60 g; exact paired results were not retained as a trial table. The latest 19-point record provides the actual calibration data instead of reconstructed experimental trials.

The system operated on battery for approximately one hour and was still running when the test ended. This establishes the tested duration, not a full-discharge runtime. Reported loaded supply readings were approximately 3.2–3.4 V, with USB generally near 3.3 V. Shenyuan's power subsystem provided the battery supply and working switch. The external electronics and wire clearance described in the previous entry remain the main portability limitation.

## Final documentation and attachments

I updated the report's implementation, firmware, calibration figures, verification discussion, and packaging limitations. I prepared the editable demonstration handout with the block diagram and high-level requirements on one page and the concise R&V table on the other. Presentation materials were organized around four modules: weighing, power/battery, carrier/accelerometer, and buttons/OLED, followed by results, challenges, lessons, and future work.

- [Complete V23 Arduino sketch and verification records](11-30_support/Team41_CupBase_Demo_V23_TiltDrinkRecovery.zip)
- [Nineteen-point calibration data](11-30_support/HX711_19Point_Calibration_Data.csv)
- [Calibration figure](11-30_support/HX711_19Point_Fit_and_Errors.png)
- [Editable final-demo handout](11-30_support/Team41_Final_Demo_Handout.docx)
- [Updated final report](11-30_support/Team41_Final_Report.pdf)

For the firmware verification details, the current record is `verification/Verification_V23.md` inside the sketch archive. Physical acceptance still requires the actual assembled system; generated-input checks and calibration captures serve different purposes.
