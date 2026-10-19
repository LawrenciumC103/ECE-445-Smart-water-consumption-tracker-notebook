#include "App.h"
// Team 41 cup base: Arduino C++ sketch for ESP32-S3-WROOM-1-N16 Rev B.
// Compile against ESP32S3 Dev Module. Keep every file in this sketch folder.
#include "BoardConfig.h"
#include "MassInput.h"
#include "DrinkLogic.h"
#include "UserInterface.h"
#include "OptionalTilt.h"
#include "BenchTests.h"
#include <math.h>
#include <stdlib.h>
#include <Preferences.h>
#if USE_OLED || USE_ADXL343
#include <Wire.h>
#endif

namespace {
bool traceEnabled=false, reminderDue=false, demoRunning=false;
bool sensorFault=false, massInvalid=false;
bool storageFault=false;
uint32_t lastSampleMs=0, lastTraceMs=0, lastDrinkMs=0, demoStartMs=0;
uint32_t lastReadyMs=0;
Preferences session;
float savedLiveTotal=0;
bool savedLiveDue=false, resumeLive=false;
int demoStage=0;
float lastMassG=NAN;
Event lastEvent=NONE;

bool parseFloat(String s,float &value) {
  s.trim();
  if (!s.length()) return false;
  char *end=nullptr;
  value=strtof(s.c_str(),&end);
  return end!=s.c_str() && *end=='\0' && isfinite(value);
}
bool parseInt(String s,int &value) {
  s.trim();
  if (!s.length()) return false;
  char *end=nullptr;
  long n=strtol(s.c_str(),&end,10);
  if (end==s.c_str() || *end!='\0' || n<-32768 || n>32767) return false;
  value=(int)n;
  return true;
}

void saveDue() {
  if (MassInput::isLive() && savedLiveDue!=reminderDue) {
    if (session.putBool("due",reminderDue)) savedLiveDue=reminderDue;
    else { storageFault=true; Serial.println("WARN: reminder save failed"); }
  }
}
void rebaseline() {
  // Recalibration and restart keep the total but discard the old mass baseline.
  DrinkLogic::restoreTotal(DrinkLogic::totalG());
  lastEvent=NONE;
  lastMassG=NAN;
}
void resetTotal() {
  // Only explicit reset erases the estimate; neither calibration nor demo does.
  DrinkLogic::reset();
  if (MassInput::isLive()) {
    if (session.putFloat("total",0)) {
      savedLiveTotal=0;
      Serial.println("TOTAL SAVED 0 mL");
    }
    else { storageFault=true; Serial.println("WARN: total reset could not be saved"); }
  }
  lastEvent=NONE;
  reminderDue=false;
  saveDue();
  lastDrinkMs=millis();
}
void printStatus() {
  uint32_t now=millis();
  uint32_t period=(uint32_t)UserInterface::intervalMin()*60000UL;
  uint32_t elapsed=now-lastDrinkMs;
  int left=reminderDue || elapsed>=period ? 0 : (int)((period-elapsed+59999UL)/60000UL);
  Serial.printf("STATUS t=%lu ms src=%s state=%s raw=%ld mass=%.1f g baseline=%s%.1f g removed_est=%.1f mL goal=%d mL interval=%d min left=%d min due=%s cal=%s sensor=%s\n",
    (unsigned long)millis(),MassInput::source(),eventName(lastEvent),
    (long)MassInput::lastRaw(),lastMassG,
    DrinkLogic::hasBaseline()?"":"UNSET/",DrinkLogic::baselineG(),
    DrinkLogic::totalG(),UserInterface::goalMl(),UserInterface::intervalMin(),
    left,reminderDue?"YES":"NO",MassInput::calibrated()?"YES":"NO",
    sensorFault?"NO HX DATA":massInvalid?"MASS INVALID":
    (storageFault||UserInterface::settingsSaveError()||MassInput::calibrationSaveError())?"SAVE ERROR":"OK");
}
void reportEvent(Event e,float plateau,float delta) {
  if (e==NONE) return;
  lastEvent=e;
  if (e==REMOVAL) {
    lastDrinkMs=millis();
    reminderDue=false;
    if (MassInput::isLive()) {
      float updated=DrinkLogic::totalG();
      if (session.putFloat("total",updated)) savedLiveTotal=updated;
      else { storageFault=true; Serial.println("WARN: total save failed"); }
      saveDue();
    }
  }
  // Human-readable decision; trace on supplies raw counts when needed.
  // For room-temperature water, estimate 1 g removed as about 1 mL.
  const char *prefix=demoRunning ? "  RESULT" : "EVENT";
  switch (e) {
    case BASELINE:
      Serial.printf("%s BASELINE | Starting mass accepted: %.1f g. Removed estimate: %.1f mL.\n",
                    prefix,plateau,DrinkLogic::totalG());
      break;
    case ABSENT:
      Serial.printf("%s ABSENT | Bottle lifted; pause removal counting.\n",prefix);
      break;
    case NO_CHANGE:
      Serial.printf("%s NO_CHANGE | Returned with no qualifying loss; total remains %.1f mL.\n",
                    prefix,DrinkLogic::totalG());
      break;
    case REMOVAL:
      Serial.printf("%s REMOVAL | Settled mass fell %.1f g; estimated removed total: %.1f mL.\n",
                    prefix,delta,DrinkLogic::totalG());
      break;
    case REFILL:
      Serial.printf("%s REFILL | Settled mass rose %.1f g; removed total remains %.1f mL.\n",
                    prefix,-delta,DrinkLogic::totalG());
      break;
    case OUT_OF_RANGE:
      Serial.printf("%s OUT_OF_RANGE | Change exceeds 350 g; new baseline set, total unchanged.\n",
                    prefix);
      break;
    default: break;
  }
}
// Poll every 100 ms: raw code -> grams -> 5-s plateau -> event.
// A >600-ms sensor gap or nonfinite/out-of-range mass drops that plateau.
void sampleOnce(uint32_t now) {
  int32_t raw=0;
  bool ready=MassInput::readRaw(raw);
  MassInput::CalStep cal=MassInput::updateCalibration(ready,raw,now);
  if (ready && cal!=MassInput::IDLE) {
    lastReadyMs=now;
    if (sensorFault) { sensorFault=false; Serial.println("HX711 data restored during calibration."); }
  }
  if (cal==MassInput::COLLECTING) return;
  if (cal==MassInput::FINISHED) { rebaseline(); return; }
  if (!ready) {
    // DOUT rises between conversions. Six missed 10-Hz periods mean the
    // mass trajectory was unobserved; discard the baseline, not the total.
    if (MassInput::isLive() && now-lastReadyMs>600 && !sensorFault) {
      sensorFault=true;
      rebaseline(); // Do not infer a drink during an unobserved interval.
      Serial.println("WARN: HX711 has no valid data; rebaseline after recovery.");
    }
    if (traceEnabled && now-lastTraceMs>=2000) {
      lastTraceMs=now; Serial.println("HX_WAIT: no valid DOUT-ready conversion");
    }
    return;
  }
  if (sensorFault) {
    sensorFault=false;
    DrinkLogic::clearWindow(); // Wait for a new five-second plateau.
    Serial.println("HX711 data restored; settling again.");
  }
  lastReadyMs=now;
  if (!MassInput::calibrated()) {
    if (traceEnabled && now-lastTraceMs>=1000) {
      lastTraceMs=now;
      Serial.printf("RAW,%lu,%s,counts=%ld,UNCALIBRATED\n",
                    (unsigned long)now,MassInput::source(),(long)raw);
    }
    return;
  }
  float grams=MassInput::grams(raw);
  // Tare noise may be slightly negative: it still means bottle absent.
  if (!isfinite(grams) || grams< -500 || grams>4000) {
    DrinkLogic::clearWindow();
    if (!massInvalid) {
      rebaseline();
      Serial.println("WARN: invalid calibrated mass; rebaseline after recovery.");
    }
    massInvalid=true; lastMassG=NAN;
    if (traceEnabled && now-lastTraceMs>=1000) {
      lastTraceMs=now; Serial.println("MASS_INVALID: check load path and calibration");
    }
    return;
  }
  if (massInvalid) {
    massInvalid=false;
    DrinkLogic::clearWindow();
    Serial.println("Mass valid again; settling again.");
  }
  lastMassG=grams;
  float plateau=grams,delta=0,filtered=grams;
  bool stable=false;
  Event event=DrinkLogic::update(grams,now,plateau,delta,filtered,stable);
  reportEvent(event,plateau,delta);
  if (traceEnabled && now-lastTraceMs>=1000) {
    lastTraceMs=now;
    Serial.printf("DATA,%lu,%s,raw=%ld,bridge_delta_uv_model=%.2f,g=%.1f,median5=%.1f,stable=%d,total_ml_est=%.1f\n",
      (unsigned long)now,MassInput::source(),(long)raw,
      MassInput::modelMicrovolts(raw),grams,filtered,stable?1:0,
      DrinkLogic::totalG());
  }
}
// Scripted lift, unchanged return, 100 g removal and refill through SIM ADC.
void updateDemo(uint32_t now) {
  if (!demoRunning) return;
  uint32_t elapsed=now-demoStartMs;
  const uint32_t at[]={0,6500,9000,15500,22000,28500};
  const float mass[]={2000,100,2000,1900,2000};
  const char *label[]={
    "Start with 2000 g. Wait for a settled baseline.",
    "Lift the bottle. The modeled mass drops below the absent threshold.",
    "Return the bottle unchanged. No liquid should be counted.",
    "Remove about 100 g. Count one estimated ~100 mL removal.",
    "Refill about 100 g. Keep the removed total unchanged."
  };
  while (demoStage<5 && elapsed>=at[demoStage]) {
    MassInput::setSimMass(mass[demoStage]);
    Serial.printf("STEP %d/5 | %s\n",demoStage+1,label[demoStage]);
    ++demoStage;
  }
  if (elapsed>=at[5]) {
    demoRunning=false;
    Serial.printf("=== DEMO COMPLETE | Removed estimate: %.1f mL (simulated input only) ===\n",
                  DrinkLogic::totalG());
  }
}
void printHelp() {
  Serial.println("Commands (115200, Newline): demo | test | status | trace on | trace off | help");
  Serial.println(" mass <grams> | mode sim | mode live | cal tare | cal point <g> | cal points | cal fit");
  Serial.println(" cal span <g> (quick fit) | cal cancel | cal undo | cal reset");
  Serial.println(" goal <mL> | interval <min> | ack | reset");
  Serial.println("DATA (trace only): ms, SIM/HX, digital raw counts, inferred bridge uV,");
  Serial.println(" converted grams, median-of-five grams, five-second stable flag, removed total.");
  Serial.println("demo uses synthetic HX-like counts and real-time settling; test explains each code check.");
}
// Serial commands use the same input, calibration and tracker as live mode.
void command(String line) {
  line.trim(); line.toLowerCase();
  if (line=="help") printHelp();
  else if (line=="status") printStatus();
  else if (line=="test") BenchTests::run(true);
  else if (line=="trace on") {
    traceEnabled=true; lastTraceMs=0;
    Serial.println("TRACE ON: raw/filtered readings about once per second; events unchanged.");
  } else if (line=="trace off") {
    traceEnabled=false;
    Serial.println("TRACE OFF: only events and requested responses; sampling continues.");
  } else if (line=="demo") {
    MassInput::resetSim(); DrinkLogic::reset();
    reminderDue=false; lastDrinkMs=millis(); sensorFault=massInvalid=false;
    lastMassG=NAN;
    traceEnabled=false; // Always show the short, readable scripted demo.
    lastEvent=NONE; demoRunning=true; demoStage=0; demoStartMs=millis();
    Serial.println("=== CUP BASE SOFTWARE DEMO | simulated input; no sensors ===");
    Serial.println("Watch each STEP followed by its RESULT. Settling takes about 5 s; run time ~29 s.");
  } else if (line.startsWith("mass ")) {
    float g=0;
    if (MassInput::isLive() || !parseFloat(line.substring(5),g) || g<0 || g>3000)
      Serial.println("ERR: mass needs a number 0..3000 g in SIM mode.");
    else {
      demoRunning=false; MassInput::setSimMass(g);
      Serial.printf("SIM SET %.1f g; wait about 5 s for a new settled event.\n",g);
    }
  } else if (line=="mode sim") {
    MassInput::setLive(false); demoRunning=false; DrinkLogic::reset();
    reminderDue=false; lastDrinkMs=millis(); sensorFault=massInvalid=false;
    resumeLive=false;
    if (!session.putBool("live",false)) storageFault=true;
    lastMassG=NAN;
    Serial.println("MODE SIM: modeled raw counts; no physical accuracy claim.");
  } else if (line=="mode live") {
    if (!MassInput::setLive(true)) {
      Serial.println("ERR: set USE_HX711=1 in BoardConfig.h and reupload after electrical checks.");
      return;
    }
    demoRunning=false; sensorFault=massInvalid=false;
    DrinkLogic::restoreTotal(savedLiveTotal);
    reminderDue=savedLiveDue; lastDrinkMs=millis(); lastReadyMs=millis();
    lastMassG=NAN; lastEvent=NONE;
    resumeLive=true;
    if (!session.putBool("live",true)) storageFault=true;
    Serial.println(MassInput::calibrated()?"MODE HX LIVE":"MODE HX LIVE: uncalibrated; trace on for RAW, then cal tare/span.");
  } else if (line=="cal tare") {
    if (MassInput::calibrating()) Serial.println("ERR: calibration already collecting; wait 5 s.");
    else {
      demoRunning=false;
      MassInput::startTare(millis());
      rebaseline();
      Serial.println("CAL TARE: clear platform, hold still for 5 s; median raw count becomes zero point.");
    }
  } else if (line.startsWith("cal point ")) {
    float g=0;
    if (!parseFloat(line.substring(10),g) || !MassInput::startPoint(g,millis()))
      Serial.println("ERR: tare first, then up to 12 reference loads of 100..3000 g.");
    else {
      demoRunning=false; lastMassG=NAN;
      Serial.printf("CAL POINT: keep %.1f g centered and still for 5 s. Add more points, then cal fit.\n",g);
    }
  } else if (line=="cal points") {
    MassInput::printPoints();
  } else if (line=="cal fit") {
    if (!MassInput::finishFit())
      Serial.println("ERR: tare and collect at least one valid load point first.");
    else rebaseline();
  } else if (line.startsWith("cal span ")) {
    float g=0;
    if (!parseFloat(line.substring(9),g) || !MassInput::startSpan(g,millis()))
      Serial.println("ERR: wait for tare, then use known mass 100..3000 g (500+ preferred).");
    else {
      demoRunning=false; lastMassG=NAN;
      Serial.printf("CAL SPAN: hold %.1f g still for 5 s; one-load fit saved automatically.\n",g);
    }
  } else if (line=="cal cancel") {
    Serial.println(MassInput::cancelCapture() ?
      "CAL CANCELED: current capture discarded; use cal points or retry." :
      "ERR: no active calibration capture; use cal undo for a stored point.");
  } else if (line=="cal undo") {
    if (MassInput::undoPoint()) {
      rebaseline();
      Serial.println("CAL UNDO: last point removed; add a corrected point, then cal fit.");
    } else Serial.println("ERR: no stored point to undo (or capture still active).");
  } else if (line=="cal clear" || line=="cal reset") {
    MassInput::clearCalibration(); rebaseline();
    Serial.printf("CAL CLEARED (%s source only); run cal tare, cal point(s), then cal fit.\n",MassInput::source());
  } else if (line.startsWith("goal ")) {
    int v=0;
    if (!parseInt(line.substring(5),v) || !UserInterface::setGoal(v))
      Serial.println("ERR: goal 1000..4000 mL in 200 mL steps.");
    else printStatus();
  } else if (line.startsWith("interval ")) {
    int v=0;
    int before=UserInterface::intervalMin();
    if (!parseInt(line.substring(9),v) || !UserInterface::setInterval(v))
      Serial.println("ERR: interval 10..120 min in 10 min steps.");
    else {
      if (v!=before) {
        reminderDue=false; saveDue();
        lastDrinkMs=millis(); // User override starts a full new interval.
      }
      printStatus();
    }
  } else if (line=="ack") {
    if (reminderDue) {
      reminderDue=false; saveDue(); lastDrinkMs=millis();
      Serial.println("REMINDER ACK: new countdown started.");
    } else Serial.println("No reminder to acknowledge.");
  } else if (line=="reset") {
    resetTotal(); demoRunning=false;
    Serial.println("BENCH RESET: total and baseline cleared; calibration retained.");
  } else if (line.length()) Serial.println("Unknown command. Type help.");
}
void pollSerial() {
  static String line;
  // Bound serial work so a long pasted input cannot starve 10-Hz sampling.
  for (int consumed=0; consumed<64 && Serial.available(); ++consumed) {
    char c=Serial.read();
    if (c=='\n' || c=='\r') {
      if (line.length()) { command(line); line=""; }
    } else if (line.length()<90) line+=c;
  }
}
}

namespace CupApp {
void begin() {
  Serial.begin(115200);
  delay(1200);
  MassInput::begin();
  if (!session.begin("cup41run",false)) storageFault=true;
  float stored=session.getFloat("total",0);
  savedLiveTotal=isfinite(stored) && stored>=0 && stored<=100000 ? stored : 0;
  savedLiveDue=session.getBool("due",false);
  resumeLive=session.getBool("live",false);
#if USE_OLED || USE_ADXL343
  Wire.begin(Board::SDA,Board::SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(20); // Bound a failed I2C transaction; one frame may span many.
#endif
  UserInterface::begin();
  OptionalTilt::begin();
  lastDrinkMs=millis();
  lastReadyMs=lastDrinkMs;
  if (resumeLive && MassInput::setLive(true)) {
    DrinkLogic::restoreTotal(savedLiveTotal);
    reminderDue=savedLiveDue;
    Serial.printf("RESTORED: %.1f mL; mass baseline pending; countdown restarted.\n",savedLiveTotal);
  } else if (resumeLive) {
    Serial.println("SAVED HX SESSION: enable USE_HX711=1 to resume; SIM is temporary.");
  }
  Serial.printf("CUP41 BOOT | chip=%s | flash=%lu | source=%s | trace=OFF\n",
    ESP.getChipModel(),(unsigned long)ESP.getFlashChipSize(),MassInput::source());
  printHelp();
  BenchTests::run(false);
}
void tick() {
  uint32_t now=millis();
  pollSerial();
  updateDemo(now);
  if (now-lastSampleMs>=Board::SAMPLE_MS) { lastSampleMs=now; sampleOnce(now); }
  if (!reminderDue && now-lastDrinkMs >= (uint32_t)UserInterface::intervalMin()*60000UL) {
    reminderDue=true; saveDue(); Serial.println("REMINDER DUE (visual only)");
  }
  UserInterface::ButtonAction action=UserInterface::pollButtons(now,reminderDue);
  if (action==UserInterface::ACK_REMINDER) {
    reminderDue=false; saveDue(); lastDrinkMs=now;
  } else if (action==UserInterface::RESET_TOTAL) resetTotal();
  else if (action==UserInterface::TIMER_CHANGED) {
    reminderDue=false; saveDue(); lastDrinkMs=now;
  }
  OptionalTilt::poll(now);
  UserInterface::Screen screen;
  screen.removedMl=DrinkLogic::totalG();
  screen.source=MassInput::source();
  screen.event=eventName(lastEvent);
  screen.reminderDue=reminderDue;
  screen.tilt=OptionalTilt::active();
  screen.calibrated=MassInput::calibrated();
  screen.sensorRecent=!MassInput::isLive() || (!sensorFault && now-lastReadyMs<600);
  screen.massInvalid=massInvalid;
  screen.saveError=storageFault || UserInterface::settingsSaveError() ||
                   MassInput::calibrationSaveError();
  uint32_t elapsed=now-lastDrinkMs;
  uint32_t period=(uint32_t)UserInterface::intervalMin()*60000UL;
  screen.reminderMinutesLeft=reminderDue || elapsed>=period
      ? 0 : (int)((period-elapsed+59999UL)/60000UL);
  UserInterface::render(now,screen);
  delay(2); // Yield between scheduled polls; no Wi-Fi/BLE or busy serial stream.
}

} // namespace CupApp
