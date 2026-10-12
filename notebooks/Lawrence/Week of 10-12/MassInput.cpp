#include "MassInput.h"
#include <Preferences.h>
#include <math.h>

namespace {
// Illustrative 5 kg SC928NB / four-corner model, about 129 counts/g at 3.3 V.
// SIM is for code flow only; a dry reference mass determines the live slope.
constexpr float SIM_CPG = (0.0012f * 3.3f / 20000.0f)
  * (8388608.0f / (0.5f * 3.3f / 128.0f));
constexpr int32_t SIM_ZERO = 150000; // arbitrary modeled offset
Preferences prefs;
bool calStorageFault = false;
bool saveBool(const char *key,bool value) {
  if (!prefs.putBool(key,value)) { calStorageFault=true; return false; }
  return true;
}
bool saveInt(const char *key,int value) {
  if (!prefs.putInt(key,value)) { calStorageFault=true; return false; }
  return true;
}
bool saveFloat(const char *key,float value) {
  if (!prefs.putFloat(key,value)) { calStorageFault=true; return false; }
  return true;
}
bool live = false;
float simMassG = 2000.0f;
uint32_t prng = 0x41505333;
int32_t latestRaw = 0, simTare = SIM_ZERO, hxTare = 0;
float simSlope = SIM_CPG, hxSlope = 0;
bool simTared = true, simCal = true, hxTared = false, hxCal = false;
bool capturing = false, captureSpan = false;
float referenceG = 2000;
uint32_t captureStart = 0;
int32_t values[70];
int count = 0;
constexpr int MAX_POINTS = 12; // Bounded RAM; repeated masses are allowed.
int32_t pointRaw[MAX_POINTS];
float pointMass[MAX_POINTS];
int pointCount = 0;
bool autoFit = false;

int32_t medianCounts(int32_t *a, int n) {
  for (int i = 1; i < n; ++i) {
    int32_t x = a[i]; int j = i-1;
    while (j >= 0 && a[j] > x) { a[j+1] = a[j]; --j; }
    a[j+1] = x;
  }
  return a[n/2];
}

#if USE_HX711
// Read HX711 K3 via GPIO4/5. The 25th pulse selects A/gain 128 next time.
// Keep SCK high for less than 60 us so a read cannot power down the ADC.
bool readHX(int32_t &out) {
  if (digitalRead(Board::HX_DOUT) != LOW) return false;
  uint32_t bits = 0;
  noInterrupts();
  for (int i=0; i<24; ++i) {
    digitalWrite(Board::HX_SCK,HIGH);
    delayMicroseconds(1);
    bits = (bits<<1) | (digitalRead(Board::HX_DOUT) ? 1U : 0U);
    digitalWrite(Board::HX_SCK,LOW);
    delayMicroseconds(1);
  }
  digitalWrite(Board::HX_SCK,HIGH);
  delayMicroseconds(1);
  digitalWrite(Board::HX_SCK,LOW);
  interrupts();
  if (bits == 0 || bits == 0x7FFFFF || bits == 0x800000)
    return false; // stuck-low DOUT or ADC rail code: no mass decision
  if (bits & 0x800000) bits |= 0xFF000000; // signed 24-bit conversion
  out = static_cast<int32_t>(bits);
  return true;
}
#endif
}

namespace MassInput {
void begin() {
  if (!prefs.begin("cup41", false)) calStorageFault=true;
  hxTared = prefs.getBool("tareok",false);
  hxTare = prefs.getInt("tare",0);
  hxCal = prefs.getBool("calok",false);
  hxSlope = prefs.getFloat("cpg",0.0f);
  hxCal = hxCal && hxTared && isfinite(hxSlope) && fabsf(hxSlope)>1.0f;
#if USE_HX711
  pinMode(Board::HX_DOUT,INPUT);
  pinMode(Board::HX_SCK,OUTPUT);
  digitalWrite(Board::HX_SCK,LOW);
#endif
}

bool setLive(bool useHX) {
#if USE_HX711
  live = useHX;
  capturing = false;
  pointCount = 0;
  latestRaw = 0;
  return true;
#else
  if (useHX) return false;
  live = false; capturing = false; pointCount = 0; latestRaw = 0;
  return true;
#endif
}
bool isLive() { return live; }
const char *source() { return live ? "HX" : "SIM"; }
void setSimMass(float g) { simMassG = g; }
void resetSim() {
  simMassG=2000; simTare=SIM_ZERO; simSlope=SIM_CPG;
  simTared=simCal=true; capturing=false;
  pointCount=0;
  live=false; latestRaw=0;
}
float modelCountsPerG() { return SIM_CPG; }
int32_t lastRaw() { return latestRaw; }
// SIM and HX both return signed raw ADC-style counts to one calibration path.
bool readRaw(int32_t &raw) {
  if (!live) {
    // Add deterministic +/-150 count jitter (~1.2 g in this SIM model).
    prng=prng*1664525UL+1013904223UL;
    int32_t jitter=(int32_t)((prng>>16)%301U)-150;
    raw=SIM_ZERO+(int32_t)lroundf(simMassG*SIM_CPG)+jitter;
  } else {
#if USE_HX711
    if (!readHX(raw)) return false;
#else
    return false;
#endif
  }
  latestRaw=raw;
  return true;
}
bool calibrated() { return live ? hxCal : simCal; }
bool calibrationSaveError() { return calStorageFault; }
bool tareReady() { return live ? hxTared : simTared; }
bool calibrating() { return capturing; }
float convertCounts(int32_t raw, int32_t tare, float slope) {
  // The measured slope may be negative if the bridge polarity is reversed.
  if (!isfinite(slope) || fabsf(slope)<=1.0f) return NAN;
  return ((int64_t)raw-tare)/slope;
}
// Least-squares line through the measured zero: raw = tare + slope * grams.
// Multiple loads average random slope error; they cannot remove position bias.
float fitSlope(const int32_t *raw, const float *massG, int n, int32_t tare) {
  if (!raw || !massG || n<1) return NAN;
  double xy=0, xx=0;
  for (int i=0;i<n;++i) {
    if (!isfinite(massG[i]) || massG[i]<=0) return NAN;
    xy+=(double)massG[i]*((int64_t)raw[i]-tare);
    xx+=(double)massG[i]*massG[i];
  }
  float slope=(float)(xy/xx);
  return isfinite(slope) && fabsf(slope)>1.0f ? slope : NAN;
}
// Apply the active source's measured tare and signed counts-per-gram slope.
float grams(int32_t raw) {
  if (!calibrated()) return NAN;
  return convertCounts(raw,live ? hxTare : simTare,live ? hxSlope : simSlope);
}
float modelMicrovolts(int32_t raw) {
  // Approximate voltage inferred from ideal HX full scale at 3.3 V, gain128.
  int32_t tare=live ? hxTare : simTare;
  return ((int64_t)raw-tare)*(0.5f*3.3f/128.0f)*1e6f/8388608.0f;
}
bool startTare(uint32_t now) {
  if (capturing) return false;
  // Do not permit a span based on an earlier tare if this new capture fails.
  if (live) {
    hxTared=hxCal=false;
    saveBool("tareok",false); saveBool("calok",false);
  } else simTared=simCal=false;
  pointCount=0; autoFit=false;
  captureSpan=false; count=0; captureStart=now; capturing=true;
  return true;
}
bool startPoint(float g, uint32_t now) {
  if (capturing || !isfinite(g) || !tareReady() ||
      g<100 || g>3000 || pointCount>=MAX_POINTS) return false;
  // Require the new span to finish before reporting calibrated mass again.
  if (live) { hxCal=false; saveBool("calok",false); }
  else simCal=false;
  captureSpan=true; referenceG=g; count=0; captureStart=now; capturing=true;
  autoFit=false;
  return true;
}
bool startSpan(float g, uint32_t now) {
  if (capturing || !isfinite(g) || !tareReady() || g<100 || g>3000) return false;
  pointCount=0; // Replace any pending multipoint session.
  if (!startPoint(g,now)) return false;
  autoFit=true;
  return true;
}
bool finishFit() {
  if (capturing || !tareReady() || pointCount<1) return false;
  int32_t tare=live ? hxTare : simTare;
  float slope=fitSlope(pointRaw,pointMass,pointCount,tare);
  if (!isfinite(slope)) return false;
  float worst=0;
  for (int i=0;i<pointCount;++i) {
    float residual=fabsf(convertCounts(pointRaw[i],tare,slope)-pointMass[i]);
    if (residual>worst) worst=residual;
  }
  if (live) {
    hxSlope=slope; hxCal=true;
    if (saveFloat("cpg",slope)) saveBool("calok",true);
  } else { simSlope=slope; simCal=true; }
  Serial.printf("CAL FIT %s: %d load(s), %.3f signed counts/g, max training residual %.1f g.\n",
                source(),pointCount,slope,worst);
  if (worst>30) Serial.println("CAL WARNING: points disagree; inspect load position/bridge and verify with unused masses.");
  return true;
}
bool cancelCapture() {
  if (!capturing) return false;
  capturing=false; count=0; autoFit=false;
  return true;
}
bool undoPoint() {
  if (capturing || pointCount==0) return false;
  --pointCount; autoFit=false;
  // Never keep using a fit that includes the discarded point.
  if (live) { hxCal=false; saveBool("calok",false); }
  else simCal=false;
  return true;
}
void printPoints() {
  Serial.printf("CAL POINTS %d/%d (current source %s; tare %s)\n",
                pointCount,MAX_POINTS,source(),tareReady()?"READY":"NEEDED");
  for (int i=0;i<pointCount;++i)
    Serial.printf("  %d: %.1f g -> %ld raw counts\n",i+1,pointMass[i],(long)pointRaw[i]);
}
CalStep updateCalibration(bool haveRaw, int32_t raw, uint32_t now) {
  // Capture >=40 valid codes over 5 s. Tare = median(empty readings);
  // each loaded median becomes a point; fitSlope finds signed counts/gram.
  if (!capturing) return IDLE;
  if (haveRaw && count<70) values[count++]=raw;
  if (now-captureStart<Board::STABLE_MS) return COLLECTING;
  capturing=false;
  if (count<40) {
    Serial.printf("CAL FAIL: %d valid conversions in 5 s; need at least 40.\n",count);
    return FINISHED;
  }
  int32_t mid=medianCounts(values,count);
  if (!captureSpan) {
    if (live) {
      hxTare=mid; hxTared=true; hxCal=false;
      if (saveInt("tare",mid)) saveBool("tareok",true);
      saveBool("calok",false);
    } else { simTare=mid; simTared=true; simCal=false; }
    Serial.printf("CAL TARE %s: %ld counts. Next: cal point <grams> (repeat), then cal fit.\n",
                  source(),(long)mid);
  } else {
    pointRaw[pointCount]=mid;
    pointMass[pointCount]=referenceG;
    ++pointCount;
    Serial.printf("CAL POINT %d: %.1f g -> %ld counts (5-s median).\n",
                  pointCount,referenceG,(long)mid);
    if (autoFit && !finishFit())
      Serial.println("CAL FAIL: insufficient count change; check bridge and load path.");
  }
  return FINISHED;
}
void clearCalibration() {
  capturing=false; pointCount=0;
  if (live) {
    hxTared=hxCal=false; hxSlope=0;
    saveBool("calok",false); saveBool("tareok",false);
  } else { simTared=simCal=false; simSlope=0; }
}
}
