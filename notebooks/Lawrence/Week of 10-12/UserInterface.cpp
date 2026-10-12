#include "UserInterface.h"
#include <math.h>
#include <Preferences.h>
#if USE_OLED
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#endif

namespace {
int goal = 2000, interval = 30;
Preferences settings;
bool oledOK = false;
bool settingsFault = false;
#if USE_OLED || USE_BUTTONS
uint8_t menuPage=0; // 0 home, 1 goal, 2 interval
#endif
#if USE_OLED
Adafruit_SSD1306 display(128,64,&Wire,-1,100000UL,100000UL);
uint32_t lastDisplayMs = 0;
uint32_t lastProbeMs = 0;
#endif
#if USE_BUTTONS
struct Button {
  bool raw=false, stable=false, pressedEdge=false, releasedEdge=false;
  uint32_t changedMs=0, pressedMs=0;
};
Button buttons[3];
bool resetArmed=false, holdConsumed=false;
uint32_t resetArmedMs=0;
#endif
}

namespace UserInterface {
int goalMl() { return goal; }
int intervalMin() { return interval; }
bool setGoal(int ml) {
  if (ml<1000 || ml>4000 || ml%200) return false;
  if (goal!=ml) {
    goal=ml;
    if (!settings.putInt("goal",goal)) settingsFault=true;
  }
  return true;
}
bool setInterval(int min) {
  if (min<10 || min>120 || min%10) return false;
  if (interval!=min) {
    interval=min;
    if (!settings.putInt("interval",interval)) settingsFault=true;
  }
  return true;
}
bool oledPresent() { return oledOK; }
bool settingsSaveError() { return settingsFault; }
void begin() {
  if (!settings.begin("cup41ui",false)) settingsFault=true;
  int savedGoal=settings.getInt("goal",2000);
  int savedInterval=settings.getInt("interval",30);
  if (savedGoal>=1000 && savedGoal<=4000 && savedGoal%200==0) goal=savedGoal;
  if (savedInterval>=10 && savedInterval<=120 && savedInterval%10==0)
    interval=savedInterval;
#if USE_OLED
  Wire.beginTransmission(Board::OLED_ADDR);
  oledOK=(Wire.endTransmission()==0)
          && display.begin(SSD1306_SWITCHCAPVCC,Board::OLED_ADDR,true,false);
  lastProbeMs=millis();
  Serial.println(oledOK ? "OLED 0x3C OK" : "OLED 0x3C MISSING");
#endif
#if USE_BUTTONS
  for (int i=0;i<3;++i) pinMode(Board::BUTTONS[i],INPUT_PULLUP);
#endif
}

// 30-ms edge debounce; short 1 cycles menu/acks reminder, 2/3 adjust.
// Hold 1 for 2 s, then press 3 within 10 s to confirm reset.
ButtonAction pollButtons(uint32_t now, bool reminderDue) {
#if USE_BUTTONS
  if (resetArmed && now-resetArmedMs>10000) {
    resetArmed=false;
    Serial.println("RESET REQUEST EXPIRED");
  }
  for (int i=0;i<3;++i) {
    Button &b=buttons[i];
    b.pressedEdge=b.releasedEdge=false;
    bool raw=digitalRead(Board::BUTTONS[i])==LOW;
    if (raw!=b.raw) { b.raw=raw; b.changedMs=now; }
    if (raw!=b.stable && now-b.changedMs>=30) {
      b.stable=raw;
      if (raw) { b.pressedMs=now; b.pressedEdge=true; }
      else b.releasedEdge=true;
    }
  }
  if (buttons[0].stable && !holdConsumed && now-buttons[0].pressedMs>=2000) {
    resetArmed=true; holdConsumed=true;
    resetArmedMs=now;
    Serial.println("RESET REQUESTED: press button 3 to confirm.");
  }
  if (buttons[2].pressedEdge && resetArmed) {
    resetArmed=false;
    Serial.println("RESET CONFIRMED: total/baseline cleared; calibration retained.");
    return RESET_TOTAL;
  }
  if (buttons[0].releasedEdge) {
    if (!holdConsumed) {
      if (resetArmed) return NO_ACTION;
      if (reminderDue) {
        Serial.println("REMINDER ACK");
        return ACK_REMINDER;
      }
      menuPage=(menuPage+1)%3;
      Serial.printf("MENU page=%u (0 home, 1 goal, 2 interval)\n",menuPage);
      return NO_ACTION; // A simultaneous setting press cannot affect a new page.
    }
    holdConsumed=false;
  }
  if (resetArmed || (buttons[1].pressedEdge && buttons[2].pressedEdge))
    return NO_ACTION; // Reset prompt and +/- pressed together are exclusive.
  if (menuPage && (buttons[1].pressedEdge || buttons[2].pressedEdge)) {
    int step=buttons[1].pressedEdge ? 1 : -1;
    if (menuPage==1) setGoal(constrain(goal+step*200,1000,4000));
    else {
      int before=interval;
      setInterval(constrain(interval+step*10,10,120));
      if (interval!=before) {
        Serial.printf("SET goal=%d mL interval=%d min (timer restarted)\n",goal,interval);
        return TIMER_CHANGED;
      }
    }
    Serial.printf("SET goal=%d mL interval=%d min\n",goal,interval);
  }
#else
  (void)now; (void)reminderDue;
#endif
  return NO_ACTION;
}

// One 128x64 frame/s: estimate, goal/interval, clamped goal bar, status.
void render(uint32_t now, const Screen &view) {
#if USE_OLED
  // One frame/s meets the 2 s display target while leaving time for HX polls.
  if (now-lastDisplayMs<1000 || (!oledOK && now-lastProbeMs<5000)) return;
  lastDisplayMs=now;
  // A lost I2C device must not make an entire frame's transfers block sampling.
  lastProbeMs=now;
  Wire.beginTransmission(Board::OLED_ADDR);
  if (Wire.endTransmission()!=0) {
    if (oledOK) Serial.println("OLED LOST: serial status remains available.");
    oledOK=false;
    return;
  }
  if (!oledOK) {
    oledOK=display.begin(SSD1306_SWITCHCAPVCC,Board::OLED_ADDR,true,false);
    if (!oledOK) return;
    Serial.println("OLED RESTORED");
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1); display.setCursor(0,0);
  display.print("REMOVED EST  "); display.println(view.source);
  display.setTextSize(2); display.setCursor(0,10);
  display.print((int)lroundf(view.removedMl)); display.print(" mL");
  display.setTextSize(1); display.setCursor(0,29);
  display.print(menuPage==1?">":" ");
  display.print("Goal "); display.print(goal); display.println(" mL");
  display.setCursor(0,38);
  display.print(menuPage==2?">":" ");
  display.print("Every "); display.print(interval); display.print("m ");
  if (view.reminderDue) display.print("DUE");
  else { display.print(view.reminderMinutesLeft); display.print("m left"); }
  display.drawRect(0,48,128,6,SSD1306_WHITE);
  int bar=(int)constrain(view.removedMl*126.0f/goal,0.0f,126.0f);
  if (bar>0) display.fillRect(1,49,bar,4,SSD1306_WHITE);
  display.setCursor(0,56);
  #if USE_BUTTONS
  if (resetArmed) display.print("RESET? PRESS 3");
  else
  #endif
  if (view.source[0]=='H' && !view.sensorRecent) display.print("NO HX DATA");
  else if (view.massInvalid) display.print("MASS INVALID");
  else if (view.saveError) display.print("SAVE ERROR");
  else if (view.reminderDue) display.print("DRINK REMINDER");
  else if (!view.calibrated) display.print("CALIBRATE");
  else if (view.tilt) display.print("TILT OPTIONAL");
  else if (view.source[0]=='S') display.print("SIMULATED");
  else { display.print("LAST "); display.print(view.event); }
  display.display();
#else
  (void)now; (void)view;
#endif
}
}
