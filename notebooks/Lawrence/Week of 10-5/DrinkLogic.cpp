#include "DrinkLogic.h"
#include <math.h>

const char *eventName(Event e) {
  switch (e) {
    case BASELINE: return "BASELINE";
    case ABSENT: return "ABSENT";
    case NO_CHANGE: return "NO_CHANGE";
    case REMOVAL: return "REMOVAL";
    case REFILL: return "REFILL";
    case OUT_OF_RANGE: return "OUT_OF_RANGE";
    default: return "SETTLING";
  }
}

void Tracker::reset() { *this = Tracker(); }
void Tracker::markAbsent() { absent = true; }
float Tracker::absentLimit() const {
  // Under 1 kg, a 150->100 g bench step must not look like a lifted bottle.
  return hasBaseline && baselineG >= Board::NOMINAL_MIN_G
      ? Board::ABSENT_G : Board::LIGHT_ABSENT_G;
}

// Compare a new settled plateau with the last committed baseline.
// 30..350 g downward steps add to total; refills update baseline only.
Event Tracker::accept(float grams, float &deltaG) {
  deltaG = 0;
  if (grams < absentLimit()) { absent = true; return ABSENT; }
  bool returnedFromLift = absent;
  absent = false;
  // Avoid duplicate events within 4 g of the last plateau, but still allow
  // two small shifts to cross the 30 g threshold relative to the baseline.
  bool crossedDeadband = hasBaseline && hasLastPlateau
      && fabsf(baselineG - lastPlateauG) < Board::EVENT_MIN_G
      && fabsf(baselineG - grams) >= Board::EVENT_MIN_G;
  if (hasLastPlateau && fabsf(grams - lastPlateauG) < 4.0f && !crossedDeadband)
    return returnedFromLift ? NO_CHANGE : NONE;
  lastPlateauG = grams;
  hasLastPlateau = true;
  if (!hasBaseline) {
    baselineG = grams;
    hasBaseline = true;
    return BASELINE;
  }
  deltaG = baselineG - grams; // positive = removal, negative = refill
  if (fabsf(deltaG) < Board::EVENT_MIN_G) return NO_CHANGE;
  if (fabsf(deltaG) > Board::EVENT_MAX_G) {
    baselineG = grams; // flag and rebaseline; never add to total
    return OUT_OF_RANGE;
  }
  baselineG = grams;
  if (deltaG > 0) { totalG += deltaG; return REMOVAL; }
  return REFILL;
}

namespace {
float median(float *a, int n) {
  for (int i = 1; i < n; ++i) {
    float x = a[i]; int j = i - 1;
    while (j >= 0 && a[j] > x) { a[j+1] = a[j]; --j; }
    a[j+1] = x;
  }
  return a[n/2];
}
Tracker tracker;
StableWindow windowG;
int absentSamples=0;
}

void StableWindow::clear() { next = count = medNext = medCount = 0; }

// Stage 1: median of the latest 5 mass readings (~0.5 s at 10 Hz).
// Stage 2: keep up to 51 filtered readings; require >=40 spanning >=5 s.
// Stage 3: discard the 2 lowest/highest; central spread <=25 g. The median
// of all readings is the plateau passed to Tracker::accept.
bool StableWindow::add(float g, uint32_t now, float &plateauG, float &filteredG) {
  median5[medNext] = g;
  medNext = (medNext + 1) % 5;
  if (medCount < 5) ++medCount;
  float small[5];
  for (int i = 0; i < medCount; ++i) small[i] = median5[i];
  filteredG = median(small, medCount);
  filtered[next] = filteredG;
  stamp[next] = now;
  next = (next + 1) % Board::WINDOW_N;
  if (count < Board::WINDOW_N) ++count;
  if (count < 40) return false;
  int oldest = (next - count + Board::WINDOW_N) % Board::WINDOW_N;
  if (now - stamp[oldest] < Board::STABLE_MS) return false;
  float vals[Board::WINDOW_N];
  for (int i = 0; i < count; ++i) {
    vals[i] = filtered[(oldest+i) % Board::WINDOW_N];
  }
  // Sort once; ignore two tails when checking spread, not when taking median.
  for (int i=1;i<count;++i) {
    float x=vals[i]; int j=i-1;
    while (j>=0 && vals[j]>x) { vals[j+1]=vals[j]; --j; }
    vals[j+1]=x;
  }
  if (vals[count-3]-vals[2] > Board::STABLE_SPAN_G) return false;
  plateauG = vals[count/2];
  return true;
}

namespace DrinkLogic {
void reset() { tracker.reset(); windowG.clear(); absentSamples=0; }
void restoreTotal(float grams) {
  reset();
  if (isfinite(grams) && grams>=0 && grams<=100000) tracker.totalG=grams;
}
void clearWindow() { windowG.clear(); absentSamples=0; }
// Confirm 3 consecutive low samples (~0.3 s) before reporting absence.
// Any low reading clears settling; only a later 5-s plateau reaches Tracker.
Event update(float grams, uint32_t now, float &plateauG, float &deltaG,
             float &filteredG, bool &stable) {
  deltaG = 0;
  filteredG = grams;
  stable = false;
  if (grams < tracker.absentLimit()) {
    windowG.clear();
    if (absentSamples<Board::ABSENT_SAMPLES) ++absentSamples;
    plateauG = grams;
    if (absentSamples<Board::ABSENT_SAMPLES || tracker.absent) return NONE;
    tracker.markAbsent();
    return ABSENT;
  }
  absentSamples=0;
  stable = windowG.add(grams, now, plateauG, filteredG);
  return stable ? tracker.accept(plateauG, deltaG) : NONE;
}
float totalG() { return tracker.totalG; }
float baselineG() { return tracker.baselineG; }
bool hasBaseline() { return tracker.hasBaseline; }
bool wasAbsent() { return tracker.absent; }
}
