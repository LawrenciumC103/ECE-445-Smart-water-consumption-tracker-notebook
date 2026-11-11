#pragma once
#include "BoardConfig.h"

namespace MassInput {
enum CalStep { IDLE, COLLECTING, FINISHED };
void begin();
bool setLive(bool live);          // Returns false if hardware build is disabled.
bool isLive();
const char *source();            // SIM or HX
bool readRaw(int32_t &raw);      // false means HX DOUT is not ready.
float grams(int32_t raw);        // NAN until calibrated.
float convertCounts(int32_t raw, int32_t tare, float countsPerG);
float fitSlope(const int32_t *raw, const float *massG, int n, int32_t tare);
float modelMicrovolts(int32_t raw); // ideal ADC estimate, not voltage measurement
bool calibrated();
bool calibrationSaveError();
bool tareReady();
bool calibrating();
int32_t lastRaw();
float modelCountsPerG();
void setSimMass(float g);
void resetSim();
bool startTare(uint32_t now);
bool startSpan(float referenceG, uint32_t now);
bool startPoint(float referenceG, uint32_t now); // Up to 32 points, 10..3000 g.
bool finishFit();                // Least-squares slope through measured tare.
bool cancelCapture();            // Abort the current calibration collection.
bool undoPoint();                // Discard the most recently collected load.
void printPoints();
void printCalibration();          // Active equation; also works after saved-fit restore.
float noiseG();                   // Raw central-80% spread; NAN for an older saved fit.
void printDiagnostics();          // Distinguish no-ready, clipping and stuck-low DT.
void recover();                   // Explicit HX power-down/wake; never erases a saved fit.
CalStep updateCalibration(bool haveRaw, int32_t raw, uint32_t now);
void clearCalibration();         // Clears active source only.
int calibrationProgress();       // 0..99 while capturing; ~12 s nominal, 20 s max.
}
