#pragma once
#include "BoardConfig.h"

namespace UserInterface {
enum ButtonAction { NO_ACTION=0, ACK_REMINDER=1, RESET_TOTAL=2, TIMER_CHANGED=3 };
struct Screen {
  float removedMl = 0;
  const char *source = "SIM";
  const char *event = "SETTLING";
  bool reminderDue = false;
  bool tilt = false;
  bool calibrated = true;
  bool sensorRecent = true;
  bool massInvalid = false;
  bool saveError = false;
  int reminderMinutesLeft = 30;
};
void begin(); // Called after Wire.begin when an I2C option is enabled.
ButtonAction pollButtons(uint32_t now, bool reminderDue);
void render(uint32_t now, const Screen &view);
int goalMl();
int intervalMin();
bool setGoal(int ml);
bool setInterval(int min);
bool oledPresent();
bool settingsSaveError();
}
