#pragma once
#include "UserInterface.h"

// Leave 0 until BZ1 (or J7), Q1, R10, R11, D3 and C8 are fitted and tested.
#ifndef CARRIER_ENABLE_BUZZER
#define CARRIER_ENABLE_BUZZER 0
#endif
namespace CarrierIndicators {
void begin();
void tick(uint32_t now, const UserInterface::Screen &screen);
bool quietMass(uint32_t now);
}
