#pragma once
#include "BoardConfig.h"

namespace OptionalTilt {
struct Reading {
  bool present=false, fresh=false;
  float x=0, y=0, z=0, magnitude=0, degrees=0; // g, then degrees from either Z face.
};
void begin(); // Initializes dedicated Wire1 on GPIO6/7; no effect unless enabled.
void poll(uint32_t now);
bool active();
Reading reading();
}
