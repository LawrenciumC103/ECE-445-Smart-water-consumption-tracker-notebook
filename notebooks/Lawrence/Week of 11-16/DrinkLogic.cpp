#include "DrinkLogic.h"
#include <math.h>

const char *eventName(Event e) {
  switch (e) {
  case BASELINE:
    return "BASELINE";
  case ABSENT:
    return "ABSENT";
  case NO_CHANGE:
    return "NO_CHANGE";
  case REMOVAL:
    return "REMOVAL";
  case REFILL:
    return "REFILL";
  case OUT_OF_RANGE:
    return "OUT_OF_RANGE";
  default:
    return "SETTLING";
  }
}

void Tracker::reset() {
  *this = Tracker();
}
void Tracker::markAbsent() {
  absent = true;
}
float Tracker::thresholdG() const {
  return fmaxf(Board::EVENT_MIN_G, Board::EVENT_NOISE_FACTOR * noiseG);
}
float Tracker::absentLimit() const {
  // Light bench loads use a lower absent threshold than a >=1 kg bottle.
  return hasBaseline && baselineG >= Board::NOMINAL_MIN_G ? Board::ABSENT_G : Board::LIGHT_ABSENT_G;
}

// Compare a new settled plateau with the last committed baseline.
// Qualifying change: >=max(100 g, twice calibrated raw spread) and <=1500 g.
Event Tracker::accept(float grams, float &deltaG) {
  deltaG = 0;
  if (grams < absentLimit()) {
    absent = true;
    return ABSENT;
  }
  bool returnedFromLift = absent;
  absent = false;
  // Avoid duplicate events within 4 g of the last plateau, but still allow
  // smaller shifts to cross the current threshold relative to the baseline.
  bool crossedDeadband = hasBaseline && hasLastPlateau &&
                         fabsf(baselineG - lastPlateauG) < thresholdG() &&
                         fabsf(baselineG - grams) >= thresholdG();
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
  if (fabsf(deltaG) > Board::EVENT_MAX_G) {
    baselineG = grams; // flag and rebaseline; never add to total
    return OUT_OF_RANGE;
  }
  if (fabsf(deltaG) < thresholdG())
    return NO_CHANGE;
  baselineG = grams;
  if (deltaG > 0) {
    totalG += deltaG;
    return REMOVAL;
  }
  return REFILL;
}

namespace {
float median(float *a, int n) {
  for (int i = 1; i < n; ++i) {
    float x = a[i];
    int j = i - 1;
    while (j >= 0 && a[j] > x) {
      a[j + 1] = a[j];
      --j;
    }
    a[j + 1] = x;
  }
  return a[n / 2];
}
float trimmedAverage(float *a, int n) {
  median(a, n); // Insertion-sort helper sorts the whole array.
  int trim = n / 5;
  double sum = 0;
  for (int i = trim; i < n - trim; ++i)
    sum += a[i];
  return (float)(sum / (n - 2 * trim));
}
Tracker tracker;
StableWindow windowG;
int absentSamples = 0;
} // namespace

void StableWindow::clear() {
  next = count = medNext = medCount = 0;
}

// Stage 1: median of the latest 5 mass readings (~0.5 s at 10 Hz).
// Stage 2: >=64 filtered samples spanning >=8 s; retain at most 128.
// Stage 3: central-80% spread <=max(100 g, 1.5 x measured raw noise).
// Compare trimmed first/second-half means to reject unsettled ramps; accept
// only drift <=max(40 g, 0.5 x noise). Central-60% mean gives the plateau.
bool StableWindow::add(float g, uint32_t now, float &plateauG, float &filteredG) {
  median5[medNext] = g;
  medNext = (medNext + 1) % 5;
  if (medCount < 5)
    ++medCount;
  float small[5];
  for (int i = 0; i < medCount; ++i)
    small[i] = median5[i];
  filteredG = median(small, medCount);
  filtered[next] = filteredG;
  stamp[next] = now;
  next = (next + 1) % Board::WINDOW_N;
  if (count < Board::WINDOW_N)
    ++count;
  if (count < Board::STABLE_MIN_SAMPLES)
    return false;
  int oldest = (next - count + Board::WINDOW_N) % Board::WINDOW_N;
  if (now - stamp[oldest] < Board::STABLE_MS)
    return false;
  // Retain the most recent configured settling interval, with clock headroom.
  while (count > Board::STABLE_MIN_SAMPLES && now - stamp[(oldest + 1) % Board::WINDOW_N] >= Board::STABLE_MS) {
    oldest = (oldest + 1) % Board::WINDOW_N;
    --count;
  }
  float vals[Board::WINDOW_N];
  for (int i = 0; i < count; ++i) {
    vals[i] = filtered[(oldest + i) % Board::WINDOW_N];
  }
  float half[Board::WINDOW_N / 2 + 1];
  int split = count / 2;
  for (int i = 0; i < split; ++i)
    half[i] = vals[i];
  float first = trimmedAverage(half, split);
  for (int i = split; i < count; ++i)
    half[i - split] = vals[i];
  float last = trimmedAverage(half, count - split);
  if (fabsf(first - last) > fmaxf(Board::STABLE_DRIFT_G, .5f * noiseG))
    return false;
  // Central-80% range measures jitter; central-60% mean estimates the plateau.
  for (int i = 1; i < count; ++i) {
    float x = vals[i];
    int j = i - 1;
    while (j >= 0 && vals[j] > x) {
      vals[j + 1] = vals[j];
      --j;
    }
    vals[j + 1] = x;
  }
  int trim = count / 10;
  if (vals[count - 1 - trim] - vals[trim] > fmaxf(Board::STABLE_SPAN_G, 1.5f * noiseG))
    return false;
  plateauG = trimmedAverage(vals, count);
  return true;
}

void DisplayFilter::clear() {
  next = count = 0;
  lastMs = 0;
  smoothed = 0;
}
float DisplayFilter::add(float grams, uint32_t now) {
  samples[next] = grams;
  next = (next + 1) % 5;
  if (count < 5)
    ++count;
  float work[5];
  for (int i = 0; i < count; ++i)
    work[i] = samples[i];
  float m = median(work, count);
  if (count == 1)
    smoothed = m;
  else {
    uint32_t dt = now - lastMs;
    float alpha = (float)dt / (Board::DISPLAY_TAU_MS + (float)dt);
    smoothed += alpha * (m - smoothed);
  }
  lastMs = now;
  return smoothed;
}

namespace DrinkLogic {
void setNoise(float grams) {
  float n = isfinite(grams) && grams > 0 ? grams : 0;
  tracker.noiseG = windowG.noiseG = n;
}
float eventThresholdG() {
  return tracker.thresholdG();
}
void reset() {
  tracker.reset();
  windowG.clear();
  absentSamples = 0;
}
void restoreTotal(float grams) {
  reset();
  if (isfinite(grams) && grams >= 0 && grams <= 100000)
    tracker.totalG = grams;
}
void clearWindow() {
  windowG.clear();
  absentSamples = 0;
}
// Confirm 3 consecutive low samples (~0.3 s) before reporting absence.
// Any low reading clears settling; only a later >=8-s plateau reaches Tracker.
Event update(float grams, uint32_t now, float &plateauG, float &deltaG, float &filteredG,
             bool &stable) {
  deltaG = 0;
  filteredG = grams;
  stable = false;
  if (grams < tracker.absentLimit()) {
    windowG.clear();
    if (absentSamples < Board::ABSENT_SAMPLES)
      ++absentSamples;
    plateauG = grams;
    if (absentSamples < Board::ABSENT_SAMPLES || tracker.absent)
      return NONE;
    tracker.markAbsent();
    return ABSENT;
  }
  absentSamples = 0;
  stable = windowG.add(grams, now, plateauG, filteredG);
  return stable ? tracker.accept(plateauG, deltaG) : NONE;
}
float totalG() {
  return tracker.totalG;
}
float baselineG() {
  return tracker.baselineG;
}
bool hasBaseline() {
  return tracker.hasBaseline;
}
bool wasAbsent() {
  return tracker.absent;
}
} // namespace DrinkLogic
