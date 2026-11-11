#pragma once
#include "BoardConfig.h"

enum Event { NONE, BASELINE, ABSENT, NO_CHANGE, REMOVAL, REFILL, OUT_OF_RANGE };
const char *eventName(Event e);

// These plain data structs let the bench tests exercise the same decision code.
struct Tracker {
  bool hasBaseline = false, absent = false, hasLastPlateau = false;
  float baselineG = 0, lastPlateauG = 0, totalG = 0;
  float noiseG = 0;
  void reset();
  void markAbsent();
  float absentLimit() const;
  float thresholdG() const;
  Event accept(float grams, float &deltaG);
};

struct StableWindow {
  float filtered[Board::WINDOW_N] = {};
  uint32_t stamp[Board::WINDOW_N] = {};
  float median5[5] = {};
  int next = 0, count = 0, medNext = 0, medCount = 0;
  float noiseG = 0;
  void clear();
  bool add(float grams, uint32_t now, float &plateauG, float &filteredG);
};

// Separate display smoothing: it never changes raw data or calibration points.
struct DisplayFilter {
  float samples[5] = {}, smoothed = 0;
  int next = 0, count = 0;
  uint32_t lastMs = 0;
  void clear();
  float add(float grams, uint32_t now);
};

namespace DrinkLogic {
void reset();
void restoreTotal(float grams); // Rebaseline after restart; never infer an outage event.
void clearWindow();
Event update(float grams, uint32_t now, float &plateauG, float &deltaG,
             float &filteredG, bool &stable);
float totalG();
float baselineG();
bool hasBaseline();
bool wasAbsent();
void setNoise(float grams); // Calibrated raw spread sets conservative noise guards.
float eventThresholdG();
}
