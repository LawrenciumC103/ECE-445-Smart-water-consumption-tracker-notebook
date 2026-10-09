#pragma once
#include <Arduino.h>

// Team 41 ESP32-S3-WROOM-1-N16 Rev B. Turn on each peripheral after wiring it.
// ESP32S3 Dev Module is the generic Arduino target for this custom module PCB.
#ifndef USE_HX711
#define USE_HX711 0
#endif
#ifndef USE_OLED
#define USE_OLED 0
#endif
#ifndef USE_BUTTONS
#define USE_BUTTONS 0
#endif
#ifndef USE_ADXL343
#define USE_ADXL343 0 // Optional; never gates mass events.
#endif

namespace Board {
// Initial bench thresholds. Retune from measured raw noise and dry-mass trials.
constexpr int HX_DOUT = 4, HX_SCK = 5; // HX K3 pins 2 and 1
constexpr int SDA = 8, SCL = 9;        // controller J2 pins 12 and 17
constexpr int BUTTONS[3] = {15, 16, 17}; // J2 pins 8, 9, 10; active-low
constexpr uint8_t OLED_ADDR = 0x3C, ADXL_ADDR = 0x53;
constexpr uint32_t SAMPLE_MS = 100;    // Poll nominal 10-SPS HX711 at 10 Hz.
constexpr uint32_t STABLE_MS = 5000;   // Minimum span of the settle window.
constexpr float STABLE_SPAN_G = 25.0f; // Central spread of filtered samples.
constexpr float EVENT_MIN_G = 30.0f;  // Reject small apparent mass changes.
constexpr float EVENT_MAX_G = 350.0f; // Flag larger step; rebaseline, don't count.
constexpr float ABSENT_G = 200.0f;     // nominal bottle loads >= 1 kg
constexpr float LIGHT_ABSENT_G = 20.0f; // sub-1 kg bench loads
constexpr float NOMINAL_MIN_G = 1000.0f;
constexpr int ABSENT_SAMPLES = 3;      // confirm lift over ~0.3 s
constexpr int WINDOW_N = 51;           // 51 points span 0..5000 ms at 10 Hz.
}

// D1/D2/D3 on the submitted controller PCB indicate power rails. None is GPIO.
// Native USB uses GPIO19/20; do not use these for sensors or an LED.
