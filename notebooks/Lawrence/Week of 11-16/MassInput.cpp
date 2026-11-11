#include "MassInput.h"
#include <Preferences.h>
#include <math.h>

namespace {
// SIM gain is illustrative. All live gains come from actual reference masses.
constexpr float SIM_CPG = (.0012f * 3.3f / 20000.f) * (8388608.f / (.5f * 3.3f / 128.f));
constexpr int32_t SIM_ZERO = 150000;
Preferences prefs;
bool calStorageFault = false, live = false;
struct SavedFitV1 {
  uint32_t magic;
  int32_t tare;
  float slope;
};
struct SavedFit {
  uint32_t magic;
  int32_t tare;
  float slope, noise;
};
constexpr uint32_t MAGIC_V1 = 0x43414C31, MAGIC = 0x43414C32;
float simMassG = 2000, simSlope = SIM_CPG, hxSlope = 0, hxNoise = NAN;
int32_t latestRaw = 0, simTare = SIM_ZERO, hxTare = 0;
bool simTared = true, simCal = true, hxTared = false, hxCal = false;
uint32_t prng = 0x41505333;
struct HXStats {
  uint32_t good = 0, waiting = 0, clipped = 0, stuck = 0, restarts = 0;
  uint32_t lastBits = 0;
} hx;
#if defined(ARDUINO_ARCH_ESP32)
portMUX_TYPE hxMux = portMUX_INITIALIZER_UNLOCKED;
#endif
bool capturing = false, captureSpan = false, autoFit = false;
float referenceG = 0;
uint32_t captureStart = 0, firstCaptureSample = 0, lastCaptureSample = 0, lastProgress = 0;
int count = 0, pointCount = 0;
int32_t values[Board::CAL_SAMPLES];
int32_t pointRaw[Board::CAL_MAX_POINTS];
float pointMass[Board::CAL_MAX_POINTS], pointSpread[Board::CAL_MAX_POINTS];
float tareSpread = 0;

void sortCounts(int32_t *a, int n) {
  for (int i = 1; i < n; ++i) {
    int32_t x = a[i];
    int j = i - 1;
    while (j >= 0 && a[j] > x) {
      a[j + 1] = a[j];
      --j;
    }
    a[j + 1] = x;
  }
}
// Drop 20% from each tail, then average the central 60%. Mean reduces random
// jitter; trimming stops occasional contact/EMI spikes dominating a capture.
int32_t trimmedMean(int32_t *a, int n) {
  sortCounts(a, n);
  int trim = n / 5;
  int64_t sum = 0;
  for (int i = trim; i < n - trim; ++i)
    sum += a[i];
  return (int32_t)llround((double)sum / (n - 2 * trim));
}
void clockLock() {
#if defined(ARDUINO_ARCH_ESP32)
  portENTER_CRITICAL(&hxMux);
#else
  noInterrupts();
#endif
}
void clockUnlock() {
#if defined(ARDUINO_ARCH_ESP32)
  portEXIT_CRITICAL(&hxMux);
#else
  interrupts();
#endif
}
#if USE_HX711
bool readHX(int32_t &out) {
  if (digitalRead(Board::HX_DOUT) != LOW) {
    ++hx.waiting;
    return false;
  }
  uint32_t bits = 0;
  // Interrupt-safe 2 us high/low pulses; no Serial/I2C/waits in this burst.
  // The 25th pulse selects channel A/gain 128 for the next conversion.
  clockLock();
  for (int i = 0; i < 24; ++i) {
    digitalWrite(Board::HX_SCK, HIGH);
    delayMicroseconds(2);
    bits = (bits << 1) | (digitalRead(Board::HX_DOUT) ? 1U : 0U);
    digitalWrite(Board::HX_SCK, LOW);
    delayMicroseconds(2);
  }
  digitalWrite(Board::HX_SCK, HIGH);
  delayMicroseconds(2);
  digitalWrite(Board::HX_SCK, LOW);
  delayMicroseconds(2);
  bool released = digitalRead(Board::HX_DOUT) == HIGH;
  clockUnlock();
  hx.lastBits = bits;
  if (!released) {
    ++hx.stuck;
    return false;
  }
  if (bits == 0x7FFFFF || bits == 0x800000) {
    ++hx.clipped;
    return false;
  }
  if (bits & 0x800000)
    bits |= 0xFF000000;
  out = (int32_t)bits;
  ++hx.good;
  return true;
}
#endif
void startCapture(bool loaded, uint32_t now) {
  captureSpan = loaded;
  count = 0;
  captureStart = lastProgress = now;
  firstCaptureSample = lastCaptureSample = 0;
  capturing = true;
}
} // namespace

namespace MassInput {
void begin() {
  if (!prefs.begin("cup41", false))
    calStorageFault = true;
  hxTared = prefs.getBool("tareok", false);
  hxTare = prefs.getInt("tare", 0);
  hxCal = prefs.getBool("calok", false);
  hxSlope = prefs.getFloat("cpg", 0);
  hxCal = hxCal && hxTared && isfinite(hxSlope) && fabsf(hxSlope) > 1;
  hxNoise = NAN;
  if (prefs.getBytesLength("fitv1") == sizeof(SavedFitV1)) {
    SavedFitV1 f{};
    if (prefs.getBytes("fitv1", &f, sizeof(f)) == sizeof(f) && f.magic == MAGIC_V1 &&
        isfinite(f.slope) && fabsf(f.slope) > 1) {
      hxTare = f.tare;
      hxSlope = f.slope;
      hxTared = hxCal = true;
    } else
      hxTared = hxCal = false;
  }
  if (prefs.getBytesLength("fitv2") == sizeof(SavedFit)) {
    SavedFit f{};
    if (prefs.getBytes("fitv2", &f, sizeof(f)) == sizeof(f) && f.magic == MAGIC &&
        isfinite(f.slope) && fabsf(f.slope) > 1 && isfinite(f.noise) && f.noise >= 0) {
      hxTare = f.tare;
      hxSlope = f.slope;
      hxNoise = f.noise;
      hxTared = hxCal = true;
    } else
      hxTared = hxCal = false;
  }
#if USE_HX711
  pinMode(Board::HX_DOUT, INPUT_PULLUP);
  pinMode(Board::HX_SCK, OUTPUT);
  digitalWrite(Board::HX_SCK, LOW);
#endif
}
bool setLive(bool useHX) {
#if !USE_HX711
  if (useHX)
    return false;
#endif
  live = useHX;
  capturing = false;
  pointCount = 0;
  latestRaw = 0;
  return true;
}
bool isLive() {
  return live;
}
const char *source() {
  return live ? "HX" : "SIM";
}
void setSimMass(float g) {
  simMassG = g;
}
void resetSim() {
  simMassG = 2000;
  simTare = SIM_ZERO;
  simSlope = SIM_CPG;
  simTared = simCal = true;
  capturing = false;
  pointCount = 0;
  live = false;
  latestRaw = 0;
}
float modelCountsPerG() {
  return SIM_CPG;
}
int32_t lastRaw() {
  return latestRaw;
}
bool readRaw(int32_t &raw) {
  if (!live) {
    prng = prng * 1664525UL + 1013904223UL;
    raw = SIM_ZERO + (int32_t)lroundf(simMassG * SIM_CPG) + (int32_t)((prng >> 16) % 301U) - 150;
  } else {
#if USE_HX711
    if (!readHX(raw))
      return false;
#else
    return false;
#endif
  }
  latestRaw = raw;
  return true;
}
bool calibrated() {
  return live ? hxCal : simCal;
}
bool calibrationSaveError() {
  return calStorageFault;
}
bool tareReady() {
  return live ? hxTared : simTared;
}
bool calibrating() {
  return capturing;
}
float noiseG() {
  return live ? hxNoise : 0;
}
void printCalibration() {
  if (!calibrated()) {
    Serial.println("CAL EQUATION: not active; finish tare/points with cal fit.");
    return;
  }
  int32_t tare = live ? hxTare : simTare;
  float slope = live ? hxSlope : simSlope;
  Serial.printf("CAL EQUATION %s: raw_counts = (%ld) + (%.6f counts/g) * mass_g\n", source(),
                (long)tare, slope);
  Serial.printf("MEASUREMENT: mass_g = (raw_counts - (%ld)) / (%.6f)\n", (long)tare, slope);
  if (live && isfinite(hxNoise))
    Serial.printf("CAL NOISE: raw central-80%% spread %.1f g; event floor %.0f g. Spread is NOT a "
                  "guaranteed accuracy bound.\n",
                  hxNoise, fmaxf(Board::EVENT_MIN_G, Board::EVENT_NOISE_FACTOR * hxNoise));
  else if (live)
    Serial.println("CAL NOISE unknown for older fit: recalibrate to measure actual raw noise.");
  else
    Serial.println("SIM ONLY: generated counts, not sensor calibration.");
}
void printDiagnostics() {
#if USE_HX711
  Serial.printf("HX DIAG: DT=GPIO%d level=%d SCK=GPIO%d level=%d | valid=%lu waiting_polls=%lu "
                "clipped=%lu stuck_low=%lu recoveries=%lu last_bits=0x%06lX\n",
                Board::HX_DOUT, digitalRead(Board::HX_DOUT), Board::HX_SCK,
                digitalRead(Board::HX_SCK), (unsigned long)hx.good, (unsigned long)hx.waiting,
                (unsigned long)hx.clipped, (unsigned long)hx.stuck, (unsigned long)hx.restarts,
                (unsigned long)hx.lastBits);
  Serial.println("Waiting polls between conversions are normal. Rising clipped/stuck counts or no "
                 "valid conversions need wiring/power checks.");
#endif
}
void recover() {
  capturing = false;
  autoFit = false;
#if USE_HX711
  // Deliberate power-down (>60 us high), then restart. Normal reads never do this.
  clockLock();
  digitalWrite(Board::HX_SCK, HIGH);
  delayMicroseconds(80);
  digitalWrite(Board::HX_SCK, LOW);
  clockUnlock();
  ++hx.restarts;
#endif
  Serial.println("HX RESTART: saved fit retained; allow >=2 s, then retry. This cannot repair a "
                 "disconnected bridge.");
}
float convertCounts(int32_t raw, int32_t tare, float slope) {
  if (!isfinite(slope) || fabsf(slope) <= 1)
    return NAN;
  return ((int64_t)raw - tare) / slope;
}
float fitSlope(const int32_t *raw, const float *mass, int n, int32_t tare) {
  if (!raw || !mass || n < 1)
    return NAN;
  double xy = 0, xx = 0;
  for (int i = 0; i < n; ++i) {
    if (!isfinite(mass[i]) || mass[i] <= 0)
      return NAN;
    xy += (double)mass[i] * ((int64_t)raw[i] - tare);
    xx += (double)mass[i] * mass[i];
  }
  float slope = (float)(xy / xx);
  return isfinite(slope) && fabsf(slope) > 1 ? slope : NAN;
}
float grams(int32_t raw) {
  return calibrated() ? convertCounts(raw, live ? hxTare : simTare, live ? hxSlope : simSlope)
                      : NAN;
}
float modelMicrovolts(int32_t raw) {
  return ((int64_t)raw - (live ? hxTare : simTare)) * (.5f * 3.3f / 128) * 1e6f / 8388608.f;
}
bool startTare(uint32_t now) {
  if (capturing)
    return false;
  if (live)
    hxTared = hxCal = false;
  else
    simTared = simCal = false;
  pointCount = 0;
  tareSpread = 0;
  autoFit = false;
  startCapture(false, now);
  return true;
}
bool startPoint(float g, uint32_t now) {
  if (capturing || !isfinite(g) || !tareReady() || g < 10 || g > 3000 ||
      pointCount >= Board::CAL_MAX_POINTS)
    return false;
  if (live)
    hxCal = false;
  else
    simCal = false;
  referenceG = g;
  autoFit = false;
  startCapture(true, now);
  return true;
}
bool startSpan(float g, uint32_t now) {
  if (capturing || !tareReady() || !isfinite(g) || g < 10 || g > 3000)
    return false;
  pointCount = 0;
  if (!startPoint(g, now))
    return false;
  autoFit = true;
  return true;
}
bool finishFit() {
  if (capturing || !tareReady() || pointCount < 1)
    return false;
  int32_t tare = live ? hxTare : simTare;
  float slope = fitSlope(pointRaw, pointMass, pointCount, tare);
  if (!isfinite(slope))
    return false;
  float worst = 0, spread = tareSpread;
  double squares = 0;
  for (int i = 0; i < pointCount; ++i) {
    float error = convertCounts(pointRaw[i], tare, slope) - pointMass[i];
    worst = fmaxf(worst, fabsf(error));
    squares += (double)error * error;
    spread = fmaxf(spread, pointSpread[i]);
  }
  float noise = spread / fabsf(slope);
  if (live) {
    hxSlope = slope;
    hxNoise = noise;
    hxCal = true;
    SavedFit f{MAGIC, tare, slope, noise};
    if (prefs.putBytes("fitv2", &f, sizeof(f)) != sizeof(f))
      calStorageFault = true;
  } else {
    simSlope = slope;
    simCal = true;
  }
  Serial.printf("CAL FIT %s: %d point(s), training RMSE %.1f g, largest training error %.1f g.\n",
                source(), pointCount, sqrt(squares / pointCount), worst);
  printCalibration();
  for (int i = 0; i < pointCount; ++i) {
    float predicted = convertCounts(pointRaw[i], tare, slope);
    Serial.printf("  %.1f g reference -> %.1f g fitted (%+.1f g error); raw spread %.1f g\n",
                  pointMass[i], predicted, predicted - pointMass[i], pointSpread[i] / fabsf(slope));
  }
  if (pointCount < 3)
    Serial.println("CAL WARNING: rough one/two-point fit; use >=3 heavier loads plus "
                   "repeated/unloading points.");
  if (worst > 50 || noise > 50)
    Serial.println("CAL WARNING: HIGH NOISE / ROUGH FIT. Test independent heavy loads; 50 g "
                   "resolution is not established.");
  Serial.println(
      live ? (calStorageFault
                  ? "CAL ACTIVE IN RAM; SAVE ERROR."
                  : "CAL SAVED to flash. Validate zero, unused masses and all four corners.")
           : "SIM FIT: generated counts only.");
  return true;
}
bool cancelCapture() {
  if (!capturing)
    return false;
  capturing = false;
  count = 0;
  autoFit = false;
  return true;
}
bool undoPoint() {
  if (capturing || pointCount == 0)
    return false;
  --pointCount;
  autoFit = false;
  if (live)
    hxCal = false;
  else
    simCal = false;
  return true;
}
void printPoints() {
  Serial.printf("CAL POINTS %d/%d (source %s; tare %s)\n", pointCount, Board::CAL_MAX_POINTS,
                source(), tareReady() ? "READY" : "NEEDED");
  for (int i = 0; i < pointCount; ++i)
    Serial.printf("  %d: %.1f g -> %ld trimmed-mean counts; raw central-80%% spread %.0f counts\n",
                  i + 1, pointMass[i], (long)pointRaw[i], pointSpread[i]);
}
CalStep updateCalibration(bool haveRaw, int32_t raw, uint32_t now) {
  if (!capturing)
    return IDLE;
  uint32_t elapsed = now - captureStart;
  // A caller's timestamp may predate startCapture(). Treat that as not elapsed,
  // not a 49-day timeout. Unsigned subtraction still handles millis() rollover.
  if (elapsed > 0x7FFFFFFFUL)
    return COLLECTING;
  if (elapsed < Board::CAL_SETTLE_MS)
    return COLLECTING;
  if (haveRaw && count < Board::CAL_SAMPLES &&
      (!count || now - lastCaptureSample >= Board::LOGIC_MIN_MS)) {
    if (!count)
      firstCaptureSample = now;
    lastCaptureSample = now;
    values[count++] = raw;
  }
  if (now - lastProgress >= 5000) {
    lastProgress = now;
    Serial.printf("CAL PROGRESS: %d fresh samples; hold the same load still.\n", count);
  }
  uint32_t collecting = elapsed - Board::CAL_SETTLE_MS;
  bool enough = count >= Board::CAL_MIN_SAMPLES &&
                lastCaptureSample - firstCaptureSample >= Board::CAL_MIN_SPAN_MS;
  if (collecting < Board::CAL_CAPTURE_MS || (!enough && collecting < Board::CAL_MAX_CAPTURE_MS))
    return COLLECTING;
  capturing = false;
  if (!enough) {
    Serial.printf(
        "CAL FAIL: %d valid samples; need >=%d spanning >=%.1f s. No calibration point added.\n",
        count, Board::CAL_MIN_SAMPLES, Board::CAL_MIN_SPAN_MS/1000.0f);
    printDiagnostics();
    return FINISHED;
  }
  // Estimate slow drift from the acquisition-order halves before sorting all.
  int32_t halves[Board::CAL_SAMPLES / 2 + 1];
  int half = count / 2;
  for (int i = 0; i < half; ++i)
    halves[i] = values[i];
  int32_t first = trimmedMean(halves, half);
  for (int i = half; i < count; ++i)
    halves[i - half] = values[i];
  int32_t last = trimmedMean(halves, count - half);
  int32_t mean = trimmedMean(values, count);
  int trim = count / 10;
  float spread = (float)((int64_t)values[count - 1 - trim] - values[trim]);
  if (!captureSpan) {
    if (live) {
      hxTare = mean;
      hxTared = true;
      hxCal = false;
    } else {
      simTare = mean;
      simTared = true;
      simCal = false;
    }
    tareSpread = spread;
    Serial.printf("CAL TARE %s: %ld trimmed-mean counts, %d samples; raw spread %.0f counts, "
                  "half-to-half drift %.0f counts. Next: heavier cal point <grams>.\n",
                  source(), (long)mean, count, spread, fabsf((float)first - last));
  } else {
    double delta = (double)mean - (live ? hxTare : simTare), signal = fabs(delta);
    double spreadG = signal > 0 ? spread * referenceG / signal : INFINITY;
    double driftG = signal > 0 ? fabs((double)first - last) * referenceG / signal : INFINITY;
    double limit = fmaxf(Board::CAL_MAX_NOISE_G, .25f * referenceG);
    double signalRatio = signal / fmax(1.0, fmax((double)spread, (double)tareSpread));
    bool opposite = pointCount && delta * ((double)pointRaw[0] - (live ? hxTare : simTare)) <= 0;
    if (!isfinite(spreadG) || signalRatio < Board::CAL_MIN_SIGNAL_RATIO || spreadG > limit ||
        driftG > limit || opposite) {
      Serial.printf("CAL FAIL: response %.0f counts; raw spread %.1f g, drift %.1f g, "
                    "response/spread %.2f (need >=1.5); limit %.0f g%s. Use a heavier known "
                    "load/check mechanics; no point added.\n",
                    signal, spreadG, driftG, signalRatio, limit,
                    opposite ? ", inconsistent polarity" : "");
      return FINISHED;
    }
    pointRaw[pointCount] = mean;
    pointMass[pointCount] = referenceG;
    pointSpread[pointCount] = spread;
    ++pointCount;
    Serial.printf("CAL POINT %d/%d: %.1f g -> %ld counts (%d samples, central-60%% mean); raw "
                  "spread %.1f g, drift %.1f g. Ready for next load.\n",
                  pointCount, Board::CAL_MAX_POINTS, referenceG, (long)mean, count, spreadG,
                  driftG);
    if (spreadG > 50)
      Serial.println("CAL WARNING: noisy reference accepted for heavy-load trials; acceptance is "
                     "not an accuracy pass.");
    if (autoFit && !finishFit())
      Serial.println("CAL FAIL: no usable slope; check bridge and load path.");
  }
  return FINISHED;
}
void clearCalibration() {
  capturing = false;
  pointCount = 0;
  tareSpread = 0;
  if (live) {
    hxTared = hxCal = false;
    hxSlope = 0;
    hxNoise = NAN;
    if (!prefs.putBool("calok", false) || !prefs.putBool("tareok", false))
      calStorageFault = true;
    for (const char *k : {"fitv1", "fitv2"})
      if (prefs.isKey(k) && !prefs.remove(k))
        calStorageFault = true;
  } else {
    simTared = simCal = false;
    simSlope = 0;
  }
}
int calibrationProgress() {
  if (!capturing)
    return 0;
  return (int)min((uint32_t)99, (uint32_t)((millis() - captureStart) * 100UL /
                                           (Board::CAL_SETTLE_MS + Board::CAL_CAPTURE_MS)));
}
} // namespace MassInput
