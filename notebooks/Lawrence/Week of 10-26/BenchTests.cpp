#include "BenchTests.h"
#include "DrinkLogic.h"
#include "MassInput.h"
#include <math.h>

namespace BenchTests {
// Inputs below are invented grams or ADC counts passed to the production code.
// Tracker/StableWindow are local objects: `test` cannot reset a live session.
void run(bool explainEach) {
  int passed=0, cases=0;
  auto check=[&](bool ok,const char *description) {
    ++cases; if (ok) ++passed;
    if (explainEach || !ok)
      Serial.printf("TEST %02d %s | %s\n",cases,ok?"PASS":"FAIL",description);
  };
  if (explainEach) {
    Serial.println("TEST SCOPE: fixed inputs to firmware logic; no HX, load-cell, OLED or battery accuracy claim.");
  }
  // Cases 1-9: pretend each input is an already settled plateau. Check event
  // decisions only; the time filter is exercised separately in cases 10-11.
  Tracker t; float delta=0;
  check(t.accept(2000,delta)==BASELINE && t.totalG==0,
    "Tracker::accept: settled 2000 g -> baseline, total 0.");
  t.markAbsent();
  check(t.accept(2000,delta)==NO_CHANGE && t.totalG==0,
    "Tracker::markAbsent/accept: lift, return 2000 g -> total 0.");
  check(t.accept(1971,delta)==NO_CHANGE && t.totalG==0,
    "Tracker::accept: 2000->1971 g (29 g) -> no event.");
  check(t.accept(1969,delta)==REMOVAL && fabsf(t.totalG-31)<0.01f,
    "Tracker::accept: 2000->1969 g (31 g) -> one removal.");
  check(t.accept(1969,delta)==NONE && fabsf(t.totalG-31)<0.01f,
    "Tracker::accept: repeat 1969 g -> no duplicate.");
  check(t.accept(2000,delta)==REFILL && fabsf(t.totalG-31)<0.01f,
    "Tracker::accept: refill 1969->2000 g -> total unchanged.");
  check(t.accept(1649,delta)==OUT_OF_RANGE && fabsf(t.totalG-31)<0.01f,
    "Tracker::accept: 2000->1649 g (351 g) -> flag, no count.");
  check(t.hasBaseline && fabsf(t.baselineG-1649)<0.01f,
    "Tracker::accept: flagged step -> new baseline 1649 g.");
  t.reset();
  check(!t.hasBaseline && t.totalG==0,
    "Tracker::reset: clears baseline and removed total.");
  // Cases 10-11: inject one value per 100 ms, as with a 10-SPS HX711.
  StableWindow w; float plateau=0,filtered=0; bool stable=false;
  for (int i=0;i<51;++i) stable=w.add(2000,100*i,plateau,filtered);
  check(stable && fabsf(plateau-2000)<0.01f,
    "StableWindow::add: 51 x 2000 g at 10 Hz -> stable at 5 s.");
  for (int i=51;i<102;++i)
    stable=w.add((i%2)?2000:2030,100*i,plateau,filtered);
  check(!stable,
    "StableWindow::add: alternate 2000/2030 g -> not stable.");
  // Cases 12-14: the same counts-to-grams function used after live calibration.
  check(fabsf(MassInput::convertCounts(279000,150000,129.0f)-1000)<0.01f,
    "MassInput::convertCounts: (279000-150000)/129 -> 1000 g.");
  check(fabsf(MassInput::convertCounts(21000,150000,-129.0f)-1000)<0.01f,
    "MassInput::convertCounts: (21000-150000)/-129 -> 1000 g.");
  check(isnan(MassInput::convertCounts(279000,150000,0.0f)),
    "MassInput::convertCounts: zero slope cannot yield mass.");
  // Cases 15-17: local trackers check tare noise and light versus nominal load.
  check(t.accept(-2,delta)==ABSENT && t.absent && t.totalG==0,
    "Tracker::accept: settled -2 g -> absent (tare noise).");
  Tracker light;
  light.accept(150,delta);
  check(light.accept(100,delta)==REMOVAL && fabsf(light.totalG-50)<0.01f,
    "Tracker::accept: settled 150->100 g -> 50 g removal.");
  Tracker nominal;
  nominal.accept(1200,delta);
  check(nominal.absentLimit()==200 && nominal.accept(100,delta)==ABSENT,
    "Tracker::absentLimit: 1200->100 g -> lifted, not removal.");
  // Case 18: a deterministic +/-7 g sequence still has a stable median.
  StableWindow noisy; stable=false;
  for (int i=0;i<51;++i)
    stable=noisy.add(150+(i*37)%15-7,100*i,plateau,filtered);
  check(stable && fabsf(plateau-150)<7,
    "StableWindow::add: 150 +/-7 g at 10 Hz -> stable.");
  // Case 19: four noisy load/count pairs exercise the actual fit calculation.
  const float masses[]={250,500,1000,2000};
  const int32_t codes[]={182450,214100,279300,407900};
  float fitted=MassInput::fitSlope(codes,masses,4,150000);
  check(fabsf(fitted-129.0f)<0.5f,
    "MassInput::fitSlope: four noisy references -> ~129 counts/g.");
  if (explainEach)
    Serial.printf("  FIT EXAMPLE (invented counts): tare=150000; 250g:182450, 500g:214100, 1000g:279300, 2000g:407900; fit=%.2f counts/g.\n",fitted);
  Serial.printf("SELFTEST %d/%d %s (logic/counts only)\n",
    passed,cases,passed==cases?"PASS":"FAIL");
}
}
