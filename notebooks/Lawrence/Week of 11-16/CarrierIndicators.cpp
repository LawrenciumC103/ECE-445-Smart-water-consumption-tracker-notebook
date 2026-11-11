#include "CarrierIndicators.h"
#if CARRIER_ENABLE_BUZZER
#include <esp_arduino_version.h>
#endif
namespace {
constexpr int greenPin=10, redPin=11, buzzerPin=12;
bool audioReady=false, sounding=false, handled=false, quiet=false;
uint32_t soundStart=0, quietStart=0;
constexpr uint32_t burstMs=180, quietMs=1180;
#if CARRIER_ENABLE_BUZZER
void sound(bool on) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(buzzerPin, on ? 128 : 0);
#else
  ledcWrite(7, on ? 128 : 0);
#endif
}
#else
void sound(bool) {}
#endif
}
namespace CarrierIndicators {
void begin() {
  // Establish safe levels before enabling output drivers.
  digitalWrite(greenPin,LOW); digitalWrite(redPin,LOW); digitalWrite(buzzerPin,LOW);
  pinMode(greenPin,OUTPUT); pinMode(redPin,OUTPUT); pinMode(buzzerPin,OUTPUT);
#if CARRIER_ENABLE_BUZZER
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  audioReady=ledcAttach(buzzerPin,2048,8);
#else
  audioReady=ledcSetup(7,2048,8)>0;
  if (audioReady) ledcAttachPin(buzzerPin,7);
#endif
  if (audioReady) sound(false);
#endif
}
bool quietMass(uint32_t now) {
  if (quiet && now-quietStart>=quietMs) quiet=false;
  return quiet;
}
void tick(uint32_t now, const UserInterface::Screen &v) {
  const bool fault=v.massInvalid || v.saveError || !v.sensorRecent || !v.calibrated;
  const bool ready=!fault && !v.calibrating;
  digitalWrite(greenPin,ready && (!v.trackingPaused || now%2000<100) ? HIGH : LOW);
  digitalWrite(redPin,fault || v.tilt || (v.reminderDue && now%1000<500) ? HIGH : LOW);
  if (!v.reminderDue) handled=false;
  if (sounding && (now-soundStart>=burstMs || !v.reminderDue || fault || v.calibrating)) {
    sound(false); sounding=false;
  }
  // One short reminder only after an accepted stable state. No sound during calibration.
  if (audioReady && !handled && v.reminderDue && ready && v.settled && !v.trackingPaused && !v.tilt) {
    handled=true; sounding=true; quiet=true; soundStart=quietStart=now; sound(true);
  }
  (void)quietMass(now);
}
}
